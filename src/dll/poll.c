// SPDX-License-Identifier: GPL-3.0-or-later

#include "dll/poll.h"

#include <windows.h>


bool poll_waitUntil(
	const PollCheckFn check,
	void *context,
	const unsigned timeoutMs,
	const unsigned intervalMs
) {
	const double started = poll_getMilliseconds();
	for (;;) {
		if (check(context)) {
			return true;
		}
		if (poll_getMilliseconds() - started >= timeoutMs) {
			return false;
		}
		Sleep(intervalMs);
	}
}

double poll_getMilliseconds(void) {
	LARGE_INTEGER frequency;
	LARGE_INTEGER now;
	QueryPerformanceFrequency(&frequency); // never fails on Windows XP or later
	QueryPerformanceCounter(&now);
	return (double)now.QuadPart * 1000.0 / (double)frequency.QuadPart;
}
