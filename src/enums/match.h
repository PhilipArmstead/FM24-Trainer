// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once


// Serialised match bytes (match harness: match.c) and what the predictor accepts.
enum MatchRecord {
	MatchRecordMinBytes = 40,
	MatchRecordMaxBytes = 16 * 1024 * 1024, // a record is about 130 KB
	MatchRecordMagic0 = 0x09,
	MatchRecordMagic1 = 0x08,
	MatchRecordMarkOffset = 6,
	MatchRecordMark = '!',
	MatchMaxPlayers = 40,   // a matchday squad is far smaller
	MatchMaxIncidents = 64, // notable events kept of a future; a match has about 20
	MatchNameLength = 48,
	MatchTicksPerMinute = 240,
	MatchNoTick = -1,
	MatchPredictLineLength = 256,
	MatchPauseWaitMs = 60000, // a rebuild replays at most a whole match (about 3 s)
};

// Touchline shout codes (knowledge base: "FM24 Touchline Shouts"), and the test job's limits.
enum MatchShout {
	ShoutNone = 1,
	ShoutEncourage = 2,
	ShoutBerate = 256, // the highest code; each is a power of two
	ShoutCount = 8,
	ShoutMaxTick = 48000, // GAME_MATCH__Run stops every match by 48001
	ShoutLeadTicks =
		240, // a shout's least distance past the viewer, whose reports are ~120 ticks apart
	ShoutMaxChanges = 1024, // the most changes a record's list is reordered with (a match has ~30)
	// A queued shout's clock (ShoutClock) is ShoutTickMarker minus the tick it is for until the
	// recorder's hook stamps it; no real clock is negative.
	ShoutTickMarker = -1000000,
};

// A notable event's type, as the game's match panel shows them (MATCH_NOTABLE_EVENTS_PANEL).
enum MatchIncidentType {
	IncidentGoal = 1,
	IncidentOwnGoal = 2,
	IncidentPenaltyGoal = 3,
	IncidentMissedPenalty = 4,
	IncidentRedCard = 5,
	IncidentInjury = 6,
	IncidentSecondYellow = 14,
	IncidentAssist = 36,
	IncidentWonAssist = 37, // an assist too, by another route
	IncidentYellowCard = 38,
};

// What a searched future must achieve to be listed (bits of the search_poll job's "goals=").
enum MatchGoal {
	GoalBetterResult = 1,   // a better goal difference for the human side than the no-shout ending
	GoalNoInjuries = 2,     // no player of the human side goes off injured after the shout
	GoalNoCards = 4,        // no card for the human side after the shout
	GoalOpponentInjury = 8, // at least one opposition player goes off injured after the shout
	GoalOpponentReds = 16,  // at least one opposition player is sent off after the shout
	GoalAll = 31,
};

enum MatchSearch {
	MatchSearchStep = 60,      // ticks between candidate shout times: 15 seconds
	MatchSearchCoarsest = 64,  // steps between the first pass's times: 16 minutes
	MatchSearchMaxTicks = 512, // candidate times: over two hours at 15 seconds
	MatchSearchCheckpointTicks = MatchSearchStep * MatchSearchCoarsest,
	MatchSearchMaxCheckpoints = ShoutMaxTick / MatchSearchCheckpointTicks + 1,
	MatchSearchMaxShown = 200,   // futures a poll lists
	MatchSearchLineLength = 512, // a team talk's statement is up to about 200 bytes
	MatchSearchTimeLength = 16,
};

// Team talks to the whole team.
enum MatchTalkLimit {
	TalkCodeCount = 15,   // whole-team codes, each a power of two
	TalkGestureCount = 9, // none and the panel's eight
	TalkMaxCount = TalkCodeCount * TalkGestureCount,
	TalkMaxListeners = 26, // the panel's squad
	TalkTextLength = 384,
	// A searched talk's MatchFuture.shout is this plus its place in MatchTalks: clear of the shouts'
	// codes, and it fits the trainer's list item data.
	TalkFirstId = 0x1000,
	// What the game sends when a match goes on without a talk picked.
	TalkNoneGesture = 4,
	TalkNoneStatement = 1003,
};
