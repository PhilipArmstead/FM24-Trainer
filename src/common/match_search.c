// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/match_search.h"

#include "enums/match.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>


static const MatchSide *getSide(const MatchPrediction *prediction, const int side) {
	return side ? &prediction->away : &prediction->home;
}

int matchSearch_getGoalDifference(const MatchPrediction *prediction, const int side) {
	return (int)getSide(prediction, side)->goals - (int)getSide(prediction, !side)->goals;
}

bool matchSearch_meetsGoals(
	const uint32_t goals,
	const int side,
	const MatchPrediction *atShout,
	const MatchPrediction *ending,
	const MatchPrediction *baseline
) {
	const MatchSide *ownBefore = getSide(atShout, side);
	const MatchSide *own = getSide(ending, side);
	return (!(goals & GoalBetterResult) || matchSearch_getGoalDifference(ending, side) >
																					 matchSearch_getGoalDifference(baseline, side)) &&
				 (!(goals & GoalNoInjuries) || own->injuredOff == ownBefore->injuredOff) &&
				 (!(goals & GoalNoCards) ||
					 (own->yellowCards == ownBefore->yellowCards && own->redCards == ownBefore->redCards)) &&
				 (!(goals & GoalOpponentInjury) ||
					 getSide(ending, !side)->injuredOff > getSide(atShout, !side)->injuredOff) &&
				 (!(goals & GoalOpponentReds) ||
					 getSide(ending, !side)->redCards > getSide(atShout, !side)->redCards);
}

static int compareFutures(const void *a, const void *b) {
	const MatchFuture *x = *(const MatchFuture *const *)a;
	const MatchFuture *y = *(const MatchFuture *const *)b;
	if (x->goalDifference != y->goalDifference) {
		return x->goalDifference > y->goalDifference ? -1 : 1;
	}
	if (x->tick != y->tick) {
		return x->tick < y->tick ? -1 : 1;
	}
	return (x->shout > y->shout) - (x->shout < y->shout);
}

size_t matchSearch_selectFutures(
	const uint32_t goals,
	const int side,
	const MatchPrediction *baseline,
	const MatchFuture *futures,
	const size_t count,
	const MatchFuture **out
) {
	size_t selected = 0;
	for (size_t i = 0; i < count; ++i) {
		const MatchFuture *future = &futures[i];
		if (matchSearch_meetsGoals(goals, side, &future->atShout, &future->ending, baseline)) {
			out[selected++] = future;
		}
	}
	qsort((void *)out, selected, sizeof *out, compareFutures);
	return selected;
}

size_t matchSearch_orderTicks(
	const uint32_t first,
	const uint32_t last,
	uint32_t *out,
	const size_t capacity
) {
	if (last <= first) {
		return 0;
	}
	const size_t count = (last - first + MatchSearchStep - 1) / MatchSearchStep;
	size_t written = 0;
	for (size_t step = MatchSearchCoarsest; step >= 1; step /= 2) {
		for (size_t i = 0; i < count && written < capacity; i += step) {
			if (step == MatchSearchCoarsest || i % (step * 2) != 0) {
				out[written++] = first + (uint32_t)(i * MatchSearchStep);
			}
		}
	}
	return written;
}

static const char *nameShout(const uint32_t shout) {
	static const char *const names[ShoutCount] = {
		"Encourage",
		"Calm Down",
		"Focus",
		"Fire Up",
		"No Pressure",
		"Demand More",
		"Praise",
		"Berate",
	};
	for (unsigned i = 0; i < ShoutCount; ++i) {
		if (shout == (uint32_t)ShoutEncourage << i) {
			return names[i];
		}
	}
	return "?";
}

void matchSearch_formatFuture(
	const MatchFuture *future,
	const bool meetsGoals,
	char *out,
	const size_t size
) {
	const MatchSide *home = &future->ending.home;
	const MatchSide *away = &future->ending.away;
	char what[MatchSearchLineLength];
	if (!future->shout) {
		(void)snprintf(what, sizeof what, "%s", future->talk ? future->talk : "No shout");
	} else if (future->talk) {
		// Its last " at " and the line's last ": " are the time's and the score's (table_splitFuture).
		(void)snprintf(
			what, sizeof what, "%s at %s", future->talk, future->tick ? "half-time" : "kick-off"
		);
	} else {
		(void)snprintf(
			what,
			sizeof what,
			"%s at %u:%02u",
			nameShout(future->shout),
			(unsigned)(future->tick / MatchTicksPerMinute),
			(unsigned)(future->tick / (MatchTicksPerMinute / 60) % 60)
		);
	}
	(void)snprintf(
		out,
		size,
		"%u %u %s: %u-%u, yellow cards %u-%u, red cards %u-%u, injured off %u-%u%s",
		(unsigned)future->shout,
		(unsigned)future->tick,
		what,
		home->goals,
		away->goals,
		home->yellowCards,
		away->yellowCards,
		home->redCards,
		away->redCards,
		home->injuredOff,
		away->injuredOff,
		future->shout ? ""
		: meetsGoals  ? " (meets the goals)"
									: " (doesn't meet the goals)"
	);
}

// A decimal number followed by one space; NULL if `text` does not start with one.
static const char *parseNumber(const char *text, uint32_t *out) {
	char *end = NULL;
	errno = 0;
	const unsigned long number = strtoul(text, &end, 10);
	if (text[0] < '0' || text[0] > '9' || *end != ' ' || errno || number > UINT32_MAX) {
		return NULL;
	}
	*out = (uint32_t)number;
	return end + 1;
}

bool matchSearch_parseFuture(const char *line, uint32_t *shout, uint32_t *tick, const char **text) {
	const char *rest = parseNumber(line, shout);
	rest = rest ? parseNumber(rest, tick) : NULL;
	*text = rest;
	return rest != NULL;
}
