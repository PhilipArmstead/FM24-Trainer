// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "enums/vacancy.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>


// A manager's job nobody holds, and what would happen if the human applied for it.
typedef struct Vacancy {
	char name[VacancyNameLength]; // the club's or nation's; empty if it can't be read
	uint8_t ageLimit;             // the team's, 0 if none
	VacancyOutcome outcome;
	bool applied;      // he has already
	int32_t score;     // his, with the bonus for applying
	int32_t toBeat;    // his score must be higher; VacancyNoScore if unknown
	int32_t wage;      // his current one, 0 if none
	int32_t wageLimit; // what the club would pay
} Vacancy;

// The human, and the game's modules that judge him.
typedef struct VacancyApplicant {
	uint8_t *human;
	uint8_t *person;
	uint8_t *managers;
	uint8_t *scoring;
} VacancyApplicant;

typedef struct VacancyList {
	size_t count;
	bool hasHuman;
	Vacancy items[VacancyCapacity];
} VacancyList;
