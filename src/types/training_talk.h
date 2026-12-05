// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "enums/training_talk.h"

#include <stdbool.h>
#include <stdint.h>


typedef struct TalkInputs {
	int baseAccept;     // A0, sub_144F41100
	int baseResist;     // R0, sub_144F41650
	float rating;       // the UI's decimal training rating (sub_1438CD8B0); 0 if it has none yet
	int trainingRating; // the u8 rating, used when `rating` is 0
	int professionalism, ambition, loyalty, temperament, controversy; // 1-20
	int recent[TalkTopics];             // talks on the topic in the last 30 days (sub_1433D4FC0)
	int tone[TalkTopics][TalkGestures]; // each gesture's T (-10..10, sub_143164170); [t][0] is 0
	bool unavailable[TalkTopics];       // the game doesn't offer the topic now (sub_1433B0870)
} TalkInputs;

typedef struct TalkResult {
	int accept, resist;             // after the bonus and gesture: the reply compares these
	int storedAccept, storedResist; // as a follow-up starts from them (before the bonus and gesture)
	bool disagrees;                 // the player thinks the opposite of the talk (reason 345)
	bool overused;                  // reason 457
	TalkReply reply;
} TalkResult;

typedef struct TalkPlan {
	bool talk; // false: nothing is predicted to be accepted
	TalkTopic topic;
	TalkGesture gesture;
	bool backDown;     // push-back expected: back down (the top option) to end positively
	TalkResult result; // the reply that ends the talk (after backing down, if any)
} TalkPlan;

// A range of the player's reply line ids that mean the same reply.
typedef struct TalkReplyRange {
	uint16_t first, last;
	TalkReply reply;
} TalkReplyRange;
