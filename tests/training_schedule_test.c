// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/training_schedule.h"
#include "test.h"

#include <string.h>


static bool hasText(const char *actual, const char *expected) {
	return strcmp(actual, expected) == 0;
}

TEST(schedule_adds_days_across_years) {
	const GameDate dec28 = {362, 2023}; // 2023 has 365 days
	GameDate moved = trainingSchedule_addDays(dec28, 7);
	ASSERT_INT_EQ(moved.day, 4);
	ASSERT_INT_EQ(moved.year, 2024);
	moved = trainingSchedule_addDays((GameDate){365, 2024}, 7); // 2024 has 366
	ASSERT_INT_EQ(moved.day, 6);
	ASSERT_INT_EQ(moved.year, 2025);
	moved = trainingSchedule_addDays((GameDate){4, 2024}, -7);
	ASSERT_INT_EQ(moved.day, 362);
	ASSERT_INT_EQ(moved.year, 2023);
	moved = trainingSchedule_addDays((GameDate){365, 2100}, 1); // 2100 is no leap year
	ASSERT_INT_EQ(moved.day, 1);
	ASSERT_INT_EQ(moved.year, 2101);
}

TEST(schedule_keeps_the_time_when_adding_days) {
	const GameDate moved = trainingSchedule_addDays((GameDate){0x1400 | 71, 2024}, 7);
	ASSERT_INT_EQ(moved.day, 0x1400 | 78);
}

TEST(schedule_finds_the_week_of_a_day) {
	const GameDate monday = {0x1400 | 71, 2024}; // Mon 11 Mar 2024
	ASSERT_BOOL_EQ(trainingSchedule_isInWeek(monday, (GameDate){0x144B, 2024}), true); // 15 Mar
	ASSERT_BOOL_EQ(trainingSchedule_isInWeek(monday, (GameDate){71, 2024}), true);
	ASSERT_BOOL_EQ(trainingSchedule_isInWeek(monday, (GameDate){77, 2024}), true);
	ASSERT_BOOL_EQ(trainingSchedule_isInWeek(monday, (GameDate){78, 2024}), false);
	ASSERT_BOOL_EQ(trainingSchedule_isInWeek(monday, (GameDate){70, 2024}), false);
	ASSERT_BOOL_EQ(trainingSchedule_isInWeek((GameDate){364, 2023}, (GameDate){2, 2024}), true);
}

TEST(schedule_lists_the_weeks_left_in_the_season) {
	GameDate weeks[ScheduleMaxWeeks];
	const GameDate monday = {71, 2024};     // 11 Mar 2024
	const GameDate seasonEnd = {141, 2024}; // Mon 20 May 2024: its week is the summer's
	ASSERT_INT_EQ((int)trainingSchedule_listWeeks(monday, seasonEnd, weeks, ScheduleMaxWeeks), 9);
	ASSERT_INT_EQ(weeks[0].day, 78);
	ASSERT_INT_EQ(weeks[8].day, 134);
	ASSERT_INT_EQ((int)trainingSchedule_listWeeks(monday, seasonEnd, weeks, 2), 2);
	ASSERT_INT_EQ((int)trainingSchedule_listWeeks(monday, (GameDate){78, 2024}, weeks, 9), 0);
	// A season running into the next year.
	ASSERT_INT_EQ(
		(int)trainingSchedule_listWeeks((GameDate){184, 2023}, seasonEnd, weeks, ScheduleMaxWeeks), 45
	);
	ASSERT_INT_EQ(weeks[44].year, 2024);
}

TEST(schedule_copies_days_without_matches) {
	uint8_t source[ScheduleWeekDaysSize];
	uint8_t week[ScheduleWeekSize];
	for (size_t i = 0; i < sizeof source; ++i) {
		source[i] = (uint8_t)i;
	}
	memset(week, 0xAA, sizeof week);
	const uint8_t match[2] = {ScheduleModuleMatch, 0};
	memcpy(
		source + (size_t)ScheduleDaySize * 6 + ScheduleDayFirstModule + 4, match, 2
	);                                                 // Sunday's third
	memcpy(source + ScheduleDayFirstModule, match, 2); // Monday's first
	trainingSchedule_copyDays(week, source);
	ASSERT_INT_EQ(week[ScheduleDayFirstModule], ScheduleModuleNone);
	ASSERT_INT_EQ(week[(size_t)ScheduleDaySize * 6 + ScheduleDayFirstModule + 4], ScheduleModuleNone);
	ASSERT_INT_EQ(week[ScheduleDayFirstModule + 2], ScheduleDayFirstModule + 2);
	ASSERT_INT_EQ(week[ScheduleWeekDaysSize - 3], ScheduleWeekDaysSize - 3);
	ASSERT_INT_EQ(week[ScheduleWeekDaysSize], 0xAA); // the week's own details are kept
	ASSERT_INT_EQ(week[ScheduleWeekDate], 0xAA);
}

