// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/match_prediction.h"

#include "enums/match.h"

#include <stdio.h>


bool matchPrediction_isRecord(const uint8_t *bytes, const size_t size) {
	return bytes && size >= MatchRecordMinBytes && size <= MatchRecordMaxBytes &&
				 bytes[0] == MatchRecordMagic0 && bytes[1] == MatchRecordMagic1 &&
				 bytes[MatchRecordMarkOffset] == MatchRecordMark;
}

bool matchPrediction_isSameEnding(const MatchPrediction *a, const MatchPrediction *b) {
	const MatchSide *sides[2][2] = {{&a->home, &a->away}, {&b->home, &b->away}};
	for (int i = 0; i < 2; ++i) {
		const MatchSide *x = sides[0][i];
		const MatchSide *y = sides[1][i];
		if (x->goals != y->goals || x->yellowCards != y->yellowCards || x->redCards != y->redCards ||
				x->injuredOff != y->injuredOff) {
			return false;
		}
	}
	return a->finished == b->finished && a->clock == b->clock && a->rng == b->rng;
}

void matchPrediction_formatCheck(const MatchCheck *check, char *out, const size_t size) {
	(void)snprintf(
		out,
		size,
		"; mid-match check from %u:%02u: %u of %u copies agree (full replay %u ms; pause %u ms, then "
		"copies %u ms on %u threads)",
		(unsigned)(check->fromTick / MatchTicksPerMinute),
		(unsigned)(check->fromTick / (MatchTicksPerMinute / 60) % 60),
		check->agreeing,
		check->copies,
		check->fullMs,
		check->pauseMs,
		check->copiesMs,
		check->threads
	);
}

void matchPrediction_formatResult(const MatchPrediction *prediction, char *out, const size_t size) {
	const MatchSide *home = &prediction->home;
	const MatchSide *away = &prediction->away;
	const char *you = home->human && away->human ? " (you: both sides)"
										: home->human              ? " (you: home)"
										: away->human              ? " (you: away)"
																							 : "";
	char since[MatchPredictLineLength];
	if (prediction->recordTick == (uint32_t)MatchNoTick) {
		(void)snprintf(since, sizeof since, "kick-off");
	} else {
		(void)snprintf(
			since,
			sizeof since,
			"the change at %u:%02u",
			(unsigned)(prediction->recordTick / MatchTicksPerMinute),
			(unsigned)(prediction->recordTick / (MatchTicksPerMinute / 60) % 60)
		);
	}
	(void)snprintf(
		out,
		size,
		"%s %u-%u%s if nothing changes after %s (%zu change%s recorded); yellow cards %u-%u, red "
		"cards %u-%u, injured off %u-%u",
		prediction->finished ? "ok: predicted ending" : "error: the replay stopped early at",
		home->goals,
		away->goals,
		you,
		since,
		prediction->changes,
		prediction->changes == 1 ? "" : "s",
		home->yellowCards,
		away->yellowCards,
		home->redCards,
		away->redCards,
		home->injuredOff,
		away->injuredOff
	);
}
