// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

// A Signature (types/game.h) of the function at `rva`.
#define SIGNATURE(rva, name, bytes) {(name), (bytes), sizeof(bytes) - 1, (rva), false}
// A `jmp rel32` thunk's: the displacement differs between builds, so only the opcode and the
// target's prologue are checked.
#define SIGNATURE_THUNK(rva, name, bytes) {(name), (bytes), sizeof(bytes) - 1, (rva), true}
