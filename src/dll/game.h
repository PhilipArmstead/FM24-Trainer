// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

// The loaded fm.exe: its build check and its addresses (enums/game.h, types/game.h).
#pragma once

#include "enums/game.h"
#include "types/game.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>


// Finds fm.exe in this process and checks it is a known build whose code matches every signature;
// logs the reason if not.
bool game_init(void);

// The loaded fm.exe's PE timestamp (one of GameTimestamp*, once game_init succeeded).
uint32_t game_getTimestamp(void);

// The address of an RVA in the loaded image.
void *game_getAddress(uint32_t rva);

// A game function at an RVA, as a generic function pointer; cast it to the function's type.
VoidFn game_getFunction(uint32_t rva);

// The same conversion for a code address read from memory (e.g. a vtable slot).
VoidFn game_getFunctionAt(const void *address);

// The RVA of an address inside fm.exe, or 0 if it is outside the image.
uint32_t game_getRva(const void *address);

// Executable memory below fm.exe within reach of a rel32 jump or call from its code, or NULL. Never
// freed: code in it may run until the game exits.
uint8_t *game_allocateNear(size_t size);

// Runs the calling thread's thread_local constructors in fm.exe if the game has not done so yet
// (every thread that calls game code needs them).
void game_initThread(void);
