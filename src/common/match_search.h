// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

// The shout search's rules and wording, here so they can be tested without the game.
#pragma once

#include "types/match.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>


// The human side's goal difference (`side` 0 home, 1 away).
int matchSearch_getGoalDifference(const MatchPrediction *prediction, int side);

// True if the future that stood at `atShout` when the shout went in and reached `ending` meets
// every goal in `goals` (MatchGoal bits), against the no-shout `baseline` ending.
bool matchSearch_meetsGoals(
	uint32_t goals,
	int side,
	const MatchPrediction *atShout,
	const MatchPrediction *ending,
	const MatchPrediction *baseline
);

// Points `out` (room for `count`) at the futures meeting `goals`: the best goal difference first,
// then the earliest tick, then the lowest code. Returns how many there are.
size_t matchSearch_selectFutures(
	uint32_t goals,
	int side,
	const MatchPrediction *baseline,
	const MatchFuture *futures,
	size_t count,
	const MatchFuture **out
);

// The candidate times from `first` up to (not including) `last`, one every MatchSearchStep ticks,
// coarse to fine: every MatchSearchCoarsest-th time first, then the halves between, and so on.
// Returns how many it wrote to `out` (at most `capacity`).
size_t matchSearch_orderTicks(uint32_t first, uint32_t last, uint32_t *out, size_t capacity);

// A list line for the trainer: "<shout> <tick> <text>", e.g. "64 14760 Demand More at 61:30: 2-1,
// yellow cards 0-1, red cards 0-0, injured off 0-1". Shout 0 is the no-shout (or
// no-talk) row, whose text says whether it meets `goals`; a talk's row reads "<talk> at kick-off:
// ..." or "<talk> at half-time: ...".
void matchSearch_formatFuture(const MatchFuture *future, bool meetsGoals, char *out, size_t size);

// Reads a list line's shout and tick and points `text` at the rest; false if it is not one.
bool matchSearch_parseFuture(const char *line, uint32_t *shout, uint32_t *tick, const char **text);
