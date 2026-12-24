// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/match_details.h"

#include "common/buffer.h"
#include "enums/match.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>


__attribute__((format(printf, 2, 3))) static bool
appendLine(ByteBuffer *out, const char *format, ...) {
	char line[MatchSearchLineLength];
	va_list arguments;
	va_start(arguments, format);
	const int length = vsnprintf(line, sizeof line, format, arguments);
	va_end(arguments);
	return length >= 0 && (size_t)length < sizeof line && buffer_append(out, line, (size_t)length);
}

// `part` as a whole percentage of `whole`, rounded as the game does.
static unsigned getPercentage(const unsigned part, const unsigned whole) {
	return (200 * part + whole) / (2 * whole);
}

static bool appendStatistics(
	const MatchDetails *details,
	const MatchPrediction *ending,
	const bool halfTime,
	ByteBuffer *out
) {
	const MatchSideStats *home = &details->sides[0];
	const MatchSideStats *away = &details->sides[1];
	const unsigned passes = home->passesCompleted + away->passesCompleted;
	// The game's possession is each side's share of the completed passes.
	const unsigned possession = passes ? getPercentage(home->passesCompleted, passes) : 50;
	const unsigned awayPossession = passes ? getPercentage(away->passesCompleted, passes) : 50;
	return appendLine(
					 out,
					 "\t%u\t%s\t%u\n",
					 ending->home.goals,
					 halfTime ? "Half-time" : "Full time",
					 ending->away.goals
				 ) &&
				 appendLine(out, "\t%u\tShots\t%u\n", home->shots, away->shots) &&
				 appendLine(out, "\t%u\tOn target\t%u\n", home->shotsOnTarget, away->shotsOnTarget) &&
				 appendLine(out, "\t%.2f\txG\t%.2f\n", home->expectedGoals, away->expectedGoals) &&
				 appendLine(out, "\t%u\tCorners\t%u\n", home->corners, away->corners) &&
				 appendLine(out, "\t%u\tFouls\t%u\n", home->fouls, away->fouls) &&
				 appendLine(
					 out, "\t%u\tYellow cards\t%u\n", ending->home.yellowCards, ending->away.yellowCards
				 ) &&
				 appendLine(
					 out,
					 "\t%u%%\tPasses completed\t%u%%\n",
					 home->passesAttempted ? getPercentage(home->passesCompleted, home->passesAttempted) : 0,
					 away->passesAttempted ? getPercentage(away->passesCompleted, away->passesAttempted) : 0
				 ) &&
				 appendLine(out, "\t%u%%\tPossession\t%u%%\n", possession, awayPossession);
}

static const char *nameIncident(const unsigned type) {
	switch (type) {
		case IncidentGoal: return "Goal";
		case IncidentOwnGoal: return "Own goal";
		case IncidentPenaltyGoal: return "Pen";
		case IncidentMissedPenalty: return "Missed pen";
		case IncidentRedCard: return "Red";
		case IncidentInjury: return "Injured";
		case IncidentSecondYellow: return "2nd yellow";
		case IncidentAssist:
		case IncidentWonAssist: return "Assist";
		case IncidentYellowCard: return "Yellow";
		default: return NULL;
	}
}

static bool
appendIncident(const MatchIncident *incident, const MatchNames *names, ByteBuffer *out) {
	const char *what = nameIncident(incident->type);
	if (!what) {
		return true;
	}
	char who[MatchNameLength + 16];
	const char *name = names->names[incident->side][incident->player];
	(void)snprintf(who, sizeof who, "%s: %s", what, name[0] ? name : "?");
	char when[16] = ""; // an assist goes under its goal
	if (incident->type != IncidentAssist && incident->type != IncidentWonAssist) {
		(void)snprintf(
			when,
			sizeof when,
			incident->added ? "%u'+%u" : "%u'",
			(unsigned)incident->minute,
			(unsigned)incident->added
		);
	}
	// An own goal is the other side's.
	const bool away = (incident->side == 1) != (incident->type == IncidentOwnGoal);
	return appendLine(out, "\t%s\t%s\t%s\n", away ? "" : who, when, away ? who : "");
}

bool matchDetails_append(
	const MatchDetails *details,
	const MatchPrediction *ending,
	const bool halfTime,
	const MatchNames *names,
	ByteBuffer *out
) {
	bool ok = appendStatistics(details, ending, halfTime, out);
	const MatchIncident *last = NULL;
	for (size_t i = 0; ok && i < details->incidentCount; ++i) {
		const MatchIncident *incident = &details->incidents[i];
		// The game records a second yellow card and then the red one it brings.
		const bool repeated = incident->type == IncidentRedCard && last &&
													last->type == IncidentSecondYellow && last->side == incident->side &&
													last->player == incident->player;
		ok = repeated || appendIncident(incident, names, out);
		last = incident;
	}
	return ok;
}
