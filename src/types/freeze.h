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
	FreezeWorkFn work;
	void *context;
} FreezeWork;
