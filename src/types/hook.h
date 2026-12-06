// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <stddef.h>
#include <stdint.h>


// A `call rel32` in fm.exe redirected through a jump page within rel32 reach.
typedef struct CallHook {
	uint32_t site;     // the call instruction's RVA
	uint32_t original; // the function it calls
	uint8_t *trampoline;
} CallHook;

// A pointer in one of fm.exe's vtables.
typedef struct SlotHook {
	uint32_t slot;     // the slot's RVA
	uint32_t original; // the function it holds
} SlotHook;

// Instructions in fm.exe replaced by a jump to a cave holding `body`, then a jump back. The body
// must redo what `stolen` did.
typedef struct DetourHook {
	uint32_t site;
	const uint8_t *stolen; // the instructions at `site`, at least a rel32 jump long
	size_t length;
	uint8_t *cave;
} DetourHook;
