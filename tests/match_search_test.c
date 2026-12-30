// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/match_search.h"
#include "common/match_talk.h"
#include "dll/match.h"
#include "enums/game.h"
#include "enums/match.h"
#include "test.h"

#include <string.h>


// The away side is the human's: 1-1 with a yellow each when the shout goes in.
static const MatchPrediction atShout = {
	.home = {.goals = 1, .yellowCards = 1},
	.away = {.goals = 1, .yellowCards = 1},
};
static const MatchPrediction baseline = {
	.home = {.goals = 2, .yellowCards = 1},
	.away = {.goals = 1, .yellowCards = 1},
};

TEST(search_judges_each_goal_from_the_shout_on) {
	MatchPrediction ending = atShout; // 1-1: better than losing 2-1
	ASSERT_BOOL_EQ(matchSearch_meetsGoals(GoalBetterResult, 1, &atShout, &ending, &baseline), true);
	ASSERT_BOOL_EQ(matchSearch_meetsGoals(GoalBetterResult, 0, &atShout, &ending, &baseline), false);
	ASSERT_BOOL_EQ(matchSearch_meetsGoals(GoalNoCards, 1, &atShout, &ending, &baseline), true);
	ending.away.yellowCards = 2;
	ASSERT_BOOL_EQ(matchSearch_meetsGoals(GoalNoCards, 1, &atShout, &ending, &baseline), false);
	ASSERT_BOOL_EQ(matchSearch_meetsGoals(GoalNoInjuries, 1, &atShout, &ending, &baseline), true);
	ending.away.injuredOff = 1;
	ASSERT_BOOL_EQ(matchSearch_meetsGoals(GoalNoInjuries, 1, &atShout, &ending, &baseline), false);
	ASSERT_BOOL_EQ(
		matchSearch_meetsGoals(GoalOpponentInjury, 1, &atShout, &ending, &baseline), false
	);
	ending.home.injuredOff = 1;
	ASSERT_BOOL_EQ(matchSearch_meetsGoals(GoalOpponentInjury, 1, &atShout, &ending, &baseline), true);
	ending.away.redCards = 1; // the human side's own red doesn't count
	ASSERT_BOOL_EQ(matchSearch_meetsGoals(GoalOpponentReds, 1, &atShout, &ending, &baseline), false);
	ending.home.redCards = 1;
	ASSERT_BOOL_EQ(matchSearch_meetsGoals(GoalOpponentReds, 1, &atShout, &ending, &baseline), true);
	// Nor does one from before the shout.
	ASSERT_BOOL_EQ(matchSearch_meetsGoals(GoalOpponentReds, 1, &ending, &ending, &baseline), false);
	// Every goal ticked must hold.
	ASSERT_BOOL_EQ(
		matchSearch_meetsGoals(GoalBetterResult | GoalNoCards, 1, &atShout, &ending, &baseline), false
	);
}

TEST(search_ranks_by_goal_difference_then_time) {
	const MatchFuture futures[] = {
		{.shout = 2, .tick = 900, .goalDifference = 1},
		{.shout = 64, .tick = 300, .goalDifference = 1},
		{.shout = 4, .tick = 100, .goalDifference = 0},
		{.shout = 8, .tick = 300, .goalDifference = 1},
		{.shout = 16, .tick = 600, .goalDifference = 2},
	};
	const MatchFuture *selected[5] = {0};
	ASSERT_INT_EQ((int)matchSearch_selectFutures(0, 1, &baseline, futures, 5, selected), 5);
	const uint32_t shouts[] = {16, 8, 64, 2, 4};
	for (int i = 0; i < 5; ++i) {
		ASSERT_INT_EQ((int)selected[i]->shout, (int)shouts[i]);
	}
}

