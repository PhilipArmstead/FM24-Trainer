// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once


// What the max match experience cheat writes (knowledge base: "FM24 Training — Attribute Growth",
// §20), and how often.
enum MatchExperience {
	MatchExperienceHigh = 150, // points: band 6, the highest
	MatchExperienceLow = 1,    // for a player who has left: band -1
	AbilityCapTierHigh = 5,    // no cap on CA growth
	AbilityCapTierLow = 1,     // CA growth capped at 0.70 x PA
	MatchExperienceIntervalMs = 5000,
};
