// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/form_talk.h"

#include "enums/form_talk.h"


static int clamp(const int value, const int low, const int high) {
	return value < low ? low : value > high ? high : value;
}

TalkResult formTalk_evaluate(const FormTalkInputs *inputs, const TalkTopic topic) {
	TalkResult r = {.storedAccept = inputs->accept[topic], .storedResist = inputs->resist[topic]};
	const int n = clamp(inputs->recent[topic], 0, TalkOveruseCap);
	if (n > 0) {
		const float rate = (float)(inputs->controversy - inputs->professionalism + 21) * 0.015f + 0.4f;
		const int added = (int)(rate * 100.0f) * n / TalkOveruseCap;
		r.overused = added > r.storedResist - r.storedAccept;
		r.storedResist += added;
	}
	r.accept = r.storedAccept;
	r.resist = r.storedResist;
	if (r.accept >= r.resist) {
		r.reply = TalkPositive;
	} else {
		r.reply = r.overused ? TalkOverused : TalkRejected;
	}
	return r;
}

int formTalk_predictMoraleGain(const FormTalkInputs *inputs, const TalkResult *result) {
	const int will =
		clamp(inputs->baseAccept - inputs->baseResist, -FormTalkMaxWill, FormTalkMaxWill);
	const int margin = clamp(result->accept - result->resist, 0, FormTalkMaxMargin) + will / 2;
	const int size = margin >= FormTalkLargeMargin ? 2 : margin >= FormTalkMediumMargin ? 1 : 0;
	float gain = (float)(2 + size) * 0.5f; // halved, as his reply doesn't end the chat
	if (inputs->morale > FormTalkHappyMorale) {
		gain *= 1.0f - 0.5f * (float)(inputs->morale - FormTalkHappyMorale) / 9.0f;
	}
	const int room = inputs->moraleCeiling - inputs->morale;
	return clamp((int)gain, 0, room > 0 ? room : 0);
}

TalkPlan formTalk_plan(const FormTalkInputs *inputs) {
	for (int topic = 0; inputs->rated && topic < TalkTopics; ++topic) {
		const TalkResult result = formTalk_evaluate(inputs, (TalkTopic)topic);
		if (!inputs->unavailable[topic] && result.reply == TalkPositive &&
				(topic == TalkPraise || formTalk_predictMoraleGain(inputs, &result) > 0)) {
			return (TalkPlan){.talk = true, .topic = (TalkTopic)topic, .result = result};
		}
	}
	return (TalkPlan){0};
}
