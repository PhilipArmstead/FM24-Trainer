// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

// Jobs "training_talks" and "form_talks". The first is a training talk with every player under
// contract with the human manager's club (U21 and U18 players included: their contracts are with
// the first team). For each it reads the evaluator's inputs from the game (the base scores, the
// decimal training rating, the 30-day topic counts, each gesture's tone, five personality values)
// and picks the talk with trainingTalk_plan. It then holds each talk through the game's own quick
// chat messages, as the panel sends them, and reads the player's reply from the conversation. Only
// the topics the game offers at the time are planned (its Praise/Criticise buttons). It writes a
// text table. The second does the same for the players' recent form, with the game's own scores and
// formTalk_plan.

#include "common/buffer.h"
#include "common/files.h"
#include "common/form_talk.h"
#include "common/training_talk.h"
#include "dll/database.h"
#include "dll/freeze.h"
#include "dll/game.h"
#include "dll/job.h"
#include "dll/log.h"
#include "dll/memory.h"
#include "dll/poll.h"
#include "enums/form_talk.h"
#include "types/talks.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
// clang-format off: timeapi.h needs windows.h first, which alphabetical include sorting breaks
#include <timeapi.h>
// clang-format on


static const char *const replyNames[] = {"rejected", "overused", "questions*", "positive"};

static const char *const jobNames[TalkKinds] = {"training_talks", "form_talks"};

// Each kind's topics and the lines that open them.
static const int16_t topicIds[TalkKinds][TalkTopics] = {
	{TalkTopicPraiseId, TalkTopicCriticiseId},
	{FormTalkTopicPraiseId, FormTalkTopicCriticiseId},
};
static const int32_t openers[TalkKinds][TalkTopics] = {
	{TalkLinePraise, TalkLineCriticise},
	{FormTalkLinePraise, FormTalkLineCriticise},
};
// Accepted criticism, unlike accepted praise, waits for the manager's closing line. Without it the
// game doesn't count the talk at once and still offers it.
static const int32_t criticismClosers[TalkKinds] = {
	TalkLineCloseCriticism,
	FormTalkLineCloseCriticism,
};

static VoidFn senderVtable[TalkSenderSlots];
static TalkSender sender = {.vtable = senderVtable};

// Every slot of the sender's vtable: does nothing and returns 0 (the game calls +32 and +56).
static intptr_t ignoreReply(void) {
	return 0;
}

static void initSender(void) {
	for (size_t i = 0; i < TalkSenderSlots; ++i) {
		senderVtable[i] = (VoidFn)ignoreReply;
	}
}

// The virtual base at `slot` of the object's vbtable, as the evaluator passes it, or NULL.
static uint8_t *getVirtualBase(uint8_t *object, const int slot) {
	uint8_t *table = NULL;
	int32_t offset = 0;
	if (!object || !memory_readPointer(object, Vbtable, &table) ||
			!memory_read(table + slot, &offset, sizeof offset)) {
		return NULL;
	}
	return object + Vbtable + offset;
}

static VoidFn getVirtualFunction(const uint8_t *object, const unsigned slot) {
	uint8_t *vtable = NULL;
	uint8_t *function = NULL;
	(void)memory_readPointer(object, 0, &vtable);
	(void)memory_readPointer(vtable, slot, &function);
	return game_getFunctionAt(function);
}

static int getPersonality(uint8_t *object, const unsigned slot) {
	return ((PersonalityGetterFn)getVirtualFunction(object, slot))(object);
}

// How often the manager has raised the topic with the player lately, and whether the game offers
// it.
static void readTopic(
	const TalkPlanning *planning,
	const Talker *talker,
	const TalkTopic topic,
	int *recent,
	bool *unavailable
) {
	const int16_t id = topicIds[planning->kind][topic];
	*recent = ((TalkTopicCountFn)game_getFunction(RvaTalkTopicCount))(
		getVirtualBase(planning->manager, VbaseSlot8),
		getVirtualBase(talker->player, VbaseSlot4),
		id,
		TalkOveruseDays,
		0
	);
	*unavailable = !((TalkOfferedFn)game_getFunction(RvaTalkOffered))(
		*(void **)game_getAddress(RvaInteractionManager),
		(uint16_t)id,
		planning->managerPerson,
		talker->person,
		NULL,
		NULL,
		NULL,
		0,
		0
	);
}

