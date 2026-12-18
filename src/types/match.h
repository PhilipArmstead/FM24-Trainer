// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>


// One side's totals at the end of a predicted match.
typedef struct MatchSide {
	unsigned goals;
	unsigned yellowCards;
	unsigned redCards;
	unsigned injuredOff; // players who went off injured
	bool human;          // a human makes this side's in-match changes
} MatchSide;

// The ending a replay of the session's record reached.
typedef struct MatchPrediction {
	MatchSide home;
	MatchSide away;
	uint32_t recordTick; // the latest change in the record, -1 if it holds none
	size_t changes;      // how many changes the record holds
	bool finished;
	uint32_t clock; // where the replay stopped
	uint64_t rng;   // the match's random state there: equal only if the replays never diverged
} MatchPrediction;

// The mid-match check: copies of the record's match paused at `fromTick`, each played to the end.
typedef struct MatchCheck {
	uint32_t fromTick;
	unsigned copies;
	unsigned agreeing; // copies whose ending is the full replay's, clock and random state included
	unsigned threads;
	unsigned fullMs;   // the full replay
	unsigned pauseMs;  // replaying to fromTick
	unsigned copiesMs; // copying and playing on, all threads
} MatchCheck;
