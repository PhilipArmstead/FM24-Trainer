// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <stddef.h>
#include <windows.h>


typedef void (*FreezeWorkFn)(void *context);

// The threads freeze_run has paused.
typedef struct FreezePaused {
	HANDLE *threads;
	size_t count;
	size_t capacity;
} FreezePaused;

typedef struct FreezeWork {
	FreezeWorkFn work; // NULL if there is none to do after all
	void *context;
	HANDLE start;    // set once the other threads are paused
	HANDLE answered; // set when the worker is up, and again when the work is done
} FreezeWork;