static bool readInputs(const TalkPlanning *planning, Talker *talker) {
	uint8_t *player = talker->player;
	uint8_t *player8 = getVirtualBase(player, VbaseSlot8);
	uint8_t *manager8 = getVirtualBase(planning->manager, VbaseSlot8);
	uint8_t *player4 = getVirtualBase(player, VbaseSlot4);
	uint8_t *tonePlayer = getVirtualBase(player8, VbaseSlot4);
	uint8_t *toneManager = getVirtualBase(manager8, VbaseSlot4);
	if (!player8 || !manager8 || !player4 || !tonePlayer || !toneManager) {
		return false;
	}
	TalkInputs *in = &talker->inputs;
	in->baseAccept = ((TalkBaseFn)game_getFunction(RvaTalkBaseAccept))(player8, manager8, 1);
	in->baseResist = ((TalkBaseFn)game_getFunction(RvaTalkBaseResist))(player8, manager8, 1);
	in->rating = ((TrainingRatingFloatFn)game_getFunction(RvaTrainingRatingFloat))(
		planning->trainingManager, player, 0, NULL, 0, 0
	);
	in->trainingRating = player[PlayerTrainingRating];
	const TalkGestureToneFn tone = (TalkGestureToneFn)game_getFunction(RvaTalkGestureTone);
	for (unsigned topic = 0; topic < TalkTopics; ++topic) {
		readTopic(planning, talker, (TalkTopic)topic, &in->recent[topic], &in->unavailable[topic]);
		for (unsigned gesture = 1; gesture < TalkGestures; ++gesture) {
			// The tone is a signed byte (-10..10), so widening it keeps its sign.
			in->tone[topic][gesture] =
				(int)tone(tonePlayer, talkGestureIds[topic][gesture], toneManager, 0);
		}
	}
	in->ambition = getPersonality(tonePlayer, TalkVfAmbition);
	in->controversy = getPersonality(tonePlayer, TalkVfControversy);
	in->loyalty = getPersonality(tonePlayer, TalkVfLoyalty);
	in->professionalism = getPersonality(tonePlayer, TalkVfProfessionalism);
	in->temperament = getPersonality(tonePlayer, TalkVfTemperament);
	return true;
}

// The average of the player's last match ratings, as the evaluator takes it; 0 if he has none.
static float readForm(uint8_t *player) {
	uint8_t *source = NULL;
	if (!memory_readPointer(game_getAddress(RvaPlayerStatsSource), 0, &source) || !source) {
		return 0.0f;
	}
	const uint8_t *stats =
		((PlayerStatsFn)getVirtualFunction(source, FormVfPlayerStats))(source, player, 1);
	int8_t ratings[FormTalkRatings] = {0};
	if (!stats || !memory_read(stats + FormRatings, ratings, sizeof ratings)) {
		return 0.0f;
	}
	int sum = 0;
	int count = 0;
	for (size_t i = 0; i < FormTalkRatings; ++i) {
		sum += abs(ratings[i]);
		count += ratings[i] != 0;
	}
	return count ? (float)sum / (10.0f * (float)count) : 0.0f;
}

