// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

// The values the perfect youth intake gives a human club's newgens: each of the game's rolls at
// its best (knowledge base: "FM24 Youth Intake — Reverse Engineering Notes"). The DLL writes them;
// they are here so they can be tested without the game.
#pragma once

#include "enums/perfect_intake.h"

#include <stdint.h>


// PA from range code -10 without the re-rolls that pull values of 180 and 190 down: 170-200, from
// two random numbers.
int perfectIntake_getPotential(uint32_t spanRoll, uint32_t bonusRoll);

// CA from the top-up at its best: 55 % of PA (more after 17, never the age or club penalties),
// plus the best spread roll, always below PA.
int perfectIntake_getCurrent(int potential, int age);

// Adaptability, Ambition, Loyalty, Pressure, Professionalism, Sportsmanship and Temperament 20;
// Controversy 1.
void perfectIntake_fillPersonality(uint8_t personality[PersonalityLength]);

// Determination, Consistency, Important Matches and Versatility 20; Injury Proneness and Dirtiness
// 1 (stored x5).
void perfectIntake_setHiddenAttributes(uint8_t attributes[AttributeCount]);

// Adds the late developer mark to a player's development flags, keeping the others.
void perfectIntake_markLateDeveloper(uint8_t *developmentFlags);

// Raises each shaped multiplier in `best` to the archetype's, if it is higher.
void perfectIntake_raiseMultipliers(
	float best[AttributeCount],
	const float multipliers[AttributeCount]
);
