// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

// Playing serialised match bytes to the end with the game's engine, as the match harness does.
#pragma once

#include "types/buffer.h"
#include "types/match.h"

#include <stdbool.h>
#include <stdint.h>


// The record's match, loaded and ready to play; NULL if it doesn't load.
uint8_t *match_load(ByteBuffer *bytes);
// Plays on until the clock reaches `untilTick` (before that tick plays), or to the end if -1.
void match_run(uint8_t *match, int32_t untilTick);
// A copy that plays on as `match` would; NULL if the game can't make one. Copies and deletes run
// one at a time (any thread): copies share reference-counted parts.
uint8_t *match_copy(const uint8_t *match);
// Fills `out`'s ending fields from where `match` stands.
void match_read(const uint8_t *match, MatchPrediction *out);
// Reads the statistics and notable events up to where `match` stands.
void match_readDetails(const uint8_t *match, MatchDetails *out);
// The squads' unique IDs (home, away) by squad index, 0 where there is no player.
void match_readPlayerIds(const uint8_t *match, uint32_t ids[2][MatchMaxPlayers]);
void match_delete(uint8_t *match);
// Queues `change` in `match` (a copy, not the session's) to apply at `tick`, and deletes it: the
// match keeps a clone. It replaces its side's changes from `tick` on.
void match_addChange(uint8_t *match, uint8_t *change, uint32_t tick);
void match_deleteChange(uint8_t *change);
// Whether `match` holds a change by `side` at `tick` or later.
bool match_hasChange(const uint8_t *match, int side, uint32_t tick);
// 0 or 1 if exactly that side has a human in control, else -1.
int match_findHumanSide(const uint8_t *match);
uint32_t match_getClock(const uint8_t *match);
// True from before kick-off until the half-time whistle.
bool match_isFirstHalf(const uint8_t *match);
// Plays on through the tick of the half-time whistle, before the second half; does nothing past it.
void match_runToHalfTime(uint8_t *match);
