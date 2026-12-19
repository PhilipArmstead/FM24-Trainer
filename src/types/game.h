// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

// The signatures of the game functions the DLL calls (see enums/game.h for their RVAs).
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>


typedef void (*VoidFn)(void);

// The first bytes of a game function, checked before anything calls it.
typedef struct Signature {
	const char *name;
	const char *bytes;
	size_t length;
	uint32_t rva;
	bool thunk; // rva is a `jmp rel32` thunk; bytes are the prologue of its target
} Signature;

// Training talks (RvaTalk*).
typedef int (*TalkBaseFn)(uint8_t *player, uint8_t *manager, char one);
typedef float (*TrainingRatingFloatFn)(
	uint8_t *trainingManager,
	uint8_t *player,
	int64_t zero1,
	int *null,
	int64_t zero2,
	int64_t zero3
);
typedef int16_t (*TalkTopicCountFn)(
	uint8_t *manager,
	uint8_t *player,
	int16_t topic,
	unsigned days,
	int16_t zero
);
typedef int8_t (*TalkGestureToneFn)(
	uint8_t *player,
	unsigned gesture,
	uint8_t *manager,
	unsigned zero
);
typedef bool (*TalkOfferedFn)(
	void *interactionManager,
	uint32_t topic,
	uint8_t *managerPerson,
	uint8_t *playerPerson,
	void *zero1,
	void *zero2,
	void *zero3,
	int16_t zero4,
	char zero5
);
typedef char (*PersonalityGetterFn)(uint8_t *person);

// Quick chat messages (RvaMessage*) and conversations (RvaConversationFind).
typedef void *(*MessageCreateFn)(uint8_t *message, uint32_t fourcc, void *sender, int service);
typedef void (*MessageFn)(uint8_t *message);
typedef void (*MessageWriteFn)(void *stream, const void *bytes, int64_t size);
typedef uint8_t *(*ConversationFindFn)(
	uint8_t *interaction,
	int kind,
	uint32_t uniqueId,
	int slot,
	int minusOne,
	char zero
);
typedef uint8_t *(*InteractionFn)(uint8_t *person);

// Youth intake (RvaYouth*, RvaArchetypeChoose).
typedef char (*YouthGenerateFn)(
	void *manager,
	uint8_t *player,
	uint8_t *youthTemplate,
	void *record,
	char flag
);
typedef uint64_t (*YouthPreviewFn)(void *manager, uint8_t *club, uint8_t *preview);
typedef void (*PersonalityDriftFn)(uint8_t *person);
typedef uint64_t (*ArchetypeChooseFn)(
	void *manager,
	uint64_t category,
	void *player,
	float *multipliers,
	bool *matched,
	uint64_t *roleMask
);
typedef char (*PersonAgeFn)(uint8_t *person, const int32_t *date);

// Training schedules (RvaScheduleWeek*, RvaTeamUsesSecondSeason).
typedef void (*ScheduleWeekSendFn)(uint8_t *week, void *sender, uint32_t date, uint8_t **team);
typedef uint8_t *(*ScheduleWeekInitFn)(uint8_t *week);
typedef bool (*TeamUsesSecondSeasonFn)(uint8_t *team);
typedef bool (*PersonWriteFn)(uint8_t *person, uint8_t *output, void *zero);

// Matches (RvaMatch*, RvaDataBufferCtor).
typedef char (*MatchSerializeFn)(uint8_t *match, uint8_t *stream, int64_t zero);
typedef void (*DataBufferCtorFn)(uint8_t *buffer);
typedef uint8_t *(*MatchCreateFn)(void);
typedef char (*MatchDeserializeFn)(uint8_t *match, uint8_t *stream, int64_t zero);
typedef void (*MatchPrepareFn)(uint8_t *match, int64_t zero);
typedef int (*MatchRunFn)(uint8_t *match, int mode, int untilTick);
typedef void (*MatchDeleteFn)(uint8_t *match, int free); // vtable slot 0
typedef void (*MatchCopyFn)(uint8_t *copy, const uint8_t *match);
typedef uint8_t *(*GameNewFn)(size_t bytes);
typedef uint8_t *(*ShoutCreateFn)(uint8_t *change);
typedef uint8_t *(*PoolAllocateFn)(uint8_t *pool, size_t bytes);
typedef void (*PoolFreeFn)(uint8_t *pool, uint8_t *block, size_t bytes);
typedef void (*QueueChangesFn)(uint8_t *match, uint8_t **changes, int32_t tick, int8_t side);
