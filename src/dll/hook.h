// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

// Changes to fm.exe's code and vtables that send it into the DLL. Each install first checks the
// game holds what it expects (or this DLL's own change), so it refuses on another build or when
// another copy of the DLL got there first. Patch only while the game's threads are paused
// (freeze_run).
#pragma once

#include "types/game.h"
#include "types/hook.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>


bool hook_installCall(CallHook *hook, VoidFn replacement);
bool hook_removeCall(CallHook *hook);

bool hook_installSlot(const SlotHook *hook, VoidFn replacement);
bool hook_removeSlot(const SlotHook *hook);

// Copies `body` (position-independent, ending where execution should go back to the game) into
// the cave and jumps there from the site.
bool hook_installDetour(DetourHook *hook, const uint8_t *body, size_t length);
bool hook_removeDetour(DetourHook *hook);
