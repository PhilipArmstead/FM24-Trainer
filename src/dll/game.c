// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "dll/game.h"

#include "defines/game.h"
#include "dll/log.h"

#include <string.h>
#include <windows.h>


// The first bytes of every function the DLL calls, read from the Steam build. A mismatch means a
// different game build, or a software breakpoint (0xCC) planted by a debugger.
static const Signature signatures[] = {
	SIGNATURE(RvaTlsOnDemandInit, "tls_on_demand_init", "\x45\x33\xC0\x33\xC9\x41\x8D\x50\x02"),
	SIGNATURE_THUNK(RvaTalkBaseAccept, "talk_base_accept", "\x41\x56\x56\x57\x55\x53\x48\x83\xEC"),
	SIGNATURE_THUNK(RvaTalkBaseResist, "talk_base_resist", "\x41\x57\x41\x56\x56\x57\x55\x53\x48"),
	SIGNATURE(
		RvaTrainingRatingFloat,
		"training_rating_float",
		"\x41\x57\x41\x56\x41\x55\x41\x54\x56"
	),
	SIGNATURE(RvaTalkTopicCount, "talk_topic_count", "\x55\x41\x57\x41\x56\x41\x55\x41\x54"),
	SIGNATURE(RvaTalkGestureTone, "talk_gesture_tone", "\x56\x57\x55\x53\x48\x83\xEC\x38\x31"),
	SIGNATURE(RvaTalkOffered, "talk_offered", "\x55\x41\x57\x41\x56\x41\x55\x41\x54"),
	SIGNATURE(
		RvaFormTalkScores,
		"form_talk_scores",
		"\x41\x57\x41\x56\x41\x55\x41\x54\x56\x57\x55\x53\x48\x83\xEC\x78"
	),
	SIGNATURE(
		RvaMoraleClamp,
		"morale_clamp",
		"\x41\x57\x41\x56\x41\x55\x41\x54\x56\x57\x55\x53\x48\x83\xEC\x38"
	),
	SIGNATURE(RvaMessageCreate, "message_create", "\x56\x57\x55\x53\x48\x83\xEC\x48\x44"),
	SIGNATURE_THUNK(RvaMessagePost, "message_post", "\x56\x48\x83\xEC\x30\x48\x89\xCE\x48"),
	SIGNATURE(RvaMessageDestroy, "message_destroy", "\x56\x48\x83\xEC\x20\x48\x89\xCE\x48"),
	SIGNATURE_THUNK(RvaConversationFind, "conversation_find", "\x41\x57\x41\x56\x41\x54\x56\x57\x55"),
	SIGNATURE(RvaPersonWrite, "person_write", "\x56\x57\x53\x48\x81\xEC\x80\x00\x00"),
	SIGNATURE(RvaYouthGenerate, "youth_generate", "\x41\x57\x41\x56\x41\x55\x41\x54\x56"),
	SIGNATURE(RvaYouthPreview, "youth_preview", "\x55\x41\x57\x41\x56\x41\x55\x41\x54"),
	SIGNATURE(
		RvaYouthPersonalityDrift,
		"youth_personality_drift",
		"\x41\x57\x41\x56\x41\x55\x41\x54\x56"
	),
	SIGNATURE(RvaArchetypeChoose, "archetype_choose", "\x56\x57\x55\x53\x48\x83\xEC\x48\x0F"),
	SIGNATURE(RvaScheduleWeekSend, "schedule_week_send", "\x41\x56\x56\x57\x53\x48\x81\xEC\xC8"),
	SIGNATURE(RvaScheduleWeekInit, "schedule_week_init", "\x48\x89\xC8\x48\xB9\xFF\xFF\xFF\xFF"),
	SIGNATURE(
		RvaTeamUsesSecondSeason,
		"team_uses_second_season",
		"\x56\x57\x53\x48\x83\xEC\x20\x48\x89"
	),
	SIGNATURE(RvaMatchSerialize, "match_serialize", "\x41\x56\x56\x57\x55\x53\x48\x83\xEC"),
	SIGNATURE(RvaDataBufferCtor, "data_buffer_ctor", "\x55\x56\x57\x53\x48\x83\xEC\x38\x48"),
	SIGNATURE(RvaMatchCreate, "match_create", "\x48\x83\xEC\x28\x48\x8B\x05\xC5\x8C"),
	SIGNATURE(RvaMatchDeserialize, "match_deserialize", "\x41\x56\x56\x57\x53\x48\x83\xEC\x38"),
	SIGNATURE_THUNK(RvaMatchPrepare, "match_prepare", "\x56\x57\x48\x83\xEC\x28\x48\x89\xCE"),
	SIGNATURE(RvaMatchRun, "match_run", "\x41\x57\x41\x56\x41\x55\x41\x54\x56"),
	SIGNATURE(RvaMatchCopy, "match_copy", "\x41\x57\x41\x56\x41\x55\x41\x54\x56\x57\x55\x53"),
	SIGNATURE(RvaGameNew, "game_new", "\x40\x53\x48\x83\xEC\x20\x48\x8B\xD9"),
	SIGNATURE(RvaShoutCreate, "shout_create", "\x56\x48\x83\xEC\x20\x48\x89\xCE\xC7"),
	SIGNATURE(RvaPoolAllocate, "pool_allocate", "\x41\x56\x56\x57\x53\x48\x83\xEC\x28"),
	SIGNATURE(RvaPoolFree, "pool_free", "\x56\x48\x83\xEC\x20\x48\x85\xD2\x0F"),
	SIGNATURE(
		RvaQueueChanges,
		"queue_changes",
		"\x41\x57\x41\x56\x41\x55\x41\x54\x56\x57\x55\x53\x48\x83\xEC\x48"
	),
	SIGNATURE(
		RvaTeamContext,
		"team_context",
		"\x41\x57\x41\x56\x41\x55\x41\x54\x56\x57\x55\x53\x48\x83\xEC\x48"
	),
	SIGNATURE(
		RvaTeamStanding,
		"team_standing",
		"\x41\x57\x41\x56\x41\x55\x41\x54\x56\x57\x55\x53\x48\x83\xEC\x28"
	),
	SIGNATURE(
		RvaPlayerContext,
		"player_context",
		"\x41\x57\x41\x56\x41\x54\x56\x57\x53\x48\x83\xEC\x38"
	),
	SIGNATURE_THUNK(RvaMinutesPlayed, "minutes_played", "\x4C\x8B\x89\xE0\x16\x00\x00\x4D\x85"),
	SIGNATURE(
		RvaTeamTalkOffered,
		"team_talk_offered",
		"\x41\x57\x41\x56\x56\x57\x55\x53\x4C\x8B\x0A"
	),
	SIGNATURE(RvaTeamTalkStatements, "team_talk_statements", "\x55\x41\x57\x41\x56\x41\x55\x41\x54"),
	SIGNATURE(
		RvaTeamTalkCodeGestures,
		"team_talk_code_gestures",
		"\x48\x89\xC8\xC7\x01\x01\x00\x00\x00"
	),
	SIGNATURE(
		RvaTeamTalkStatementGestures,
		"team_talk_statement_gestures",
		"\x56\x48\x83\xEC\x20\x48\x89\xCE\xC7"
	),
	SIGNATURE(RvaTeamTalkText, "team_talk_text", "\x55\x41\x57\x41\x56\x41\x55\x41\x54"),
	SIGNATURE(RvaReferee, "referee", "\x56\x48\x83\xEC\x20\x48\x89\xCE\x48"),
	SIGNATURE(RvaStringRelease, "string_release", "\x48\x8B\x09\x48\x85\xC9\x74\x0F\xF0"),
	SIGNATURE(RvaTeamTalkCreate, "team_talk_create", "\x56\x48\x83\xEC\x40\x48\x89\xCE\xC7"),
	SIGNATURE(
		RvaTeamTalkEntryCreate,
		"team_talk_entry_create",
		"\x56\x48\x83\xEC\x40\x8B\x05\xF5\x14"
	),
	SIGNATURE(
		RvaTeamTalkEntryAppend,
		"team_talk_entry_append",
		"\x41\x57\x41\x56\x41\x55\x41\x54\x56"
	),
	SIGNATURE(
		RvaJobDecide,
		"job_decide",
		"\x41\x57\x41\x56\x41\x55\x41\x54\x56\x57\x55\x53\x48\x81\xEC\x18"
	),
	SIGNATURE(
		RvaCanApply,
		"can_apply",
		"\x41\x57\x41\x56\x41\x54\x56\x57\x53\x48\x83\xEC\x48\x31\xFF\x48"
	),
	SIGNATURE(
		RvaClubJobScore,
		"club_job_score",
		"\x41\x57\x41\x56\x41\x55\x41\x54\x56\x57\x55\x53\x48\x81\xEC\x38"
	),
	SIGNATURE(
		RvaClubMinimumScore,
		"club_minimum_score",
		"\x41\x57\x41\x56\x56\x57\x55\x53\x48\x83\xEC\x28\x4C\x89\xC6\x41"
	),
	SIGNATURE(
		RvaClubWageLimit,
		"club_wage_limit",
		"\x41\x57\x41\x56\x41\x54\x56\x57\x55\x53\x48\x83\xEC\x20\x4D\x89"
	),
	SIGNATURE(
		RvaContractWage,
		"contract_wage",
		"\x41\x57\x41\x56\x41\x55\x41\x54\x56\x57\x55\x53\x48\x81\xEC\xE8"
	),
	SIGNATURE(
		RvaNationalScore,
		"national_score",
		"\x41\x57\x41\x56\x41\x55\x41\x54\x56\x57\x55\x53\x48\x81\xEC\x88"
	),
	SIGNATURE(
		RvaNationalBestCandidate,
		"national_best_candidate",
		"\x41\x57\x41\x56\x41\x55\x41\x54\x56\x57\x55\x53\x48\x81\xEC\xC8"
	),
	SIGNATURE(
		RvaTeamTakesHumans,
		"team_takes_humans",
		"\x41\x57\x41\x56\x56\x57\x55\x53\x48\x83\xEC\x28\x48\x85\xC9\x0F"
	),
	SIGNATURE_THUNK(
		RvaNationTakesHumans,
		"nation_takes_humans",
		"\x56\x57\x48\x83\xEC\x28\x48\x89\xCE\x48\x8B\x41\x30"
	),
	SIGNATURE(
		RvaNationalBlocked,
		"national_blocked",
		"\x41\x57\x41\x56\x41\x55\x41\x54\x56\x57\x55\x53\x48\x83\xEC\x38"
	),
	SIGNATURE_THUNK(
		RvaContractCtor,
		"contract_ctor",
		"\x55\x56\x48\x83\xEC\x28\x48\x8D\x6C\x24\x20\x48\xC7\x45\x00\xFE"
	),
	SIGNATURE(
		RvaContractDtor,
		"contract_dtor",
		"\x41\x56\x56\x57\x53\x48\x83\xEC\x28\x48\x89\xCE\x48\x8B\x59\x78"
	),
	SIGNATURE(
		RvaOfferFill,
		"offer_fill",
		"\x41\x57\x41\x56\x41\x55\x41\x54\x56\x57\x55\x53\x48\x83\xEC\x78"
	),
	SIGNATURE(
		RvaDemandBuild,
		"demand_build",
		"\x55\x41\x57\x41\x56\x41\x55\x41\x54\x56\x57\x53\x48\x81\xEC\x78"
	),
	SIGNATURE(
		RvaOfferScore,
		"offer_score",
		"\x55\x41\x57\x41\x56\x41\x55\x41\x54\x56\x57\x53\x48\x81\xEC\x08"
	),
	SIGNATURE(
		RvaClauseAdd,
		"clause_add",
		"\x41\x57\x41\x56\x41\x55\x41\x54\x56\x57\x55\x53\x48\x83\xEC\x28"
	),
	SIGNATURE(
		RvaClauseAllowed,
		"clause_allowed",
		"\x41\x56\x56\x57\x55\x53\x48\x83\xEC\x70\x89\xD3\x48\x89\xCE\x4C"
	),
	SIGNATURE(
		RvaContractSeasonDate,
		"contract_season_date",
		"\x41\x57\x41\x56\x56\x57\x53\x48\x83\xEC\x40\x48\x89\xD6\x48\x8B"
	),
	SIGNATURE(
		RvaPaddingCut,
		"padding_cut",
		"\x48\x83\x39\x00\x74\x2D\x0F\xB6\x91\x80\x00\x00\x00\x44\x8B\x51"
	),
	SIGNATURE(
		RvaRoundsLeft,
		"rounds_left",
		"\x48\x83\x39\x00\x74\x2D\x0F\xB6\x91\x80\x00\x00\x00\x44\x8B\x51"
	),
	SIGNATURE(
		RvaClauseLock,
		"clause_lock",
		"\xFE\xC1\x80\xF9\x40\x77\x10\x48\x0F\xBE\xC1\x48\x8D\x0D"
	),
};