static bool readFormInputs(const TalkPlanning *planning, Talker *talker) {
	uint8_t *player = talker->player;
	uint8_t *player8 = getVirtualBase(player, VbaseSlot8);
	uint8_t *manager8 = getVirtualBase(planning->manager, VbaseSlot8);
	uint8_t *person = getVirtualBase(player8, VbaseSlot4);
	if (!player8 || !manager8 || !person || !getVirtualBase(player, VbaseSlot4)) {
		return false;
	}
	static const int tones[TalkTopics] = {FormTalkTonePraise, FormTalkToneCriticise};
	const FormTalkScoresFn score = (FormTalkScoresFn)game_getFunction(RvaFormTalkScores);
	FormTalkInputs *in = &talker->form;
	in->form = readForm(player);
	in->rated = in->form > 0.0f;
	for (unsigned topic = 0; topic < TalkTopics; ++topic) {
		int32_t accept = 0;
		int32_t resist = 0;
		in->rated =
			in->rated && score(player, tones[topic], 1, &accept, &resist, openers[TalkKindForm][topic]);
		in->accept[topic] = accept;
		in->resist[topic] = resist;
		readTopic(planning, talker, (TalkTopic)topic, &in->recent[topic], &in->unavailable[topic]);
	}
	in->baseAccept = ((TalkBaseFn)game_getFunction(RvaTalkBaseAccept))(player8, manager8, 1);
	in->baseResist = ((TalkBaseFn)game_getFunction(RvaTalkBaseResist))(player8, manager8, 1);
	in->professionalism = getPersonality(person, TalkVfProfessionalism);
	in->controversy = getPersonality(person, TalkVfControversy);
	in->morale = player[PlayerMorale];
	in->moraleCeiling =
		((MoraleClampFn)game_getFunction(RvaMoraleClamp))(player, FormTalkMaxMorale, 1);
	return true;
}

// Runs on freeze_run's worker thread while the game's own threads are paused.
static void planAll(void *context) {
	const TalkPlanning *planning = context;
	game_initThread();
	for (size_t i = 0; i < planning->count; ++i) {
		Talker *talker = &planning->talkers[i];
		if (planning->kind == TalkKindForm) {
			talker->read = readFormInputs(planning, talker);
			if (talker->read) {
				talker->plan = formTalk_plan(&talker->form);
			}
			continue;
		}
		talker->read = readInputs(planning, talker);
		if (talker->read) {
			talker->plan = trainingTalk_plan(&talker->inputs);
		}
	}
}

// Builds and posts one message, as the quick chat panel does (sub_140EC32B0); frozen.
static void postMessage(TalkPost *post) {
	_Alignas(16) uint8_t message[MessageSize] = {0};
	((MessageCreateFn)game_getFunction(RvaMessageCreate))(
		message, post->fourcc, &sender, InteractionService
	);
	uint8_t *stream = NULL;
	uint32_t error = 1;
	bool written = true;
	for (size_t i = 0; i < 2 && post->people[i]; ++i) {
		written &= ((PersonWriteFn)game_getFunction(RvaPersonWrite))(
			post->people[i], message + MessageOutput, NULL
		);
	}
	if (written && memory_readPointer(message, MessageOutput, &stream) && stream) {
		((MessageWriteFn)getVirtualFunction(stream, MessageWriteSlot))(
			stream, post->payload->bytes, (int64_t)post->payload->size
		);
		(void)memory_read(stream + MessageWriteError, &error, sizeof error);
	}
	post->sent = error == 0;
	if (post->sent) {
		((MessageFn)game_getFunction(RvaMessagePost))(message);
	}
	((MessageFn)game_getFunction(RvaMessageDestroy))(message);
}

// Posts the batch's messages in order; frozen.
static void postBatch(void *context) {
	TalkPostBatch *batch = context;
	game_initThread();
	for (size_t i = 0; i < batch->count; ++i) {
		postMessage(&batch->posts[i]);
		if (!batch->posts[i].sent) {
			break;
		}
	}
}

// Posts the batch in one freeze; true if every message was sent.
static bool sendBatch(TalkPostBatch *batch) {
	if (freeze_run(postBatch, batch) != FreezeOk) {
		return false;
	}
	for (size_t i = 0; i < batch->count; ++i) {
		if (!batch->posts[i].sent) {
			return false;
		}
	}
	return true;
}

static bool sendMessage(const uint32_t fourcc, const TalkPayload *payload) {
	TalkPostBatch batch = {.posts = {{.fourcc = fourcc, .payload = payload}}, .count = 1};
	return sendBatch(&batch);
}

static void appendPayload(TalkPayload *p, const void *bytes, const size_t size) {
	memcpy(p->bytes + p->size, bytes, size);
	p->size += size;
}