// The same futures, filtered by one goal after another.
TEST(search_selects_the_futures_meeting_the_goals) {
	const MatchFuture futures[] = {
		{.shout = 2, .goalDifference = -1, .atShout = atShout, .ending = baseline},
		{.shout = 4,
			.atShout = atShout,
			.ending = {.home = {.goals = 1}, .away = {.goals = 1, .yellowCards = 2}}},
		{.shout = 8, .atShout = atShout, .ending = atShout},
	};
	const MatchFuture *selected[3] = {0};
	ASSERT_INT_EQ((int)matchSearch_selectFutures(GoalNoCards, 1, &baseline, futures, 3, selected), 2);
	ASSERT_INT_EQ((int)selected[0]->shout, 8);
	ASSERT_INT_EQ((int)selected[1]->shout, 2);
	ASSERT_INT_EQ(
		(int)matchSearch_selectFutures(GoalBetterResult, 1, &baseline, futures, 3, selected), 2
	);
	ASSERT_INT_EQ((int)selected[0]->shout, 4);
	ASSERT_INT_EQ((int)selected[1]->shout, 8);
	ASSERT_INT_EQ(
		(int)matchSearch_selectFutures(
			GoalBetterResult | GoalNoCards, 1, &baseline, futures, 3, selected
		),
		1
	);
	ASSERT_INT_EQ((int)selected[0]->shout, 8);
	ASSERT_INT_EQ((int)matchSearch_selectFutures(0, 1, &baseline, futures, 3, selected), 3);
}

TEST(search_orders_times_coarse_to_fine) {
	uint32_t ticks[MatchSearchMaxTicks];
	// 130 times from 1000: 0, 64, 128 first, then 32, 96, then 16, 48, 80, 112, ...
	const size_t count = matchSearch_orderTicks(1000, 1000 + 130 * 60, ticks, MatchSearchMaxTicks);
	ASSERT_INT_EQ((int)count, 130);
	const uint32_t start[] = {0, 64, 128, 32, 96, 16, 48, 80, 112, 8};
	for (int i = 0; i < 10; ++i) {
		ASSERT_INT_EQ((int)ticks[i], (int)(1000 + start[i] * 60));
	}
	ASSERT_INT_EQ((int)ticks[count - 1], (int)(1000 + 129 * 60));
	bool seen[130] = {false};
	for (size_t i = 0; i < count; ++i) {
		const uint32_t step = (ticks[i] - 1000) / 60;
		ASSERT_BOOL_EQ(step < 130 && !seen[step], true);
		seen[step] = true;
	}
	ASSERT_INT_EQ((int)matchSearch_orderTicks(1000, 1000, ticks, MatchSearchMaxTicks), 0);
	ASSERT_INT_EQ((int)matchSearch_orderTicks(1000, 1001, ticks, MatchSearchMaxTicks), 1);
	ASSERT_INT_EQ((int)matchSearch_orderTicks(0, 60 * 1000, ticks, 3), 3);
}

TEST(search_formats_and_parses_list_lines) {
	const MatchFuture future = {
		.shout = 64,
		.tick = 14760,
		.ending = {.home = {.goals = 2, .injuredOff = 1}, .away = {.goals = 1, .yellowCards = 1}},
	};
	char line[MatchSearchLineLength];
	matchSearch_formatFuture(&future, true, line, sizeof line);
	ASSERT_BOOL_EQ(
		strcmp(
			line, "64 14760 Demand More at 61:30: 2-1, yellow cards 0-1, red cards 0-0, injured off 1-0"
		) == 0,
		true
	);
	uint32_t shout = 0;
	uint32_t tick = 0;
	const char *text = NULL;
	ASSERT_BOOL_EQ(matchSearch_parseFuture(line, &shout, &tick, &text), true);
	ASSERT_INT_EQ((int)shout, 64);
	ASSERT_INT_EQ((int)tick, 14760);
	ASSERT_BOOL_EQ(strncmp(text, "Demand More at 61:30", 20) == 0, true);
	const MatchFuture none = {.ending = future.ending};
	matchSearch_formatFuture(&none, false, line, sizeof line);
	ASSERT_BOOL_EQ(
		strcmp(
			line,
			"0 0 No shout: 2-1, yellow cards 0-1, red cards 0-0, injured off 1-0 (doesn't meet the "
			"goals)"
		) == 0,
		true
	);
	ASSERT_BOOL_EQ(matchSearch_parseFuture("ok: done", &shout, &tick, &text), false);
}

