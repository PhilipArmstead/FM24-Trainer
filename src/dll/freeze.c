// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "dll/freeze.h"

#include "dll/log.h"
#include "dll/memory.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>
// clang-format off: tlhelp32.h needs windows.h first, which alphabetical include sorting breaks
#include <windows.h>
#include <tlhelp32.h>
// clang-format on


// One freeze at a time: two would each pause the other's worker.
static SRWLOCK freezeLock = SRWLOCK_INIT;

static FreezeResult runFrozen(FreezeWorkFn work, void *context, int attempts);
static FreezeResult runPaused(FreezeWork *request, DWORD workerId, int attempts);
static bool openAll(FreezePaused *paused, DWORD worker);
static bool pauseAll(FreezePaused *paused, int attempts);
static bool pauseAtSafePoint(HANDLE thread, int attempts);
static void resumeAll(FreezePaused *paused);
static DWORD WINAPI runWork(LPVOID parameter);

FreezeResult freeze_run(const FreezeWorkFn work, void *context) {
	AcquireSRWLockExclusive(&freezeLock);
	const FreezeResult result = runFrozen(work, context, FreezePauseAttempts);
	ReleaseSRWLockExclusive(&freezeLock);
	return result;
}

FreezeResult freeze_tryRun(const FreezeWorkFn work, void *context) {
	if (!TryAcquireSRWLockExclusive(&freezeLock)) {
		return FreezeNotPaused;
	}
	const FreezeResult result = runFrozen(work, context, FreezeTryAttempts);
	ReleaseSRWLockExclusive(&freezeLock);
	return result;
}

void freeze_hold(void) {
	AcquireSRWLockShared(&freezeLock);
}

void freeze_release(void) {
	ReleaseSRWLockShared(&freezeLock);
}

bool freeze_isBusy(void) {
	if (!TryAcquireSRWLockExclusive(&freezeLock)) {
		return true;
	}
	ReleaseSRWLockExclusive(&freezeLock);
	return false;
}

static FreezeResult runFrozen(const FreezeWorkFn work, void *context, const int attempts) {
	FreezeWork request = {
		.work = work,
		.context = context,
		.start = CreateEventW(NULL, FALSE, FALSE, NULL),
		.answered = CreateEventW(NULL, FALSE, FALSE, NULL),
	};
	DWORD workerId = 0;
	HANDLE worker = request.start && request.answered
										? CreateThread(NULL, 0, runWork, &request, 0, &workerId)
										: NULL;
	FreezeResult result = FreezeNotPaused;
	if (worker) {
		// Starting and ending a thread takes the loader lock, which a paused thread may hold: the
		// worker must be up before the pause, and end after it.
		WaitForSingleObject(request.answered, INFINITE);
		result = runPaused(&request, workerId, attempts);
		WaitForSingleObject(worker, INFINITE);
		CloseHandle(worker);
	} else {
		log_message("freeze: cannot create the worker (Windows error %lu)", GetLastError());
	}
	if (request.start) {
		CloseHandle(request.start);
	}
	if (request.answered) {
		CloseHandle(request.answered);
	}
	return result;
}

// Has the worker, which is up, do the work with the other threads paused, or nothing if they can't
// be; either way it then ends.
static FreezeResult runPaused(FreezeWork *request, const DWORD workerId, const int attempts) {
	FreezePaused paused = {0};
	// Nothing is logged while threads are paused: one may hold the log's lock.
	if (!openAll(&paused, workerId) || !pauseAll(&paused, attempts)) {
		const DWORD stuck = paused.stuck;
		resumeAll(&paused);
		request->work = NULL;
		SetEvent(request->start);
		if (stuck && attempts > FreezeTryAttempts) {
			log_message("freeze: thread %lu never paused at a safe point", stuck);
		}
		return FreezeNotPaused;
	}
	SetEvent(request->start);
	const bool answered = WaitForSingleObject(request->answered, FreezeWatchdogMs) == WAIT_OBJECT_0;
	resumeAll(&paused);
	if (!answered) {
		log_message("freeze: the work outlasted %d ms; resumed the game's threads", FreezeWatchdogMs);
	}
	return answered ? FreezeOk : FreezeTimedOut;
}

