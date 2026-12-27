// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <stddef.h>
#include <windows.h>


typedef void (*FreezeWorkFn)(void *context);

// The threads to pause: all opened before any is paused.
typedef struct FreezePaused {
	HANDLE *threads;
	size_t opened;
	size_t count; // the first ones, paused so far
	size_t capacity;
	DWORD stuck; // the thread that never paused at a safe point, 0 if none
} FreezePaused;

typedef struct FreezeWork {
	FreezeWorkFn work; // NULL if there is none to do after all
	void *context;
	HANDLE start;    // set once the other threads are paused
	HANDLE answered; // set when the worker is up, and again when the work is done
} FreezeWork;
