// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/match_prediction.h"
#include "enums/match.h"
#include "test.h"

#include <string.h>


// The start of a real record (the 2026-12-17 session blob), padded to the minimum size.
static const uint8_t recordStart[MatchRecordMinBytes] = {
	0x09,
	0x08,
	0x18,
	0x02,
	0x00,
	0x00,
	0x21,
	0x00,
	0x02,
	0xAC,
	0x2F,
	0x31,
};

TEST(prediction_accepts_a_match_record) {
	ASSERT_BOOL_EQ(matchPrediction_isRecord(recordStart, sizeof recordStart), true);
}

TEST(prediction_rejects_what_is_not_a_record) {
	uint8_t bytes[MatchRecordMinBytes];
	memcpy(bytes, recordStart, sizeof bytes);
	ASSERT_BOOL_EQ(matchPrediction_isRecord(NULL, sizeof bytes), false);
	ASSERT_BOOL_EQ(matchPrediction_isRecord(bytes, sizeof bytes - 1), false); // too short
	ASSERT_BOOL_EQ(matchPrediction_isRecord(bytes, (size_t)MatchRecordMaxBytes + 1), false);
	bytes[MatchRecordMarkOffset] = 0;
	ASSERT_BOOL_EQ(matchPrediction_isRecord(bytes, sizeof bytes), false);
	bytes[MatchRecordMarkOffset] = MatchRecordMark;
	bytes[0] = 0;
	ASSERT_BOOL_EQ(matchPrediction_isRecord(bytes, sizeof bytes), false);
}

TEST(prediction_reports_the_ending_and_the_record) {
	const MatchPrediction prediction = {
		.home = {.goals = 0, .yellowCards = 2, .redCards = 0, .injuredOff = 1},
		.away = {.goals = 3, .yellowCards = 1, .redCards = 1, .injuredOff = 0, .human = true},
		.recordTick = 13154, // 54:48
		.changes = 6,
		.finished = true,
	};
	char line[MatchPredictLineLength];
	matchPrediction_formatResult(&prediction, line, sizeof line);
	ASSERT_BOOL_EQ(
		strcmp(
			line,
			"ok: predicted ending 0-3 (you: away) if nothing changes after the change at 54:48 (6 "
			"changes recorded); yellow cards 2-1, red cards 0-1, injured off 1-0"
		) == 0,
		true
	);
}

TEST(prediction_reports_a_record_without_changes_and_an_unfinished_replay) {
	const MatchPrediction prediction = {
		.home = {.goals = 1, .human = true},
		.recordTick = (uint32_t)MatchNoTick,
		.changes = 1, // a marker with no tick
		.finished = false,
	};
	char line[MatchPredictLineLength];
	matchPrediction_formatResult(&prediction, line, sizeof line);
	ASSERT_BOOL_EQ(
		strcmp(
			line,
			"error: the replay stopped early at 1-0 (you: home) if nothing changes after kick-off (1 "
			"change recorded); yellow cards 0-0, red cards 0-0, injured off 0-0"
		) == 0,
		true
	);
}

TEST(prediction_compares_endings_by_path) {
	const MatchPrediction a = {
		.home = {.goals = 1, .yellowCards = 2},
		.away = {.goals = 2, .injuredOff = 1},
		.finished = true,
		.clock = 24419,
		.rng = 0x44111f9513ee7594ULL,
	};
	MatchPrediction b = a;
	b.recordTick = 100; // where the record ends doesn't matter
	b.changes = 9;
	ASSERT_BOOL_EQ(matchPrediction_isSameEnding(&a, &b), true);
	b = a;
	b.rng ^= 1; // same score, another path
	ASSERT_BOOL_EQ(matchPrediction_isSameEnding(&a, &b), false);
	b = a;
	b.clock += 1;
	ASSERT_BOOL_EQ(matchPrediction_isSameEnding(&a, &b), false);
	b = a;
	b.away.injuredOff = 0;
	ASSERT_BOOL_EQ(matchPrediction_isSameEnding(&a, &b), false);
	b = a;
	b.finished = false;
	ASSERT_BOOL_EQ(matchPrediction_isSameEnding(&a, &b), false);
}

TEST(prediction_reports_the_mid_match_check) {
	const MatchCheck check = {
		.fromTick = 13154, // 54:48
		.copies = 7,
		.agreeing = 7,
		.threads = 7,
		.fullMs = 3100,
		.pauseMs = 1700,
		.copiesMs = 1500,
	};
	char tail[256];
	matchPrediction_formatCheck(&check, tail, sizeof tail);
	ASSERT_BOOL_EQ(
		strcmp(
			tail,
			"; mid-match check from 54:48: 7 of 7 copies agree (full replay 3100 ms; pause 1700 ms, "
			"then copies 1500 ms on 7 threads)"
		) == 0,
		true
	);
}

void matchPredictionTest_register(void) {
	test_run("prediction accepts a match record", test_prediction_accepts_a_match_record);
	test_run("prediction rejects what is not a record", test_prediction_rejects_what_is_not_a_record);
	test_run(
		"prediction reports the ending and the record",
		test_prediction_reports_the_ending_and_the_record
	);
	test_run("prediction compares endings by path", test_prediction_compares_endings_by_path);
	test_run("prediction reports the mid-match check", test_prediction_reports_the_mid_match_check);
	test_run(
		"prediction reports a record without changes and an unfinished replay",
		test_prediction_reports_a_record_without_changes_and_an_unfinished_replay
	);
}