static uint8_t *base;

static bool checkTimestamp(void);
static bool checkSignatures(void);

bool game_init(void) {
	base = (uint8_t *)GetModuleHandleW(L"fm.exe");
	if (!base) {
		log_message("not loaded into fm.exe");
		return false;
	}
	log_message("loaded into fm.exe at %p", (void *)base);
	return checkTimestamp() && checkSignatures();
}

uint32_t game_getTimestamp(void) {
	const IMAGE_DOS_HEADER *dos = (const IMAGE_DOS_HEADER *)base;
	const IMAGE_NT_HEADERS64 *nt = (const IMAGE_NT_HEADERS64 *)(base + dos->e_lfanew);
	return nt->FileHeader.TimeDateStamp;
}

void *game_getAddress(const uint32_t rva) {
	return base + rva;
}

VoidFn game_getFunctionAt(const void *address) {
	// ISO C has no object-to-function pointer conversion; copying the representation is the
	// portable way to do what every Windows compiler supports.
	VoidFn function = NULL;
	memcpy(&function, &address, sizeof function);
	return function;
}

VoidFn game_getFunction(const uint32_t rva) {
	return game_getFunctionAt(game_getAddress(rva));
}

uint32_t game_getRva(const void *address) {
	const uintptr_t value = (uintptr_t)address;
	const uintptr_t start = (uintptr_t)base;
	if (value <= start || value >= start + GameImageSpan) {
		return 0;
	}
	return (uint32_t)(value - start);
}

