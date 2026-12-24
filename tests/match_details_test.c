// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/buffer.h"
#include "common/match_details.h"
#include "dll/match.h"
#include "enums/game.h"
#include "enums/match.h"
#include "test.h"

#include <string.h>


static void assertText(
	const MatchDetails *details,
	const MatchPrediction *ending,
	const bool halfTime,
	const MatchNames *names,
	const char *expected
) {
	ByteBuffer out = {0};
	ASSERT_BOOL_EQ(matchDetails_append(details, ending, halfTime, names, &out), true);
	ASSERT_BOOL_EQ(strcmp(buffer_getString(&out), expected) == 0, true);
	buffer_free(&out);
}

TEST(details_list_statistics_and_events) {
	static const MatchNames names = {
		.names = {{"A. Home", "B. Home"}, {"C. Away", "D. Away"}},
	};
	const MatchDetails details = {
		.sides =
			{
				{.shots = 5,
					.shotsOnTarget = 2,
					.corners = 2,
					.fouls = 11,
					.passesAttempted = 362,
					.passesCompleted = 283,
					.expectedGoals = 1.14F},
				{.shots = 20,
					.shotsOnTarget = 7,
					.corners = 15,
					.fouls = 17,
					.passesAttempted = 411,
					.passesCompleted = 347,
					.expectedGoals = 2.46F},
			},
		.incidents =
			{
				{.type = IncidentGoal, .side = 1, .player = 0, .minute = 1},
				{.type = IncidentAssist, .side = 1, .player = 1, .minute = 1},
				{.type = IncidentOwnGoal, .side = 0, .player = 1, .minute = 45, .added = 2},
				{.type = IncidentSecondYellow, .side = 1, .player = 1, .minute = 48},
				{.type = IncidentRedCard, .side = 1, .player = 1, .minute = 48},
				{.type = IncidentRedCard, .side = 0, .player = 0, .minute = 50},
				{.type = IncidentInjury, .side = 0, .player = 2, .minute = 69},
			},
		.incidentCount = 7,
	};
	const MatchPrediction ending = {.away = {.goals = 2, .yellowCards = 3}};
	assertText(
		&details,
		&ending,
		false,
		&names,
		"\t0\tFull time\t2\n"
		"\t5\tShots\t20\n"
		"\t2\tOn target\t7\n"
		"\t1.14\txG\t2.46\n"
		"\t2\tCorners\t15\n"
		"\t11\tFouls\t17\n"
		"\t0\tYellow cards\t3\n"
		"\t78%\tPasses completed\t84%\n"
		"\t45%\tPossession\t55%\n"
		"\t\t1'\tGoal: C. Away\n"
		"\t\t\tAssist: D. Away\n"
		"\t\t45'+2\tOwn goal: B. Home\n"
		"\t\t48'\t2nd yellow: D. Away\n"
		"\tRed: A. Home\t50'\t\n"
		"\tInjured: ?\t69'\t\n"
	);
}

TEST(details_survive_a_match_without_passes) {
	static const MatchNames names;
	const MatchDetails details = {0};
	const MatchPrediction ending = {0};
	assertText(
		&details,
		&ending,
		true,
		&names,
		"\t0\tHalf-time\t0\n"
		"\t0\tShots\t0\n"
		"\t0\tOn target\t0\n"
		"\t0.00\txG\t0.00\n"
		"\t0\tCorners\t0\n"
		"\t0\tFouls\t0\n"
		"\t0\tYellow cards\t0\n"
		"\t0%\tPasses completed\t0%\n"
		"\t50%\tPossession\t50%\n"
	);
}

static void setPointer(uint8_t *base, const ptrdiff_t offset, const void *pointer) {
	memcpy(base + offset, &pointer, sizeof pointer);
}

// A match laid out as the game's, with one home player.
TEST(details_are_read_from_the_match) {
	static uint8_t match[MatchTeamAway + sizeof(void *)];
	static uint8_t teams[2][TeamPlayerCount + 1];
	static uint8_t player[PlayerStats + sizeof(void *)];
	static uint8_t stats[StatsPassesCompleted + 1];
	static uint8_t result[ResultIncidents + 2 * sizeof(void *)];
	static uint8_t incidents[3][IncidentAdded + 1];
	const uint8_t *list[] = {incidents[0], incidents[1], incidents[2]};
	setPointer(match, MatchTeamHome, teams[0]);
	setPointer(match, MatchTeamAway, teams[1]);
	setPointer(match, MatchResult, result);
	setPointer(result, ResultIncidents, list);
	setPointer(result, ResultIncidents + (ptrdiff_t)sizeof(void *), list + 3);
	teams[0][TeamPlayerCount] = 1;
	setPointer(teams[0], TeamPlayers, player);
	setPointer(player, PlayerStats, stats);
	player[PlayerSquadIndex] = 3;
	const uint32_t uniqueId = 28121464;
	memcpy(player + PlayerUniqueId, &uniqueId, sizeof uniqueId);
	stats[StatsShots] = 4;
	stats[StatsPassesCompleted] = 30;
	const float expected = 0.5F;
	memcpy(stats + StatsExpectedGoals, &expected, sizeof expected);
	incidents[0][IncidentType] = 49; // one the panel leaves out
	incidents[1][IncidentType] = IncidentYellowCard;
	incidents[1][IncidentPlayer] = 3;
	incidents[1][IncidentMinute] = 90;
	incidents[1][IncidentAdded] = 6;
	incidents[2][IncidentType] = IncidentGoal;
	incidents[2][IncidentPlayer] = 0xFF; // no player
	MatchDetails details;
	match_readDetails(match, &details);
	ASSERT_INT_EQ((int)details.sides[0].shots, 4);
	ASSERT_INT_EQ((int)details.sides[0].passesCompleted, 30);
	ASSERT_BOOL_EQ(details.sides[0].expectedGoals == expected, true);
	ASSERT_INT_EQ((int)details.sides[1].shots, 0);
	ASSERT_INT_EQ((int)details.incidentCount, 1);
	ASSERT_INT_EQ(details.incidents[0].type, IncidentYellowCard);
	ASSERT_INT_EQ(details.incidents[0].player, 3);
	ASSERT_INT_EQ(details.incidents[0].minute, 90);
	ASSERT_INT_EQ(details.incidents[0].added, 6);
	uint32_t ids[2][MatchMaxPlayers];
	match_readPlayerIds(match, ids);
	ASSERT_INT_EQ((int)ids[0][3], (int)uniqueId);
	ASSERT_INT_EQ((int)ids[0][0], 0);
}

void matchDetailsTest_register(void) {
	test_run("details list statistics and events", test_details_list_statistics_and_events);
	test_run("details survive a match without passes", test_details_survive_a_match_without_passes);
	test_run("details are read from the match", test_details_are_read_from_the_match);
}