static uint32_t getPersonReference(const uint8_t *person) {
	uint32_t row = 0;
	(void)memory_read(person + PersonRowId, &row, sizeof row);
	return PersonReference | row;
}

static void appendReference(TalkPayload *p, const uint8_t *person) {
	const uint8_t tag = TalkReferenceTag;
	const uint32_t reference = getPersonReference(person);
	appendPayload(p, &tag, 1);
	appendPayload(p, &reference, sizeof reference);
}

// The two people and the slot, which every message starts with but "cprc".
static TalkPayload buildParticipants(const TalkPlanning *planning, const Talker *talker) {
	TalkPayload p = {0};
	const uint8_t slot = ConversationSlot;
	appendReference(&p, planning->managerPerson);
	appendReference(&p, talker->person);
	appendPayload(&p, &slot, 1);
	return p;
}

static bool sendLine(const TalkPlanning *planning, const Talker *talker, const int32_t line) {
	TalkPayload p = {0};
	const uint8_t slot = ConversationSlot;
	const uint8_t flags[2] = {0, 0}; // the panel's bytes at +705 and +672, 0 in every captured talk
	const int32_t none = -1;
	appendPayload(&p, &slot, 1);
	appendPayload(&p, &line, sizeof line);
	appendPayload(&p, flags, sizeof flags);
	appendReference(&p, planning->managerPerson);
	appendReference(&p, talker->person);
	appendPayload(&p, &none, sizeof none);
	return sendMessage(FourccLine, &p);
}

// The player's quick chat conversation, as the "cprc" handler finds it; frozen.
static void findConversation(void *context) {
	ConversationSearch *search = context;
	game_initThread();
	uint8_t *person = search->planning->managerPerson;
	uint8_t *interaction = ((InteractionFn)getVirtualFunction(person, PersonVfInteraction))(person);
	uint32_t uniqueId = 0;
	(void)memory_read(search->talker->person + PersonUniqueId, &uniqueId, sizeof uniqueId);
	search->conversation = interaction
													 ? ((ConversationFindFn)game_getFunction(RvaConversationFind))(
															 interaction, ConversationKind, uniqueId, ConversationSlot, -1, 0
														 )
													 : NULL;
}

static bool hasConversation(void *context) {
	ConversationSearch *search = context;
	return freeze_run(findConversation, search) == FreezeOk && search->conversation;
}

// Waits for the conversation "cehp" starts.
static uint8_t *awaitConversation(const TalkPlanning *planning, Talker *talker) {
	ConversationSearch search = {.planning = planning, .talker = talker};
	const double started = poll_getMilliseconds();
	const bool found =
		poll_waitUntil(hasConversation, &search, TalkReplyTimeoutMs, TalkConversationPollMs);
	talker->conversationWaitMs = poll_getMilliseconds() - started;
	return found ? search.conversation : NULL;
}

// The conversation's lines (begin, end), or false. The game drops the conversation from the
// manager's list once the talk has its final reply, so this reads the object found earlier, while
// it is still the conversation (its vtable).
static bool readConversationLines(const uint8_t *conversation, uint8_t **lines[2]) {
	uint8_t *vtable = NULL;
	return memory_readPointer(conversation, 0, &vtable) &&
				 vtable == game_getAddress(RvaConversationVtable) &&
				 memory_read(conversation + ConversationLines, lines, 2 * sizeof *lines) &&
				 lines[1] >= lines[0];
}

static ConversationLine readLine(uint8_t *line) {
	ConversationLine l = {.line = line};
	(void)memory_read(line + LineSpeaker, &l.speaker, sizeof l.speaker);
	(void)memory_read(line + LineId, &l.id, sizeof l.id);
	return l;
}

// The conversation's last line, or one with a NULL line.
static ConversationLine readLastLine(const uint8_t *conversation) {
	uint8_t **lines[2] = {NULL, NULL};
	uint8_t *line = NULL;
	if (readConversationLines(conversation, lines) && lines[1] > lines[0] &&
			memory_readPointer(lines[1] - 1, 0, &line)) {
		return readLine(line);
	}
	return (ConversationLine){0};
}