// The flags the game sets: at creation, in play, stopped, at half-time and in extra time.
TEST(search_tells_the_first_half_from_the_match_flags) {
	static uint8_t match[MatchFlags + sizeof(uint32_t)];
	const uint32_t firstHalf[] = {0x29, 0x68, 0x368};
	for (size_t i = 0; i < sizeof firstHalf / sizeof *firstHalf; ++i) {
		memcpy(match + MatchFlags, &firstHalf[i], sizeof *firstHalf);
		ASSERT_BOOL_EQ(match_isFirstHalf(match), true);
	}
	const uint32_t later[] = {0x100049, 0x48, 0x51, 0x70, 0x1000000, MatchFinishedFlag};
	for (size_t i = 0; i < sizeof later / sizeof *later; ++i) {
		memcpy(match + MatchFlags, &later[i], sizeof *later);
		ASSERT_BOOL_EQ(match_isFirstHalf(match), false);
	}
}

TEST(search_words_talks_on_one_line) {
	char text[TalkTextLength];
	const char statement[] = "Good luck\r\nout there.IGNORED";
	matchTalk_formatText(25, statement, strlen("Good luck\r\nout there."), text, sizeof text);
	ASSERT_BOOL_EQ(strcmp(text, "Hands on hips, \"Good luck  out there.\"") == 0, true);
	for (int i = 0; i < TalkGestureCount; ++i) {
		matchTalk_formatText(matchTalkGestures[i], "", 0, text, sizeof text);
		ASSERT_BOOL_EQ(text[0] != '?', true);
	}
}

// Decides whether the side has already answered the team talk.
TEST(search_finds_a_sides_change_from_a_tick_on) {
	static uint8_t match[MatchChanges + 2 * sizeof(uint8_t *)];
	uint8_t change[TeamTalkSize] = {0};
	const uint8_t *list[2] = {NULL, change};
	const uint8_t *const *ends[2] = {list, list + 2};
	const int32_t tick = 11544;
	const int32_t never = MatchNoTick;
	ASSERT_BOOL_EQ(match_hasChange(match, 1, 0), false);
	memcpy(match + MatchChanges, ends, sizeof ends);
	memcpy(change + ChangeTick, &tick, sizeof tick);
	change[ChangeSide] = 1;
	ASSERT_BOOL_EQ(match_hasChange(match, 1, 11544), true);
	ASSERT_BOOL_EQ(match_hasChange(match, 1, 11545), false);
	ASSERT_BOOL_EQ(match_hasChange(match, 0, 0), false);
	memcpy(change + ChangeTick, &never, sizeof never); // the marker sent with each talk
	ASSERT_BOOL_EQ(match_hasChange(match, 1, 0), false);
}

void matchSearchTest_register(void) {
	test_run("search words talks on one line", test_search_words_talks_on_one_line);
	test_run(
		"search finds a side's change from a tick on", test_search_finds_a_sides_change_from_a_tick_on
	);
	test_run(
		"search judges each goal from the shout on", test_search_judges_each_goal_from_the_shout_on
	);
	test_run(
		"search ranks by goal difference then time", test_search_ranks_by_goal_difference_then_time
	);
	test_run(
		"search selects the futures meeting the goals",
		test_search_selects_the_futures_meeting_the_goals
	);
	test_run("search orders times coarse to fine", test_search_orders_times_coarse_to_fine);
	test_run("search formats and parses list lines", test_search_formats_and_parses_list_lines);
	test_run(
		"search tells the first half from the match flags",
		test_search_tells_the_first_half_from_the_match_flags
	);
}
