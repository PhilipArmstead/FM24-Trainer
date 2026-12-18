// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

// Playing serialised match bytes to the end with the game's engine, as the match harness does.
#pragma once

#include "types/buffer.h"
#include "types/match.h"

#include <stdbool.h>
#include <stdint.h>


// The record's match, loaded and ready to play (one thread at a time); NULL if it doesn't load.
uint8_t *match_load(ByteBuffer *bytes);
// Plays on until the clock reaches `untilTick` (before that tick plays), or to the end if -1.
void match_run(uint8_t *match, int32_t untilTick);
// A copy that plays on as `match` would; NULL if the game can't make one.
uint8_t *match_copy(const uint8_t *match);
// Fills `out`'s ending fields from where `match` stands.
void match_read(const uint8_t *match, MatchPrediction *out);
void match_delete(uint8_t *match);
