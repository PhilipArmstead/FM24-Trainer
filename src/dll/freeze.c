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

static FreezeResult runFrozen(FreezeWorkFn work, void *context);
static bool pauseAll(FreezePaused *paused, DWORD worker);
static bool pauseAtSafePoint(HANDLE thread);
static void resumeAll(FreezePaused *paused);
static DWORD WINAPI runWork(LPVOID parameter);

FreezeResult freeze_run(const FreezeWorkFn work, void *context) {
	AcquireSRWLockExclusive(&freezeLock);
	const FreezeResult result = runFrozen(work, context);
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

static FreezeResult runFrozen(const FreezeWorkFn work, void *context) {
	FreezeWork request = {work, context};
	// The worker starts suspended so it can be left running while everything else is paused.
	DWORD workerId = 0;
	HANDLE worker = CreateThread(NULL, 0, runWork, &request, CREATE_SUSPENDED, &workerId);
	if (!worker) {
		log_message("freeze: cannot create the worker (Windows error %lu)", GetLastError());
		return FreezeNotPaused;
	}
	FreezePaused paused = {0};
	if (!pauseAll(&paused, workerId)) {
		resumeAll(&paused);
		TerminateThread(worker, 0); // never started: safe to discard
		CloseHandle(worker);
		return FreezeNotPaused;
	}
	ResumeThread(worker);
	FreezeResult result = FreezeOk;
	if (WaitForSingleObject(worker, FreezeWatchdogMs) != WAIT_OBJECT_0) {
		log_message("freeze: the work outlasted %d ms; resuming the game's threads", FreezeWatchdogMs);
		result = FreezeTimedOut;
	}
	resumeAll(&paused);
	WaitForSingleObject(worker, INFINITE);
	CloseHandle(worker);
	return result;
}

// Pauses every thread of the process except the caller and `worker`.
// shortcut: one snapshot; a thread the game starts meanwhile keeps running. Take a second snapshot
// if that ever matters (an idle game starts none).
static bool pauseAll(FreezePaused *paused, const DWORD worker) {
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
		if (paused->count == paused->capacity) {
			const size_t grown = paused->capacity ? paused->capacity * 2 : 64;
			HANDLE *threads = realloc(paused->threads, grown * sizeof *threads);
			if (!threads) {
				CloseHandle(thread);
				ok = false;
				break;
			}
			paused->threads = threads;
			paused->capacity = grown;
		}
		if (!pauseAtSafePoint(thread)) {
			log_message("freeze: thread %lu never paused at a safe point", entry.th32ThreadID);
			CloseHandle(thread);
			ok = false;
			break;
		}
		paused->threads[paused->count++] = thread;
	}
	CloseHandle(snapshot);
	return ok;
}

// Suspends `thread` once it sits right after a syscall instruction, i.e. blocked in the kernel
// rather than part-way through game or heap code.
static bool pauseAtSafePoint(HANDLE thread) {
	for (int attempt = 0; attempt < FreezePauseAttempts; ++attempt) {
		if (SuspendThread(thread) == (DWORD)-1) {
			return false;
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

static void resumeAll(FreezePaused *paused) {
	for (size_t i = 0; i < paused->count; ++i) {
		ResumeThread(paused->threads[i]);
		CloseHandle(paused->threads[i]);
	}
	free(paused->threads);
	*paused = (FreezePaused){0};
}

static DWORD WINAPI runWork(LPVOID parameter) {
	const FreezeWork *request = parameter;
	request->work(request->context);
	return 0;
}
