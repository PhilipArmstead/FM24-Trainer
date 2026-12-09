// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

// How a player reacts to the manager praising (topic 1007) or criticising (1001) his training, as
// the game's evaluator sub_144D08770 decides it, and the talk to give each player. The DLL reads
// the inputs from the game; the decision is here so it can be tested without it.
#pragma once

#include "types/training_talk.h"

#include <stdbool.h>
#include <stdint.h>


// The game's ids of each topic's gestures (0: none): praise offers put arm around, pat on shoulder
// and handshake; criticism offers point finger, beckon with hand and put arm around.
extern const uint8_t talkGestureIds[TalkTopics][TalkGestures];
extern const char *const talkGestureNames[TalkTopics][TalkGestures];

TalkResult trainingTalk_evaluate(const TalkInputs *inputs, TalkTopic topic, TalkGesture gesture);

// The best talk the game offers: a positive reply, else a questioned acceptance. A talk predicted
// to be pushed back is never planned: backing down was predicted wrongly and dropped morale.
// Within each, no gesture unless one changes the reply, then the widest margin.
TalkPlan trainingTalk_plan(const TalkInputs *inputs);

// What the player's reply line means; false for a line not seen yet.
bool trainingTalk_classifyReply(unsigned line, TalkReply *reply);
