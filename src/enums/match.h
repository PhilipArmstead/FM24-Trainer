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
	MatchMaxPlayers = 40, // a matchday squad is far smaller
	MatchTicksPerMinute = 240,
	MatchNoTick = -1,
	MatchPredictLineLength = 256,
	MatchPauseWaitMs = 60000, // a rebuild replays at most a whole match (about 3 s)
};

// Touchline shout codes (knowledge base: "FM24 Touchline Shouts"), and the test job's limits.
enum MatchShout {
	ShoutNone = 1,
	ShoutEncourage = 2,
	ShoutBerate = 256,      // the highest code; each is a power of two
	ShoutMaxDelay = 24000,  // ticks: about a match
	ShoutMaxChanges = 1024, // the most changes a record's list is reordered with (a match has ~30)
	// A queued shout's clock (ShoutClock) is ShoutDelayMarker minus its delay until the recorder's
	// hook stamps it; no real clock is negative.
	ShoutDelayMarker = -1000000,
};
