// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

// Copying a team's training week onto the rest of its season: the dates, the week's modules and
// the team list the DLL sends the trainer, here so they can be tested without the game.
#pragma once

#include "enums/training_schedule.h"
#include "types/training_schedule.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>


// Days since 1 Jan 1600 (that day is 0); the time is ignored.
int32_t trainingSchedule_getDayNumber(GameDate date);

// `date` moved by `days`, keeping its time.
GameDate trainingSchedule_addDays(GameDate date, int32_t days);

// True if `date` falls in the week starting on `weekStart`.
bool trainingSchedule_isInWeek(GameDate weekStart, GameDate date);

// The first days of the weeks after the one starting on `weekStart` that start before
// `seasonEnd`, in order (at most `capacity`); the count.
size_t trainingSchedule_listWeeks(
	GameDate weekStart,
	GameDate seasonEnd,
	GameDate *weeks,
	size_t capacity
);

// Gives `week` the days of `source` (ScheduleWeekDaysSize bytes each), with every match module
// emptied, as the calendar's paste does: the game adds the target week's own matches.
void trainingSchedule_copyDays(uint8_t *week, const uint8_t *source);

// "11 Mar 2024"; false if it doesn't fit.
bool trainingSchedule_formatDate(GameDate date, char *out, size_t size);

// The dropdown's label: "Club" for a human manager's own team, "Club U21" for one with an age
// limit and "Club (2)" for the `other`th of the rest.
bool trainingSchedule_formatTeamLabel(
	char *out,
	size_t size,
	const char *club,
	bool managerTeam,
	unsigned ageLimit,
	unsigned other
);

// "<index>\t<label>\n", a line of the team list; false if it doesn't fit.
bool trainingSchedule_formatTeamLine(char *out, size_t size, uint32_t index, const char *label);

// Splits a team list line (its "\n" or "\r\n" already removed) into the index and the label, which
// points into `line`; false if it is malformed.
bool trainingSchedule_parseTeamLine(const char *line, uint32_t *index, const char **label);