// Opens every thread of the process except the caller and `worker`. Apart from pauseAll, as this
// allocates and a paused thread may hold the heap.
// shortcut: one snapshot; a thread the game starts meanwhile keeps running. Take a second snapshot
// if that ever matters (an idle game starts none).
static bool openAll(FreezePaused *paused, const DWORD worker) {
	HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
	if (snapshot == INVALID_HANDLE_VALUE) {
		log_message("freeze: cannot list threads (Windows error %lu)", GetLastError());
		return false;
	}
	THREADENTRY32 entry = {.dwSize = sizeof entry};
	bool ok = true;
	for (BOOL more = Thread32First(snapshot, &entry); more && ok;
		more = Thread32Next(snapshot, &entry)) {
		if (entry.th32OwnerProcessID != GetCurrentProcessId() ||
				entry.th32ThreadID == GetCurrentThreadId() || entry.th32ThreadID == worker) {
			continue;
		}
		HANDLE thread = OpenThread(
			THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION,
			FALSE,
			entry.th32ThreadID
		);
		if (!thread) {
			continue; // already exited
		}
		if (paused->opened == paused->capacity) {
			const size_t grown = paused->capacity ? paused->capacity * 2 : 256;
			HANDLE *threads = realloc(paused->threads, grown * sizeof *threads);
			if (!threads) {
				CloseHandle(thread);
				ok = false;
				break;
			}
			paused->threads = threads;
			paused->capacity = grown;
		}
		paused->threads[paused->opened++] = thread;
	}
	CloseHandle(snapshot);
	return ok;
}

// Pauses the opened threads; no heap or log calls.
static bool pauseAll(FreezePaused *paused, const int attempts) {
	for (; paused->count < paused->opened; ++paused->count) {
		HANDLE thread = paused->threads[paused->count];
		if (!pauseAtSafePoint(thread, attempts)) {
			paused->stuck = GetThreadId(thread);
			return false;
		}
	}
	return true;
}

// Suspends `thread` once it sits right after a syscall instruction, i.e. blocked in the kernel
// rather than part-way through game or heap code. False if it never does.
static bool pauseAtSafePoint(HANDLE thread, const int attempts) {
	for (int attempt = 0; attempt < attempts; ++attempt) {
		if (SuspendThread(thread) == (DWORD)-1) {
			return GetLastError() == ERROR_ACCESS_DENIED; // the thread is ending, so has no code to run
		}
		CONTEXT context = {.ContextFlags = CONTEXT_CONTROL};
		if (GetThreadContext(thread, &context)) {
			const DWORD64 address = context.Rip - FreezeSyscallLength;
			const uint8_t *code = NULL;
			memcpy(&code, &address, sizeof code);
			uint8_t before[FreezeSyscallLength] = {0};
			if (memory_read(code, before, sizeof before) && before[0] == 0x0F && before[1] == 0x05) {
				return true;
			}
		}
		ResumeThread(thread);
		Sleep(1);
	}
	return false;
}

// Closes the opened threads too.
static void resumeAll(FreezePaused *paused) {
	for (size_t i = 0; i < paused->count; ++i) {
		ResumeThread(paused->threads[i]);
	}
	for (size_t i = 0; i < paused->opened; ++i) {
		CloseHandle(paused->threads[i]);
	}
	free(paused->threads);
	*paused = (FreezePaused){0};
}

static DWORD WINAPI runWork(LPVOID parameter) {
	const FreezeWork *request = parameter;
	SetEvent(request->answered);
	WaitForSingleObject(request->start, INFINITE);
	if (request->work) {
		request->work(request->context);
		SetEvent(request->answered);
	}
	return 0;
}
