// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once


enum HookLimit {
	HookTrampolineSize = 16, // jmp [rip+0] and its target
	HookCaveSize = 256,      // a detour's body and its jump back
	HookNop = 0x90,
};
