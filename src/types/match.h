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
} MatchPrediction;

// A searched future: the team shout `shout` at `tick`, and the ending it leads to.
typedef struct MatchFuture {
	uint32_t shout;
	uint32_t tick;
	int goalDifference; // the human side's, at the end
	MatchPrediction ending;
} MatchFuture;