TEST(schedule_formats_dates) {
	char text[ScheduleDateLength];
	ASSERT_BOOL_EQ(trainingSchedule_formatDate((GameDate){0x144B, 2024}, text, sizeof text), true);
	ASSERT_BOOL_EQ(hasText(text, "15 Mar 2024"), true);
	ASSERT_BOOL_EQ(trainingSchedule_formatDate((GameDate){60, 2024}, text, sizeof text), true);
	ASSERT_BOOL_EQ(hasText(text, "29 Feb 2024"), true);
	ASSERT_BOOL_EQ(trainingSchedule_formatDate((GameDate){60, 2023}, text, sizeof text), true);
	ASSERT_BOOL_EQ(hasText(text, "1 Mar 2023"), true);
	ASSERT_BOOL_EQ(trainingSchedule_formatDate((GameDate){366, 2024}, text, sizeof text), true);
	ASSERT_BOOL_EQ(hasText(text, "31 Dec 2024"), true);
	ASSERT_BOOL_EQ(trainingSchedule_formatDate((GameDate){1, 2024}, text, 4), false);
}

TEST(schedule_labels_teams) {
	char label[ScheduleLabelLength];
	ASSERT_BOOL_EQ(
		trainingSchedule_formatTeamLabel(label, sizeof label, "Aston Villa", true, 100, 2), true
	);
	ASSERT_BOOL_EQ(hasText(label, "Aston Villa"), true);
	ASSERT_BOOL_EQ(
		trainingSchedule_formatTeamLabel(label, sizeof label, "Aston Villa", false, 21, 2), true
	);
	ASSERT_BOOL_EQ(hasText(label, "Aston Villa U21"), true);
	ASSERT_BOOL_EQ(
		trainingSchedule_formatTeamLabel(label, sizeof label, "Aston Villa", false, 100, 3), true
	);
	ASSERT_BOOL_EQ(hasText(label, "Aston Villa (3)"), true);
	ASSERT_BOOL_EQ(trainingSchedule_formatTeamLabel(label, 5, "Aston Villa", true, 100, 2), false);
}

TEST(schedule_round_trips_team_lines) {
	char line[ScheduleLineLength];
	uint32_t index = 0;
	const char *label = NULL;
	ASSERT_BOOL_EQ(
		trainingSchedule_formatTeamLine(line, sizeof line, 74915, "Aston Villa U21"), true
	);
	ASSERT_BOOL_EQ(hasText(line, "74915\tAston Villa U21\n"), true);
	line[strlen(line) - 1] = 0;
	ASSERT_BOOL_EQ(trainingSchedule_parseTeamLine(line, &index, &label), true);
	ASSERT_INT_EQ((int)index, 74915);
	ASSERT_BOOL_EQ(hasText(label, "Aston Villa U21"), true);
	ASSERT_BOOL_EQ(trainingSchedule_parseTeamLine("Aston Villa", &index, &label), false);
	ASSERT_BOOL_EQ(trainingSchedule_parseTeamLine("12\t", &index, &label), false);
	ASSERT_BOOL_EQ(trainingSchedule_parseTeamLine("-1\tX", &index, &label), false);
	ASSERT_BOOL_EQ(trainingSchedule_parseTeamLine("12 X", &index, &label), false);
	ASSERT_BOOL_EQ(trainingSchedule_parseTeamLine("99999999999\tX", &index, &label), false);
}

void trainingScheduleTest_register(void) {
	test_run("schedule adds days across years", test_schedule_adds_days_across_years);
	test_run(
		"schedule keeps the time when adding days", test_schedule_keeps_the_time_when_adding_days
	);
	test_run("schedule finds the week of a day", test_schedule_finds_the_week_of_a_day);
	test_run(
		"schedule lists the weeks left in the season", test_schedule_lists_the_weeks_left_in_the_season
	);
	test_run("schedule copies days without matches", test_schedule_copies_days_without_matches);
	test_run("schedule formats dates", test_schedule_formats_dates);
	test_run("schedule labels teams", test_schedule_labels_teams);
	test_run("schedule round trips team lines", test_schedule_round_trips_team_lines);
}
