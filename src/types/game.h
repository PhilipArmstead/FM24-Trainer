// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

// The signatures of the game functions the DLL calls (see enums/game.h for their RVAs).
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>


typedef void (*VoidFn)(void);

// What the talk panel picks its statements by.
typedef struct TeamTalkContext {
	uint64_t situation;     // RvaTeamContext's
	uint64_t teamSituation; // TeamSituation
	uint32_t standing;      // RvaTeamStanding's
	uint32_t zero1;
	uint64_t zero2[2];
	uint64_t teamFlags; // TeamFlags
} TeamTalkContext;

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
typedef bool (*FormTalkScoresFn)(
	uint8_t *player,
	int tone,
	int one,
	int32_t *accept,
	int32_t *resist,
	int line
);
typedef uint8_t (*MoraleClampFn)(uint8_t *player, char morale, char one);
typedef uint8_t *(*PlayerStatsFn)(uint8_t *source, uint8_t *player, char one);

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

// Team talks (RvaTeam*, RvaPlayerContext, RvaMinutesPlayed, RvaReferee, RvaStringRelease).
typedef uint64_t (*TeamContextFn)(const uint8_t *match, const uint8_t *team, int64_t zero);
typedef uint32_t (*TeamStandingFn)(const uint8_t *match, const uint8_t *team);
typedef uint64_t (*PlayerContextFn)(const uint8_t *match, const uint8_t *player);
typedef int (*MinutesPlayedFn)(const uint8_t *player);
typedef bool (*TeamTalkOfferedFn)(
	uint64_t code,
	const TeamTalkContext *context,
	const uint64_t *zeros
);
typedef int (*TeamTalkStatementsFn)(
	uint64_t code,
	const TeamTalkContext *context,
	int64_t one,
	int64_t kind,
	uint8_t **ids
);
typedef uint32_t *(*TeamTalkCodeGesturesFn)(uint32_t *barred, uint64_t code);
typedef uint32_t *(*TeamTalkStatementGesturesFn)(
	uint32_t *barred,
	uint32_t statement,
	const uint32_t *date
);
typedef void (*TeamTalkTextFn)(
	uint32_t statement,
	uint8_t **string,
	int64_t zero1,
	int64_t zero2,
	int64_t one,
	const uint8_t *team,
	const uint8_t *opponent,
	const uint8_t *person,
	const uint8_t *managerPerson,
	const uint8_t *referee,
	const uint8_t *history,
	const TeamTalkContext *context
);
typedef const uint8_t *(*RefereeFn)(const uint8_t *fixture);
typedef void (*StringReleaseFn)(uint8_t **string);
typedef uint8_t *(*TeamTalkCreateFn)(uint8_t *change);
typedef uint8_t *(*TeamTalkEntryCreateFn)(void);
typedef void (*TeamTalkEntryAppendFn)(uint8_t *talk, uint8_t *entry);

// Job applications (RvaJobDecide to RvaNationalBlocked).
typedef bool (*JobDecideFn)(
	uint8_t *managers,
	uint8_t *team,
	uint8_t *application,
	int scoreToBeat,
	int wageLimit,
	int *score
);
typedef bool (*CanApplyFn)(uint8_t *team, uint8_t *human);
typedef int (*ClubScoreFn)(uint8_t *human, uint8_t *team);
typedef int (*ClubJobFn)(uint8_t *club, uint64_t job, uint8_t *team);
typedef int (*ContractWageFn)(uint8_t *contract, uint64_t one, uint8_t *team);
typedef int (*NationalScoreFn)(
	uint8_t *scoring,
	uint8_t *manager,
	uint8_t *team,
	uint64_t job,
	int64_t strictness
);
typedef uint8_t *(*BestCandidateFn)(
	uint8_t *pools,
	uint8_t *team,
	uint64_t job,
	void *excluded,
	int64_t strictness
);
typedef bool (*TeamTakesHumansFn)(
	uint8_t *team,
	int64_t one1,
	int64_t one2,
	int64_t zero1,
	int64_t one3,
	int64_t zero2,
	int64_t zero3,
	int64_t zero4
);
typedef bool (*NationTakesHumansFn)(uint8_t *team);
typedef bool (*NationalBlockedFn)(
	uint8_t *blocks,
	uint8_t *federation,
	uint8_t *person,
	uint8_t *team
);
typedef uint8_t (*ObjectByteFn)(uint8_t *object); // a virtual getter

// Contract talks (RvaContractCtor to RvaClauseLock).
typedef void (*ContractFn)(uint8_t *contract);
typedef void (*OfferFillFn)(const uint8_t *state, uint8_t *contract, uint8_t *person);
typedef uint8_t (*DemandBuildFn)(
	uint8_t *contract,
	uint8_t *out,
	uint8_t *state,
	uint8_t *session,
	uint8_t *player,
	uint8_t *club
);
typedef int32_t (*OfferScoreFn)(
	uint8_t *demand,
	uint8_t *offer,
	void *flags,
	void *worst,
	void *reasons,
	char one,
	void *locks
);
typedef void *(*ClauseAddFn)(uint8_t *contract, uint8_t type, int32_t amount, int16_t number);
typedef bool (*ClauseAllowedFn)(
	uint8_t *contract,
	uint32_t type,
	const void *nullDate,
	const int32_t *seasonDate
);
typedef int32_t *(*SeasonDateFn)(uint8_t *contract, int32_t *date);
typedef void (*PaddingCutFn)(uint8_t *state);
typedef uint8_t (*RoundsLeftFn)(const uint8_t *state);
typedef uint64_t (*ClauseLockFn)(uint8_t type);
typedef uint8_t *(*PersonPlayerFn)(uint8_t *person);
