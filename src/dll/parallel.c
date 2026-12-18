// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "dll/parallel.h"

#include "dll/game.h"
#include "dll/log.h"
#include "enums/parallel.h"

#include <windows.h>


static DWORD WINAPI runWorker(LPVOID parameter);

unsigned parallel_getThreadCount(void) {
	const DWORD processors = GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
	const unsigned threads = processors > 1 ? (unsigned)processors - 1 : 1;
	return threads < ParallelMaxThreads ? threads : ParallelMaxThreads;
}

bool parallel_run(const ParallelTaskFn task, void *context, const size_t count) {
	ParallelRun run = {task, context, count, 0};
	HANDLE threads[ParallelMaxThreads];
	const size_t wanted = count < parallel_getThreadCount() ? count : parallel_getThreadCount();
	DWORD started = 0;
	for (size_t i = 0; i < wanted; ++i) {
		HANDLE thread = CreateThread(NULL, 0, runWorker, &run, 0, NULL);
		if (thread) {
			threads[started++] = thread;
		}
	}
	if (!started && count) {
		log_message("parallel: cannot start a thread (Windows error %lu)", GetLastError());
		return false;
	}
	if (started) {
		WaitForMultipleObjects(started, threads, TRUE, INFINITE);
	}
	for (DWORD i = 0; i < started; ++i) {
		CloseHandle(threads[i]);
	}
	return true;
}

static DWORD WINAPI runWorker(LPVOID parameter) {
	ParallelRun *run = parameter;
	game_initThread();
	for (;;) {
		const size_t index = (size_t)InterlockedIncrement(&run->next) - 1;
		if (index >= run->count) {
			return 0;
		}
		run->task(run->context, index);
	}
}
