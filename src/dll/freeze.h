// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

// Runs work while fm.exe's other threads are paused. Game code shares unsynchronised global state
// with the game's own threads, even when the game is idle (e.g. the scope stack at
// qword_146432408 that news items use), so calling it alongside them corrupts it.
#pragma once

#include "enums/freeze.h"
#include "types/freeze.h"

#include <stdbool.h>


// Pauses every other thread of the process where it is blocked in a system call (so it holds no
// lock half-way), runs `work(context)` on a new thread and resumes them all afterwards.
FreezeResult freeze_run(FreezeWorkFn work, void *context);

// The same for work that can wait for another time: gives up at once (FreezeNotPaused, unlogged)
// if a freeze or a replay is under way or a thread is busy, rather than stall the game retrying.
FreezeResult freeze_tryRun(FreezeWorkFn work, void *context);

// Keeps freezes out (they wait) while the caller runs game code that never blocks in the kernel,
// such as a match replay, which a freeze could never pause.
void freeze_hold(void);
void freeze_release(void);

// Whether a freeze or a replay is under way, so a freeze now would have to wait.
bool freeze_isBusy(void);
