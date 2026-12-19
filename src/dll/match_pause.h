// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

// The watched match paused at its record's latest change. A background thread rebuilds it from each
// new record (replaying up to that change), so a prediction only plays the rest of the match.
#pragma once

#include "types/match.h"

#include <stdbool.h>
#include <stdint.h>


typedef enum MatchPauseResult {
	MatchPauseOk,
	MatchPauseNoRecord,  // no watched match recorded yet
	MatchPauseNotLoaded, // the latest record does not load (or memory ran out)
	MatchPauseTimedOut,  // the rebuild outlasted MatchPauseWaitMs
} MatchPauseResult;

// Starts the rebuilding thread unless it runs already; false, with a log line, if it can't.
bool matchPause_start(void);

// Tells the thread that record `generation` is the latest (any thread).
void matchPause_notify(uint64_t generation);

// Waits for the latest record's paused match and puts a copy of it, to play on and delete, in
// `*match`, with the record's tick and change count in `info` and its generation (job thread).
MatchPauseResult matchPause_copy(uint8_t **match, MatchPrediction *info, uint64_t *generation);
