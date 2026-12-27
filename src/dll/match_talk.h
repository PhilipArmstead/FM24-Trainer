// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

// The whole-team talks the game's team talk screen offers before kick-off and at half-time, and
// giving one in a copy of the match, as that screen would.
#pragma once

#include "types/match.h"

#include <stdbool.h>
#include <stdint.h>


// Whether `match` stands where the talk screen comes up: before kick-off or at half-time.
bool matchTalk_isDue(const uint8_t *match);

// Fills `out` with the talks `side` can give in `match`, which stands where they are due. It pauses
// the game's threads, as the wording comes from its translator; false, with a log line, if it
// can't or there are none.
bool matchTalk_list(const uint8_t *match, int side, MatchTalks *out);

// Gives `talk` (one of `talks`'), or what the game sends when none is picked if NULL, in `match` (a
// copy of the one listed); false if the game is out of memory.
bool matchTalk_add(uint8_t *match, const MatchTalks *talks, const MatchTalk *talk);