uint8_t *game_allocateNear(const size_t size) {
	const uintptr_t start = (uintptr_t)base;
	for (uintptr_t address = (start - GameAllocationStep) & ~(uintptr_t)(GameAllocationStep - 1);
		address > start - GameNearRange;
		address -= GameAllocationStep) {
		void *at = NULL;
		memcpy(&at, &address, sizeof at);
		uint8_t *memory = VirtualAlloc(at, size, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
		if (memory) {
			return memory;
		}
	}
	log_message("no free page within rel32 reach of fm.exe");
	return NULL;
}

void game_initThread(void) {
	uint8_t **slots = NULL;
	memcpy(&slots, (const uint8_t *)NtCurrentTeb() + TebTlsPointer, sizeof slots);
	const uint32_t index = *(const uint32_t *)game_getAddress(RvaTlsIndex);
	const uint8_t *tls = slots[index];
	if (tls[TlsInitFlag] == 0) {
		// What the game does on first use: run this thread's thread_local constructors.
		game_getFunction(RvaTlsOnDemandInit)();
	}
}

static bool checkTimestamp(void) {
	const uint32_t timestamp = game_getTimestamp();
	if (timestamp == GameTimestampSteam) {
		log_message("fm.exe build %u (Steam)", (unsigned)timestamp);
		return true;
	}
	if (timestamp == GameTimestampEpic) {
		log_message("fm.exe build %u (Epic Games)", (unsigned)timestamp);
		return true;
	}
	log_message(
		"refusing: fm.exe timestamp %u, expected %d (Steam) or %d (Epic Games)",
		(unsigned)timestamp,
		GameTimestampSteam,
		GameTimestampEpic
	);
	return false;
}

static bool checkSignatures(void) {
	for (size_t i = 0; i < sizeof signatures / sizeof signatures[0]; ++i) {
		const Signature *signature = &signatures[i];
		const uint8_t *code = game_getAddress(signature->rva);
		if (signature->thunk) {
			if (code[0] != JmpRel32) {
				log_message(
					"refusing: %s at fm.exe+0x%x is not a jmp thunk (software breakpoint?)",
					signature->name,
					signature->rva
				);
				return false;
			}
			int32_t displacement = 0;
			memcpy(&displacement, code + 1, sizeof displacement);
			code += JmpRel32Length + displacement;
		}
		if (memcmp(code, signature->bytes, signature->length) != 0) {
			log_message(
				"refusing: prologue of %s at fm.exe+0x%x does not match (software breakpoint?)",
				signature->name,
				game_getRva(code)
			);
			return false;
		}
	}
	return true;
}
