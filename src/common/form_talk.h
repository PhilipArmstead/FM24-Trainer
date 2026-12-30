// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

// Praising and criticising a player's recent form, as the game's evaluator sub_144D0FE90 decides it
// (knowledge base: "FM24 Praising and Criticising Form"). The reply to the first line isn't random.
#pragma once

#include "types/form_talk.h"
#include "types/training_talk.h"


// The reply to the topic's plain line, without a gesture.
TalkResult formTalk_evaluate(const FormTalkInputs *inputs, TalkTopic topic);

// What accepted criticism adds to his morale; often 0.
int formTalk_predictMoraleGain(const FormTalkInputs *inputs, const TalkResult *result);

// Praise if he will accept it, otherwise criticism if he will accept it and gain morale.
TalkPlan formTalk_plan(const FormTalkInputs *inputs);
