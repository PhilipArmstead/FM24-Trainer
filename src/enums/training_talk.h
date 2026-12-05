// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once


typedef enum TalkTopic { TalkPraise, TalkCriticise, TalkTopics } TalkTopic;

// The training quick chat's three greeting gestures, which depend on the topic (talkGestureIds);
// TalkNoGesture adds nothing.
typedef enum TalkGesture {
	TalkNoGesture,
	TalkGesture1,
	TalkGesture2,
	TalkGesture3,
	TalkGestures,
} TalkGesture;

typedef enum TalkReply {
	TalkRejected,   // pushes back (reason 345); backing down may still end it positively
	TalkOverused,   // pushes back as overused (reason 457)
	TalkQuestioned, // accepts but questions it (1758/1263); its effect has not been measured
	TalkPositive,
} TalkReply;

enum TalkConstant {
	TalkTopicPraiseId = 1007,
	TalkTopicCriticiseId = 1001,
	TalkOveruseDays = 30, // sub_1429E97A0's window for both topics
	TalkOveruseCap = 3,
	// The manager's lines (the conversation's line ids, as the quick chat sends them).
	TalkLinePraise = 1750,
	TalkLineCriticise = 1250,
	TalkLineBackDown = 1795, // seen after a praise push-back
};

// The evaluator's weights (training_talk.c).
enum TalkWeight {
	TalkPraiseBonus = 25,
	TalkOverusedPraiseBonus = 12,
	TalkToneWeight = 2, // k for topics 1000-1106
};

// How good a plan is, worst first (trainingTalk_plan).
enum TalkPlanRank {
	TalkPlanNone,
	TalkPlanQuestioned,
	TalkPlanBackDown,
	TalkPlanPositive,
};
