// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/training_talk.h"

#include <stddef.h>


const uint8_t talkGestureIds[TalkTopics][TalkGestures] = {{0, 12, 11, 26}, {0, 2, 13, 12}};
const char *const talkGestureNames[TalkTopics][TalkGestures] = {
	{"none", "arm around", "pat on shoulder", "handshake"},
	{"none", "point finger", "beckon", "arm around"},
};

// Reply lines seen: the topics' replies, then back-down follow-ups.
static const TalkReplyRange replies[] = {
	{1755, 1757, TalkPositive},
	{1758, 1758, TalkQuestioned},
	{1760, 1762, TalkRejected},
	{1764, 1764, TalkOverused},
	{1260, 1262, TalkPositive},
	{1263, 1263, TalkQuestioned},
	{1265, 1267, TalkRejected},
	{1255, 1255, TalkOverused},
	{1840, 1840, TalkPositive},
	{1842, 1842, TalkPositive},
	{1847, 1847, TalkRejected},
};

// S: how far the rating supports the talk (positive) or contradicts it (negative).
static int getJudgement(const TalkInputs *inputs, const TalkTopic topic) {
	const int base = inputs->rating != 0.0f ? (int)((inputs->rating - 7.0f) * 100.0f / 1.5f)
																					: (100 * inputs->trainingRating - 1000) / 5;
	const float p = (float)(inputs->professionalism + inputs->ambition) / 40.0f;
	return topic == TalkPraise ? base - (int)(20.0f * p) : -((int)(50.0f * (1.0f - p)) + base);
}

// The praise bonus and the gesture, then the reply.
static void finishReply(
	const TalkInputs *inputs,
	const TalkTopic topic,
	const TalkGesture gesture,
	TalkResult *r
) {
	r->accept = r->storedAccept;
	r->resist = r->storedResist;
	const int tone = TalkToneWeight * inputs->tone[topic][gesture];
	if (tone < 0) {
		r->resist -= tone;
	}
	if (topic == TalkPraise) {
		r->accept += r->overused ? TalkOverusedPraiseBonus : TalkPraiseBonus;
	}
	if (tone > 0) {
		r->accept += tone;
	}
	if (r->accept >= r->resist) {
		r->reply = r->disagrees ? TalkQuestioned : TalkPositive;
	} else {
		r->reply = r->overused ? TalkOverused : TalkRejected;
	}
}

TalkResult
trainingTalk_evaluate(const TalkInputs *inputs, const TalkTopic topic, const TalkGesture gesture) {
	TalkResult r = {.storedAccept = inputs->baseAccept, .storedResist = inputs->baseResist};
	const int s = getJudgement(inputs, topic);
	if (s >= 0) {
		r.storedAccept += s;
	} else {
		r.storedResist -= s;
		r.disagrees = true;
	}
	const int n = inputs->recent[topic] < TalkOveruseCap ? inputs->recent[topic] : TalkOveruseCap;
	if (n > 0) {
		const float rate = (float)(inputs->controversy - inputs->professionalism + 21) * 0.015f + 0.4f;
		const int added = (int)(rate * 100.0f) * n / 3;
		r.overused = added > r.storedResist - r.storedAccept;
		r.storedResist += added;
	}
	finishReply(inputs, topic, gesture, &r);
	return r;
}

TalkResult trainingTalk_backDown(
	const TalkInputs *inputs,
	const TalkTopic topic,
	const TalkGesture gesture,
	const TalkResult *first
) {
	// A follow-up skips the judgement and overuse, so the reason and disagreement are gone.
	const int sum = inputs->professionalism + inputs->loyalty + inputs->temperament;
	TalkResult r = {
		.storedAccept = first->storedAccept + 100 * sum / 60,
		.storedResist = first->storedResist,
	};
	finishReply(inputs, topic, gesture, &r);
	return r;
}

static int rankPlan(const TalkPlan *plan) {
	if (!plan->talk) {
		return TalkPlanNone;
	}
	if (plan->result.reply == TalkQuestioned) {
		return TalkPlanQuestioned;
	}
	return plan->backDown ? TalkPlanBackDown : TalkPlanPositive;
}

static bool isBetterPlan(const TalkPlan *candidate, const TalkPlan *best) {
	const int a = rankPlan(candidate);
	const int b = rankPlan(best);
	if (a != b) {
		return a > b;
	}
	if ((candidate->gesture == TalkNoGesture) != (best->gesture == TalkNoGesture)) {
		return candidate->gesture == TalkNoGesture; // a gesture only adds risk
	}
	return candidate->result.accept - candidate->result.resist >
				 best->result.accept - best->result.resist;
}

TalkPlan trainingTalk_plan(const TalkInputs *inputs) {
	TalkPlan best = {0};
	for (int topic = 0; topic < TalkTopics; ++topic) {
		for (int gesture = 0; gesture < TalkGestures && !inputs->unavailable[topic]; ++gesture) {
			TalkPlan candidate = {
				.talk = true,
				.topic = (TalkTopic)topic,
				.gesture = (TalkGesture)gesture,
				.result = trainingTalk_evaluate(inputs, (TalkTopic)topic, (TalkGesture)gesture),
			};
			TalkReply reply = candidate.result.reply;
			if (topic == TalkPraise && (reply == TalkRejected || reply == TalkOverused)) {
				candidate.backDown = true;
				candidate.result =
					trainingTalk_backDown(inputs, (TalkTopic)topic, (TalkGesture)gesture, &candidate.result);
			}
			reply = candidate.result.reply;
			candidate.talk = reply == TalkPositive || reply == TalkQuestioned;
			if (candidate.talk && isBetterPlan(&candidate, &best)) {
				best = candidate;
			}
		}
	}
	return best;
}

bool trainingTalk_classifyReply(const unsigned line, TalkReply *reply) {
	for (size_t i = 0; i < sizeof replies / sizeof replies[0]; ++i) {
		if (line >= replies[i].first && line <= replies[i].last) {
			*reply = replies[i].reply;
			return true;
		}
	}
	return false;
}
