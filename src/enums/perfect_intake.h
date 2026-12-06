// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once


// What the perfect youth intake gives a human club's newgens.
enum PerfectIntake {
	PerfectIntakeType = 1,           // the best quality tier
	PerfectIntakeMaxCount = 25,      // the game's cap on templates, existing ones included
	PerfectIntakePotentialLow = 170, // PA range code -10: 170 + rand(30), then +rand(2)
	PerfectIntakePotentialSpan = 30,
	PerfectIntakeAbilityMax = 200,
	PerfectIntakeCurrentPercent = 55, // the CA top-up's best percentage of PA
	PerfectIntakeCurrentSpread = 4,   // its best roll: rand(10) - 5
	PerfectIntakePreviewRating = 20,  // 5 stars
	PerfectIntakePreviewGrade = 6,    // A
	PerfectIntakeNoGrade = 0xFF,      // no players in the group
	PersonalityLength = 8,
	PersonalityBest = 20,
	PersonalityWorst = 1,
	PersonalityControversy = 7, // the only negative one
	AttributeCount = 69,
	AttributeFirstShaped = 15, // archetype multipliers before this are unused
	AttributeScale = 5,        // attributes are stored as value x 5
	AttributeBest = 20,
	AttributeWorst = 1,
	AttributeDirtiness = 56,
	AttributeConsistency = 59,
	AttributeImportantMatches = 62,
	AttributeInjuryProneness = 63,
	AttributeVersatility = 64,
	AttributeDetermination = 66,
	DevelopmentLateDeveloper = 0x40, // in PlayerDevelopmentFlags
};
