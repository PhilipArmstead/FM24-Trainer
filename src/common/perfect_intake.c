// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/perfect_intake.h"

#include <string.h>


int perfectIntake_getPotential(const uint32_t spanRoll, const uint32_t bonusRoll) {
	const int potential =
		PerfectIntakePotentialLow + (int)(spanRoll % PerfectIntakePotentialSpan) + (int)(bonusRoll % 2);
	return potential < PerfectIntakeAbilityMax ? potential : PerfectIntakeAbilityMax;
}

int perfectIntake_getCurrent(const int potential, const int age) {
	// The top-up's age adjustment, in tenths of a percent: under 16 and at 16 it only takes away;
	// 17 gives +2.5 (its best branch), then +5 a year.
	const int bonus = age < 17 ? 0 : age == 17 ? 25 : (age - 17) * 50;
	int tenths = PerfectIntakeCurrentPercent * 10 + bonus;
	tenths = tenths < 1000 ? tenths : 1000;
	const int current = tenths * potential / 1000 + PerfectIntakeCurrentSpread;
	return current < potential ? current : potential - 1;
}

void perfectIntake_fillPersonality(uint8_t personality[PersonalityLength]) {
	memset(personality, PersonalityBest, PersonalityLength);
	personality[PersonalityControversy] = PersonalityWorst;
}

void perfectIntake_setHiddenAttributes(uint8_t attributes[AttributeCount]) {
	static const uint8_t best[] = {
		AttributeDetermination,
		AttributeConsistency,
		AttributeImportantMatches,
		AttributeVersatility,
	};
	static const uint8_t worst[] = {AttributeInjuryProneness, AttributeDirtiness};
	for (size_t i = 0; i < sizeof best; ++i) {
		attributes[best[i]] = AttributeBest * AttributeScale;
	}
	for (size_t i = 0; i < sizeof worst; ++i) {
		attributes[worst[i]] = AttributeWorst * AttributeScale;
	}
}

void perfectIntake_markLateDeveloper(uint8_t *developmentFlags) {
	*developmentFlags |= DevelopmentLateDeveloper;
}

void perfectIntake_raiseMultipliers(
	float best[AttributeCount],
	const float multipliers[AttributeCount]
) {
	for (int i = AttributeFirstShaped; i < AttributeCount; ++i) {
		best[i] = multipliers[i] > best[i] ? multipliers[i] : best[i];
	}
}
