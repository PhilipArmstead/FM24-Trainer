// SPDX-License-Identifier: GPL-3.0-or-later

#include "dll/freeze.h"
#include "test.h"

#include <windows.h>


static DWORD WINAPI waitForEvent(LPVOID parameter) {
	WaitForSingleObject(parameter, INFINITE);
	return 0;
}

static void recordThread(void *context) {
	*(DWORD *)context = GetCurrentThreadId();
}

TEST(freeze_runs_the_work_on_another_thread) {
	// A thread blocked in the kernel, as the game's are when it is idle.
	HANDLE event = CreateEventW(NULL, TRUE, FALSE, NULL);
	HANDLE blocked = CreateThread(NULL, 0, waitForEvent, event, 0, NULL);
	ASSERT_BOOL_EQ(event && blocked, true);
	Sleep(50);
	DWORD worker = 0;
	ASSERT_INT_EQ((int)freeze_run(recordThread, &worker), FreezeOk);
	ASSERT_BOOL_EQ(worker != 0 && worker != GetCurrentThreadId(), true);
	SetEvent(event);
	ASSERT_BOOL_EQ(WaitForSingleObject(blocked, 5000) == WAIT_OBJECT_0, true); // resumed
	CloseHandle(blocked);
	CloseHandle(event);
}

TEST(freeze_is_busy_only_while_held) {
	ASSERT_BOOL_EQ(freeze_isBusy(), false);
	freeze_hold();
	ASSERT_BOOL_EQ(freeze_isBusy(), true);
	freeze_release();
	ASSERT_BOOL_EQ(freeze_isBusy(), false);
}

void freezeTest_register(void) {
	test_run("freeze runs the work on another thread", test_freeze_runs_the_work_on_another_thread);
	test_run("freeze is busy only while held", test_freeze_is_busy_only_while_held);
}
