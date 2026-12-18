// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

// Running independent tasks (e.g. match replays) on several threads at once.
#pragma once

#include "types/parallel.h"

#include <stdbool.h>
#include <stddef.h>


// How many threads parallel_run uses: one per logical processor but one, at least one.
unsigned parallel_getThreadCount(void);

// Runs task(context, 0 … count - 1) on up to parallel_getThreadCount() threads (each set up to call
// game code) and returns when all are done; false, with a log line, if no thread could start.
bool parallel_run(ParallelTaskFn task, void *context, size_t count);