// The player's first reply line after `before` (an accepted talk adds a closing line after the
// reply), if it is there yet.
static bool hasReply(void *context) {
	ReplySearch *search = context;
	uint8_t **lines[2] = {NULL, NULL};
	if (!readConversationLines(search->conversation, lines)) {
		return false;
	}
	bool after = search->before == NULL;
	for (uint8_t **l = lines[0]; l < lines[1]; ++l) {
		uint8_t *pointer = NULL;
		if (!memory_readPointer(l, 0, &pointer)) {
			return false;
		}
		const ConversationLine line = readLine(pointer);
		if (!after) {
			after = pointer == search->before;
		} else if (line.speaker == search->player) {
			search->heard = true;
			search->talker->line = line.id;
			if (trainingTalk_classifyReply(line.id, &search->talker->reply)) {
				return true;
			}
		}
	}
	return false;
}

// Waits for the player's reply after `before` (the last line when the manager spoke).
static TalkOutcome awaitReply(const uint8_t *conversation, Talker *talker, const uint8_t *before) {
	ReplySearch search = {
		.conversation = conversation,
		.before = before,
		.talker = talker,
		.player = getPersonReference(talker->person),
	};
	const double started = poll_getMilliseconds();
	const bool replied = poll_waitUntil(hasReply, &search, TalkReplyTimeoutMs, TalkReplyPollMs);
	talker->replyWaitMs += poll_getMilliseconds() - started;
	if (replied) {
		return TalkOutcomeReplied;
	}
	log_message(
		"talks: no known reply from %s: conversation %p, last player line %u",
		talker->name,
		(const void *)conversation,
		search.heard ? talker->line : 0
	);
	return search.heard ? TalkOutcomeUnknownReply : TalkOutcomeNoReply;
}

// Whether the player has said any line after `before`.
static bool hasSpoken(void *context) {
	ReplySearch *search = context;
	return hasReply(search) || search->heard;
}

// Says the closing line after accepted criticism and waits for the player's goodbye.
static void
closeCriticism(const TalkPlanning *planning, const Talker *talker, const uint8_t *conversation) {
	Talker listener = *talker; // keeps the goodbye out of the talker's reply
	ReplySearch search = {
		.conversation = conversation,
		.before = readLastLine(conversation).line,
		.talker = &listener,
		.player = getPersonReference(talker->person),
	};
	if (!sendLine(planning, talker, criticismClosers[planning->kind]) ||
			!poll_waitUntil(hasSpoken, &search, TalkReplyTimeoutMs, TalkReplyPollMs)) {
		log_message("talks: %s did not answer the closing line", talker->name);
		return;
	}
	log_message("talks: %s answered the closing line with %u", talker->name, listener.line);
}

// "cehp" as the quick chat sends it when it opens on a topic: the player, the manager, no objects,
// the topic, flag 1, 0 (captured from the game for praise); then "idat", in the same freeze.
static bool startConversation(const TalkPlanning *planning, const Talker *talker) {
	static const uint8_t noObjects[] = {0xFF, 0xFF};
	static const uint8_t flags[] = {1, 0, 0};
	const int16_t topic = topicIds[planning->kind][talker->plan.topic];
	TalkPayload p = {0};
	appendPayload(&p, noObjects, sizeof noObjects);
	appendPayload(&p, &topic, sizeof topic);
	appendPayload(&p, flags, sizeof flags);
	const TalkPayload opening = buildParticipants(planning, talker);
	TalkPostBatch batch = {
		.posts =
			{
				{.fourcc = FourccStart, .people = {talker->person, planning->managerPerson}, .payload = &p},
				{.fourcc = FourccOpen, .payload = &opening},
			},
		.count = 2,
	};
	return sendBatch(&batch);
}

