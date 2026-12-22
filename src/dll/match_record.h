// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

// The watched match's record: kick-off plus every change applied so far, as serialised match bytes.
// A hook on the session's serialise call keeps a copy each time the session applies changes (on
// the game's thread), so it holds the latest record from the first change after it is enabled.
#pragma once

#include "types/buffer.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>


// Installs the hook (pausing the game's threads) and starts the paused match's rebuilding (see
// match_pause.h) unless both are in already. On failure, `error` says why.
bool matchRecord_enable(char *error, size_t size);

// Copies the latest record to `out` (replacing its contents), with the tick of its latest change
// (MatchNoTick if none), how many changes it holds and its generation (counting from 1). False if
// none has been recorded yet or memory runs out.
bool matchRecord_copy(ByteBuffer *out, uint32_t *tick, size_t *changes, uint64_t *generation);

// The latest record's generation (0 if none yet).
uint64_t matchRecord_getGeneration(void);
