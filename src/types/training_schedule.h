// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "enums/training_schedule.h"
#include "types/game.h"

#include <stddef.h>
#include <stdint.h>


// The game's date: `day` holds the day of the year (GameDateDayMask) and the time above it.
typedef struct GameDate {
	uint16_t day;
	uint16_t year;
} GameDate;

// A team whose week the trainer can copy: one of a human club's teams with players.
typedef struct ScheduleTeam {
	uint8_t *team;
	uint32_t index; // TeamIndex: how the trainer names it
	char label[ScheduleLabelLength];
} ScheduleTeam;

typedef struct ScheduleTeamList {
	ScheduleTeam teams[ScheduleMaxTeams];
	size_t count;
} ScheduleTeamList;

// A copy, worked out and sent while the game is paused.
typedef struct ScheduleCopy {
	const ScheduleTeam *team;
	ScheduleCopyOutcome outcome;
	GameDate source; // the current week's first day
	GameDate weeks[ScheduleMaxWeeks];
	size_t count;
} ScheduleCopy;

// The messages' sender. The game would deliver replies to it as to a UI panel, through its vtable.
typedef struct ScheduleSender {
	const VoidFn *vtable;
	uint8_t fields[ScheduleSenderFieldsSize]; // zeros, should the game read a panel's fields
} ScheduleSender;