// Starts the chat, greets, says the opener, closes accepted criticism and ends the chat.
static TalkOutcome holdTalk(const TalkPlanning *planning, Talker *talker) {
	const TalkPlan *plan = &talker->plan;
	if (!startConversation(planning, talker)) {
		return TalkOutcomeFailed;
	}
	const uint8_t *conversation = awaitConversation(planning, talker);
	if (!conversation) {
		return TalkOutcomeNoConversation;
	}
	if (plan->gesture != TalkNoGesture) {
		TalkPayload greeting = buildParticipants(planning, talker);
		appendPayload(&greeting, &talkGestureIds[plan->topic][plan->gesture], 1);
		if (!sendMessage(FourccGesture, &greeting)) {
			return TalkOutcomeFailed;
		}
	}
	const int32_t opener = openers[planning->kind][plan->topic];
	const uint8_t *before = readLastLine(conversation).line;
	if (!sendLine(planning, talker, opener)) {
		return TalkOutcomeFailed;
	}
	const TalkOutcome outcome = awaitReply(conversation, talker, before);
	const bool accepted = outcome == TalkOutcomeReplied &&
												(talker->reply == TalkPositive || talker->reply == TalkQuestioned);
	if (accepted && talker->reply == TalkPositive && plan->topic == TalkCriticise) {
		closeCriticism(planning, talker, conversation);
	}
	const TalkPayload closing = buildParticipants(planning, talker);
	TalkPayload ending = buildParticipants(planning, talker);
	const int16_t topic = topicIds[planning->kind][plan->topic];
	appendPayload(&ending, &topic, sizeof topic);
	// "crcs" (after an accepted talk only), then "econ", in one freeze.
	TalkPostBatch batch = {.posts = {{.fourcc = FourccEnd, .payload = &ending}}, .count = 1};
	if (accepted) {
		batch.posts[1] = batch.posts[0];
		batch.posts[0] = (TalkPost){.fourcc = FourccClose, .payload = &closing};
		batch.count = 2;
	}
	if (!sendBatch(&batch)) {
		return TalkOutcomeFailed;
	}
	return outcome;
}

// A new, zeroed talker at the end of the list, or NULL if memory runs out.
static Talker *addTalker(TalkPlanning *planning, size_t *capacity) {
	if (planning->count == *capacity) {
		const size_t grown = *capacity ? *capacity * 2 : 64;
		Talker *talkers = realloc(planning->talkers, grown * sizeof *talkers);
		if (!talkers) {
			return NULL;
		}
		planning->talkers = talkers;
		*capacity = grown;
	}
	Talker *talker = &planning->talkers[planning->count++];
	*talker = (Talker){0};
	return talker;
}

// The club's players, in the order of the people list.
static bool collectPlayers(const uint8_t *club, TalkPlanning *planning) {
	PeopleIndex people;
	if (!database_loadPeople(&people)) {
		return false;
	}
	bool ok = true;
	size_t capacity = 0;
	for (size_t i = 0; ok && i < people.count; ++i) {
		uint8_t *person = people.people[i].address;
		uint8_t *player =
			database_findPersonClub(person) == club ? database_findPlayerRecord(person) : NULL;
		if (!player) {
			continue;
		}
		Talker *talker = addTalker(planning, &capacity);
		ok = talker != NULL;
		if (ok) {
			talker->player = player;
			talker->person = person;
			if (!database_getPersonName(person, talker->name, sizeof talker->name)) {
				(void)snprintf(talker->name, sizeof talker->name, "(UID %u)", people.people[i].uniqueId);
			}
		}
	}
	database_freePeople(&people);
	return ok;
}

static int compareTalkers(const void *a, const void *b) {
	const Talker *x = a;
	const Talker *y = b;
	return strcmp(x->name, y->name);
}

static bool appendLine(ByteBuffer *out, const char *format, ...)
	__attribute__((format(printf, 2, 3)));

static bool appendLine(ByteBuffer *out, const char *format, ...) {
	char line[TalkLineLength];
	va_list args;
	va_start(args, format);
	const int length = vsnprintf(line, sizeof line, format, args);
	va_end(args);
	return length > 0 && (size_t)length < sizeof line && buffer_append(out, line, (size_t)length);
}

