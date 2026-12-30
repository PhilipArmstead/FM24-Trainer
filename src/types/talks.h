// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "enums/talks.h"
#include "types/form_talk.h"
#include "types/game.h"
#include "types/training_talk.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>


typedef struct Talker {
	uint8_t *player; // the player record
	uint8_t *person; // the person in the people list
	char name[TalkerNameLength];
	TalkInputs inputs;   // training talks
	FormTalkInputs form; // form talks
	TalkPlan plan;
	bool read; // the inputs were read
	TalkOutcome outcome;
	TalkReply reply;
	unsigned line; // the last reply line
	// How long holding the talk waited for the conversation and the replies (milliseconds).
	double conversationWaitMs;
	double replyWaitMs;
} Talker;

typedef struct TalkPlanning {
	TalkKind kind;
	uint8_t *manager;       // complete object
	uint8_t *managerPerson; // in the people list
	uint8_t *trainingManager;
	Talker *talkers;
	size_t count;
} TalkPlanning;

typedef struct TalkPayload {
	uint8_t bytes[TalkPayloadSize];
	size_t size;
} TalkPayload;

// One message to post (frozen).
typedef struct TalkPost {
	uint32_t fourcc;
	uint8_t *people[2]; // written before the payload if set
	const TalkPayload *payload;
	bool sent;
} TalkPost;

// Messages posted in order within one freeze; posting stops at the first that fails.
typedef struct TalkPostBatch {
	TalkPost posts[TalkPostsPerBatch];
	size_t count;
} TalkPostBatch;

// A lookup of a player's conversation (frozen).
typedef struct ConversationSearch {
	const TalkPlanning *planning;
	const Talker *talker;
	uint8_t *conversation; // NULL if there is none
} ConversationSearch;

// A wait for the player's reply after efore (the last line when the manager spoke).
typedef struct ReplySearch {
	const uint8_t *conversation;
	const uint8_t *before;
	Talker *talker;
	uint32_t player; // the player's reference, as lines name their speaker
	bool heard;      // the player said a line after `before`
} ReplySearch;

typedef struct ConversationLine {
	uint8_t *line; // the line, or NULL
	uint32_t speaker;
	uint32_t id;
} ConversationLine;

// The messages' sender. The game delivers replies to it as to a UI panel, through its vtable.
typedef struct TalkSender {
	const VoidFn *vtable;
	uint8_t fields[TalkSenderFieldsSize]; // zeros, should the game read a panel's fields
} TalkSender;
