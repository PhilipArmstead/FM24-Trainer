// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once


typedef enum FreezeResult {
	FreezeOk,        // the work ran with every other thread paused
	FreezeNotPaused, // a thread never reached a safe point: the work did not run
	FreezeTimedOut,  // the work outlasted the watchdog: the threads were resumed, it then finished
} FreezeResult;

enum FreezeLimit {
	FreezePauseAttempts = 500, // per thread, a millisecond apart
	FreezeTryAttempts = 5,     // the same for freeze_tryRun
	FreezeWatchdogMs = 60000,
	FreezeSyscallLength = 2, // 0F 05
};
