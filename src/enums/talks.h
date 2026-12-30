// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once


typedef enum TalkKind {
	TalkKindTraining, // how the player trains
	TalkKindForm,     // his recent match ratings
	TalkKinds,
} TalkKind;

// What happened when a talk was held (job_talks.c).
typedef enum TalkOutcome {
	TalkOutcomeNone,           // not held (nothing planned)
	TalkOutcomeReplied,        // the talker's `reply` holds the reply
	TalkOutcomeUnknownReply,   // the player replied with a line trainingTalk_classifyReply lacks
	TalkOutcomeNoConversation, // the conversation did not start within TalkReplyTimeoutMs
	TalkOutcomeNoReply,        // no reply line came within TalkReplyTimeoutMs
	TalkOutcomeFailed,         // a message could not be sent
} TalkOutcome;

enum TalkMessage {
	TalkReplyTimeoutMs = 10000,
	// Each conversation lookup pauses the game, so it is polled less often than the reply, which is
	// only read. The game handles the messages in between.
	TalkConversationPollMs = 10,
	TalkReplyPollMs = 5,
	TalkTimerResolutionMs = 1, // while talks are held, so the polls' and freeze's sleeps are short
	TalkPostsPerBatch = 2,
	TalkPayloadSize = 32,
	TalkSenderSlots = 64,
	TalkSenderFieldsSize = 256,
	TalkerNameLength = 128,
	TalkLineLength = 512, // longest line of the table
	// The quick chat's messages (sub_143393E20's fourccs).
	FourccStart = 0x63656870,   // "cehp": start the conversation (the player, the manager, ...)
	FourccOpen = 0x69646174,    // "idat": open the conversation
	FourccGesture = 0x63707267, // "cprg": the greeting gesture
	FourccLine = 0x63707263,    // "cprc": say a line
	FourccClose = 0x63726373,   // "crcs": sent after an accepted talk
	FourccEnd = 0x65636F6E,     // "econ": end the conversation on a topic
	TalkReferenceTag = 1,       // a reference's first byte, then its u32
};
