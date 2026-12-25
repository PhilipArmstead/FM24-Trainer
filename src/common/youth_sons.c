// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/youth_sons.h"


size_t youthSons_count(const YouthCandidate *candidates, const size_t count) {
	size_t sons = 0;
	for (size_t i = 0; i < count; ++i) {
		sons += candidates[i].son;
	}
	return sons;
}

static bool isBetter(const YouthCandidate *a, const YouthCandidate *b) {
	return a->tier != b->tier ? a->tier < b->tier : !a->foreign && b->foreign;
}

size_t youthSons_choose(YouthCandidate *candidates, const size_t count, const size_t wanted) {
	size_t added = 0;
	for (size_t sons = youthSons_count(candidates, count); sons < wanted; ++sons) {
		YouthCandidate *best = NULL;
		for (size_t i = 0; i < count; ++i) {
			YouthCandidate *candidate = &candidates[i];
			if (!candidate->son && !candidate->taken && (!best || isBetter(candidate, best))) {
				best = candidate;
			}
		}
		if (!best) {
			break;
		}
		best->son = true;
		++added;
	}
	return added;
}
