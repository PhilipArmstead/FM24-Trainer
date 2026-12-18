// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <stddef.h>


// One task of a parallel run: `index` counts from 0.
typedef void (*ParallelTaskFn)(void *context, size_t index);

// What each worker thread shares.
typedef struct ParallelRun {
	ParallelTaskFn task;
	void *context;
	size_t count;
	volatile long next; // the next task to take
} ParallelRun;
