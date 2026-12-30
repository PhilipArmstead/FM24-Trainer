// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "enums/training_talk.h"

#include <stdbool.h>


typedef struct FormTalkInputs {
	float form;             // the average of his last five match ratings; 0 if he has none
	bool rated;             // the game scored both topics (he has ratings)
	int accept[TalkTopics]; // the evaluator's scores for the first line (sub_144CE6350)
	int resist[TalkTopics];
	int baseAccept; // A0 and R0, as in TalkInputs: they only change the size of the effect
	int baseResist;
	int professionalism, controversy; // 1-20
	int morale;                       // 1-20
	int moraleCeiling;                // the most the game lets it be now
	int recent[TalkTopics];           // talks on the topic in the last 30 days
	bool unavailable[TalkTopics];     // the game doesn't offer the topic now
} FormTalkInputs;
