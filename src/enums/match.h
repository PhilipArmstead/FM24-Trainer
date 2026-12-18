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
};