// What happened when the talk was held.
static void describeOutcome(const Talker *t, char *out, const size_t size) {
	switch (t->outcome) {
		case TalkOutcomeNone: out[0] = 0; break;
		case TalkOutcomeReplied:
			(void)snprintf(out, size, "%s (line %u)", replyNames[t->reply], t->line);
			break;
		case TalkOutcomeUnknownReply:
			(void)snprintf(out, size, "unknown reply (line %u)", t->line);
			break;
		case TalkOutcomeNoConversation: (void)snprintf(out, size, "the chat did not start"); break;
		case TalkOutcomeNoReply: (void)snprintf(out, size, "no reply (last line %u)", t->line); break;
		case TalkOutcomeFailed: (void)snprintf(out, size, "failed to send"); break;
	}
}

static bool appendTalker(ByteBuffer *out, const Talker *t, const TalkKind kind) {
	if (!t->read) {
		return appendLine(out, "%-30s cannot read the player's inputs\n", t->name);
	}
	const TalkPlan *plan = &t->plan;
	const bool *unavailable = kind == TalkKindForm ? t->form.unavailable : t->inputs.unavailable;
	const double rating = (double)(kind == TalkKindForm ? t->form.form : t->inputs.rating);
	if (!plan->talk) {
		const bool offered = !unavailable[TalkPraise] || !unavailable[TalkCriticise];
		return appendLine(
			out,
			"%-30s %6.2f  %-9s %s\n",
			t->name,
			rating,
			"none",
			offered ? "" : "(the game offers no such talk now)"
		);
	}
	char held[64];
	char scores[16];
	describeOutcome(t, held, sizeof held);
	(void)snprintf(scores, sizeof scores, "%d/%d", plan->result.accept, plan->result.resist);
	return appendLine(
		out,
		"%-30s %6.2f  %-9s %-15s %-10s %-13s %s\n",
		t->name,
		rating,
		plan->topic == TalkPraise ? "praise" : "criticise",
		talkGestureNames[plan->topic][plan->gesture],
		replyNames[plan->result.reply],
		scores,
		held
	);
}

static bool formatTable(const TalkPlanning *planning, ByteBuffer *out) {
	bool ok = appendLine(
		out,
		"%-30s %6s  %-9s %-15s %-10s %-13s %s\n",
		"Player",
		"Rating",
		"Talk",
		"Gesture",
		"Reply",
		"Accept/resist",
		"Held"
	);
	for (size_t i = 0; ok && i < planning->count; ++i) {
		ok = appendTalker(out, &planning->talkers[i], planning->kind);
	}
	return ok &&
				 appendLine(out, "\n* accepts but questions it: morale and relationship don't change.\n");
}

static void logFormInputs(const Talker *t) {
	const FormTalkInputs *in = &t->form;
	log_message(
		"form_talks: %s: form %.2f scores %d/%d %d/%d A0 %d R0 %d Prof %d Contr %d morale %d of %d "
		"recent %d/%d",
		t->name,
		(double)in->form,
		in->accept[TalkPraise],
		in->resist[TalkPraise],
		in->accept[TalkCriticise],
		in->resist[TalkCriticise],
		in->baseAccept,
		in->baseResist,
		in->professionalism,
		in->controversy,
		in->morale,
		in->moraleCeiling,
		in->recent[TalkPraise],
		in->recent[TalkCriticise]
	);
}

static void logInputs(const Talker *t) {
	const TalkInputs *in = &t->inputs;
	log_message(
		"training_talks: %s: A0 %d R0 %d f %.4f (%d) Prof %d Amb %d Loy %d Temp %d Contr %d "
		"recent %d/%d tone %d/%d/%d %d/%d/%d",
		t->name,
		in->baseAccept,
		in->baseResist,
		(double)in->rating,
		in->trainingRating,
		in->professionalism,
		in->ambition,
		in->loyalty,
		in->temperament,
		in->controversy,
		in->recent[TalkPraise],
		in->recent[TalkCriticise],
		in->tone[TalkPraise][1],
		in->tone[TalkPraise][2],
		in->tone[TalkPraise][3],
		in->tone[TalkCriticise][1],
		in->tone[TalkCriticise][2],
		in->tone[TalkCriticise][3]
	);
}

