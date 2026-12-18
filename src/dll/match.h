// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

// Playing serialised match bytes to the end with the game's engine, as the match harness does.
#pragma once

#include "types/buffer.h"
#include "types/match.h"

#include <stdbool.h>


// Loads `bytes` into a new match on the job thread, plays it to the end and fills `out`'s sides and
// `finished` (not its record fields); false, with a log line, if the bytes don't load.
bool match_playToEnd(ByteBuffer *bytes, MatchPrediction *out);
