// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "enums/match.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>


// One side's totals at the end of a predicted match.
typedef struct MatchSide {
	unsigned goals;
	unsigned yellowCards;
	unsigned redCards;
	unsigned injuredOff; // players who went off injured
	bool human;          // a human makes this side's in-match changes
} MatchSide;

// The ending a replay of the session's record reached.
typedef struct MatchPrediction {
	MatchSide home;
	MatchSide away;
	uint32_t recordTick; // the latest change in the record, -1 if it holds none
	size_t changes;      // how many changes the record holds
	bool finished;
} MatchPrediction;

typedef struct MatchSideStats {
	unsigned shots;
	unsigned shotsOnTarget;
	unsigned corners;
	unsigned fouls;
	unsigned passesAttempted;
	unsigned passesCompleted;
	double expectedGoals;
} MatchSideStats;

typedef struct MatchIncident {
	uint8_t type;   // MatchIncidentType
	uint8_t side;   // the player's, 0 home, 1 away
	uint8_t player; // his place in MatchNames
	uint8_t minute;
	uint8_t added; // minutes of stoppage time past `minute`
} MatchIncident;

// What the match panel would show: the sides' statistics (home, away) and the notable events.
typedef struct MatchDetails {
	MatchSideStats sides[2];
	MatchIncident incidents[MatchMaxIncidents];
	size_t incidentCount;
} MatchDetails;

// The squads' names by squad index (home, away), "" if unknown.
typedef struct MatchNames {
	char names[2][MatchMaxPlayers][MatchNameLength];
} MatchNames;

// A searched future: the team shout `shout` at `tick`, and the ending it leads to.
typedef struct MatchFuture {
	uint32_t shout;
	uint32_t tick;
	int goalDifference;      // the human side's, at the end
	MatchPrediction atShout; // the match when the shout goes in
	MatchPrediction ending;
	MatchDetails details;
} MatchFuture;