// Holds the planned talks in table order; counts the planned talks and those that got a reply.
static void holdAll(TalkPlanning *planning, size_t *planned, size_t *replied) {
	for (size_t i = 0; i < planning->count; ++i) {
		Talker *t = &planning->talkers[i];
		if (!t->read || !t->plan.talk) {
			continue;
		}
		++*planned;
		const double started = poll_getMilliseconds();
		t->outcome = holdTalk(planning, t);
		*replied += t->outcome == TalkOutcomeReplied;
		log_message(
			"%s: %s: outcome %d, line %u; %.0f ms (conversation %.0f, replies %.0f)",
			jobNames[planning->kind],
			t->name,
			(int)t->outcome,
			t->line,
			poll_getMilliseconds() - started,
			t->conversationWaitMs,
			t->replyWaitMs
		);
		if (t->outcome >= TalkOutcomeNoConversation) {
			break; // the game isn't answering: don't open 70 more chats that hang the same way
		}
	}
}

// Plans, holds and reports the talks of a club with `planning->count` players.
static void runTalks(const Job *job, TalkPlanning *planning) {
	const FreezeResult frozen = freeze_run(planAll, planning);
	if (frozen == FreezeNotPaused) {
		job_writeResult("error: cannot pause the game's threads; is the game idle? See the log");
		return;
	}
	if (frozen == FreezeTimedOut) {
		job_writeResult("error: the planning outlasted the watchdog; restart FM24. See the log");
		return;
	}
	qsort(planning->talkers, planning->count, sizeof *planning->talkers, compareTalkers);
	for (size_t i = 0; i < planning->count; ++i) {
		(planning->kind == TalkKindForm ? logFormInputs : logInputs)(&planning->talkers[i]);
	}
	initSender();
	size_t planned = 0;
	size_t replied = 0;
	// Windows rounds sleeps up to its timer's period, 15.6 ms by default: too coarse for the polls
	// and for freeze_run's 1 ms retries.
	const bool fineTimer = timeBeginPeriod(TalkTimerResolutionMs) == TIMERR_NOERROR;
	const double started = poll_getMilliseconds();
	holdAll(planning, &planned, &replied);
	log_message(
		"%s: held %zu talks in %.0f ms",
		jobNames[planning->kind],
		planned,
		poll_getMilliseconds() - started
	);
	if (fineTimer) {
		timeEndPeriod(TalkTimerResolutionMs);
	}
	ByteBuffer text = {0};
	if (!formatTable(planning, &text)) {
		job_writeResult("error: out of memory writing the table");
	} else if (!files_write(job->output, text.data, text.length)) {
		job_writeResult("error: cannot write the table");
	} else {
		job_writeResult(
			"ok: %zu players, %zu talks planned, %zu replied", planning->count, planned, replied
		);
	}
	buffer_free(&text);
}

static void holdTalks(const Job *job, const TalkKind kind) {
	uint8_t *managerTeam = NULL;
	uint8_t *club = NULL;
	TalkPlanning planning = {
		.kind = kind,
		.manager = database_findHumanManager(&managerTeam),
		.managerPerson = database_findHumanPerson(),
	};
	if (!planning.manager || !planning.managerPerson ||
			!memory_readPointer(managerTeam, TeamClub, &club) ||
			!memory_readPointer(game_getAddress(RvaTrainingManager), 0, &planning.trainingManager)) {
		job_writeResult("error: cannot read the club or the manager; is a save loaded?");
		return;
	}
	if (!collectPlayers(club, &planning)) {
		job_writeResult("error: out of memory listing the club's players");
	} else if (planning.count == 0) {
		job_writeResult("error: the club has no players");
	} else {
		runTalks(job, &planning);
	}
	free(planning.talkers);
}

void job_holdTrainingTalks(const Job *job) {
	holdTalks(job, TalkKindTraining);
}

void job_holdFormTalks(const Job *job) {
	holdTalks(job, TalkKindForm);
}
