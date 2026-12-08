// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once


// A stored training week (sub_144EB1D00) and copying one onto the rest of the season.
enum TrainingSchedule {
	ScheduleWeekSize = 104,
	ScheduleWeekDaysSize = 70, // the days, at +0
	ScheduleWeekDate = 80,     // GameDate: the week's first day
	ScheduleDays = 7,
	ScheduleDaySize = 10,       // a u32, then the day's modules
	ScheduleDayFirstModule = 4, // u16 each
	ScheduleModulesPerDay = 3,
	ScheduleModuleNone = 11,
	ScheduleModuleMatch = 12,  // the game puts its own around each week's fixtures
	ScheduleMaxWeeks = 60,     // more than a season holds
	ScheduleLabelLength = 160, // a team's label, as the dropdown shows it
	ScheduleLineLength = 192,  // a team line: "<index>\t<label>\n"
	ScheduleDateLength = 16,   // "11 Mar 2024"
	ScheduleNoAgeLimit = 100,  // TeamAgeLimit of a team open to any age
	ScheduleFirstOtherTeam = 2,
};

// The schedule jobs (job_schedule.c).
enum ScheduleJob {
	ScheduleMaxTeams = 32,     // listed, across every human club
	ScheduleMaxHumans = 8,     // employed human managers
	ScheduleMaxTreeDepth = 64, // a red-black tree of a few teams is far shallower
	ScheduleApplyTimeoutMs = 10000,
	ScheduleApplyPollMs = 20,
	ScheduleSenderSlots = 64,
	ScheduleSenderFieldsSize = 256,
	ScheduleTeamObjectSize = 160, // room for ScheduleSenderTeam
};

typedef enum ScheduleCopyOutcome {
	ScheduleCopyOk,
	ScheduleCopyNoSchedule,    // the game holds no training weeks for the team
	ScheduleCopyNoCurrentWeek, // none for the week of today
	ScheduleCopyNoSeason,      // the club's season dates cannot be read
	ScheduleCopySeasonOver,    // no week of the season is left after the current one
	ScheduleCopySeasonUnset,   // the season end is still last season's (early pre-season)
} ScheduleCopyOutcome;

enum GameDateLayout {
	GameDateDayMask = 0x1FF, // the day of the year (1-366); the bits above it hold the time
	GameDateEpochYear = 1600,
	GameDateUnsetYear = 1900, // what the game stores for "no date"
};
