// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "dll/match.h"

#include "dll/game.h"
#include "dll/memory.h"
#include "enums/game.h"
#include "enums/match.h"

#include <string.h>
#include <windows.h>
#include <xmmintrin.h>


// The input stream, under `loadLock`: the game constructs it and owns its storage, so it is kept.
static uint8_t *inputBuffer;
static SRWLOCK loadLock = SRWLOCK_INIT;
static SRWLOCK copyLock = SRWLOCK_INIT;

static void setInput(uint8_t *buffer, uint8_t *bytes, size_t size);
static void readSide(const uint8_t *team, MatchSide *side);
static void readSideStats(const uint8_t *team, MatchSideStats *out);
static int countPlayers(const uint8_t *team);
static bool isNotable(unsigned type);

uint8_t *match_load(ByteBuffer *bytes) {
	AcquireSRWLockExclusive(&loadLock);
	if (!inputBuffer) {
		uint8_t *buffer = VirtualAlloc(NULL, DataBufferSize, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
		if (!buffer) {
			ReleaseSRWLockExclusive(&loadLock);
			return NULL;
		}
		((DataBufferCtorFn)game_getFunction(RvaDataBufferCtor))(buffer);
		inputBuffer = buffer;
	}
	setInput(inputBuffer, bytes->data, bytes->length);
	uint8_t *match = ((MatchCreateFn)game_getFunction(RvaMatchCreate))();
	const bool ok = match && ((MatchDeserializeFn)game_getFunction(RvaMatchDeserialize))(
														 match, inputBuffer + DataBufferInput, 0
													 );
	setInput(inputBuffer, NULL, 0); // never leave the game a pointer to our memory
	ReleaseSRWLockExclusive(&loadLock);
	if (!ok) {
		if (match) {
			match_delete(match);
		}
		return NULL;
	}
	const unsigned csr = _mm_getcsr();
	((MatchPrepareFn)game_getFunction(RvaMatchPrepare))(match, 0);
	_mm_setcsr(csr);
	return match;
}

void match_run(uint8_t *match, const int32_t untilTick) {
	const unsigned csr = _mm_getcsr();
	((MatchRunFn)game_getFunction(RvaMatchRun))(match, MatchRunToEnd, untilTick);
	_mm_setcsr(csr); // Run switches to round-to-nearest and flush-to-zero; restore ours
}

uint8_t *match_copy(const uint8_t *match) {
	AcquireSRWLockExclusive(&copyLock);
	uint8_t *copy = ((MatchCreateFn)game_getFunction(RvaMatchCreate))();
	if (copy) {
		((MatchCopyFn)game_getFunction(RvaMatchCopy))(copy, match);
	}
	ReleaseSRWLockExclusive(&copyLock);
	return copy;
}

void match_read(const uint8_t *match, MatchPrediction *out) {
	readSide(memory_getPointer(match, MatchTeamHome), &out->home);
	readSide(memory_getPointer(match, MatchTeamAway), &out->away);
	uint32_t flags = 0;
	memcpy(&flags, match + MatchFlags, sizeof flags);
	out->finished = (flags & MatchFinishedFlag) != 0;
}

void match_readDetails(const uint8_t *match, MatchDetails *out) {
	readSideStats(memory_getPointer(match, MatchTeamHome), &out->sides[0]);
	readSideStats(memory_getPointer(match, MatchTeamAway), &out->sides[1]);
	out->incidentCount = 0;
	const uint8_t *result = memory_getPointer(match, MatchResult);
	const uint8_t *start = memory_getPointer(result, ResultIncidents);
	const uint8_t *end = memory_getPointer(result, ResultIncidents + (ptrdiff_t)sizeof start);
	for (; start < end && out->incidentCount < MatchMaxIncidents; start += sizeof start) {
		const uint8_t *incident = memory_getPointer(start, 0);
		if (isNotable(incident[IncidentType]) && incident[IncidentSide] < 2 &&
				incident[IncidentPlayer] < MatchMaxPlayers) {
			out->incidents[out->incidentCount++] = (MatchIncident){
				.type = incident[IncidentType],
				.side = incident[IncidentSide],
				.player = incident[IncidentPlayer],
				.minute = incident[IncidentMinute],
				.added = incident[IncidentAdded],
			};
		}
	}
}

void match_readPlayerIds(const uint8_t *match, uint32_t ids[2][MatchMaxPlayers]) {
	memset(ids, 0, 2 * sizeof *ids);
	for (int side = 0; side < 2; ++side) {
		const uint8_t *team = memory_getPointer(match, MatchTeamHome + 8 * (ptrdiff_t)side);
		const int count = countPlayers(team);
		for (int i = 0; i < count; ++i) {
			const uint8_t *player = memory_getPointer(team, TeamPlayers + 8 * (ptrdiff_t)i);
			if (player && player[PlayerSquadIndex] < MatchMaxPlayers) {
				memcpy(&ids[side][player[PlayerSquadIndex]], player + PlayerUniqueId, sizeof **ids);
			}
		}
	}
}

// The scalar deleting destructor (vtable slot 0), as the game's session uses.
void match_delete(uint8_t *match) {
	MatchDeleteFn destroy = NULL;
	memcpy(&destroy, memory_getPointer(match, 0), sizeof destroy);
	AcquireSRWLockExclusive(&copyLock);
	destroy(match, 1);
	ReleaseSRWLockExclusive(&copyLock);
}

void match_addChange(uint8_t *match, uint8_t *change, const uint32_t tick) {
	uint8_t *slot[1] = {change};
	uint8_t *changes[3] = {(uint8_t *)slot, (uint8_t *)(slot + 1), (uint8_t *)(slot + 1)};
	((QueueChangesFn)game_getFunction(RvaQueueChanges))(match, changes, (int32_t)tick, -1);
	match_deleteChange(change); // the match keeps its own clone
}

// The change's deleting destructor, vtable slot 0.
void match_deleteChange(uint8_t *change) {
	MatchDeleteFn destroy = NULL;
	memcpy(&destroy, memory_getPointer(change, 0), sizeof destroy);
	destroy(change, 1);
}

bool match_hasChange(const uint8_t *match, const int side, const uint32_t tick) {
	const uint8_t *start = memory_getPointer(match, MatchChanges);
	const uint8_t *end = memory_getPointer(match, MatchChanges + (ptrdiff_t)sizeof start);
	for (; start < end; start += sizeof start) {
		const uint8_t *change = memory_getPointer(start, 0);
		int32_t at = MatchNoTick;
		if (change && change[ChangeSide] == side) {
			memcpy(&at, change + ChangeTick, sizeof at);
		}
		if (at >= (int32_t)tick) {
			return true;
		}
	}
	return false;
}

int match_findHumanSide(const uint8_t *match) {
	bool human[2] = {false, false};
	for (int side = 0; side < 2; ++side) {
		const uint8_t *team = memory_getPointer(match, MatchTeamHome + 8 * (ptrdiff_t)side);
		const uint8_t *manager = team ? memory_getPointer(team, TeamManager) : NULL;
		uint32_t flags = 0;
		if (manager) {
			memcpy(&flags, manager + ManagerFlags, sizeof flags);
		}
		human[side] = (flags & ManagerHumanInControl) != 0;
	}
	return human[0] == human[1] ? -1 : human[1];
}

uint32_t match_getClock(const uint8_t *match) {
	uint32_t clock = 0;
	memcpy(&clock, match + MatchClock, sizeof clock);
	return clock;
}

bool match_isFirstHalf(const uint8_t *match) {
	uint32_t flags = 0;
	memcpy(&flags, match + MatchFlags, sizeof flags);
	return (flags & MatchFirstHalfFlags) == MatchFirstHalfFlags;
}

// A tick at a time, as only the replay knows the stoppage time.
void match_runToHalfTime(uint8_t *match) {
	for (uint32_t tick = match_getClock(match); tick < ShoutMaxTick && match_isFirstHalf(match);) {
		match_run(match, (int32_t)++tick);
	}
}

// Points the buffer's input stream at `bytes` and clears its error.
static void setInput(uint8_t *buffer, uint8_t *bytes, const size_t size) {
	uint8_t *shared = memory_getPointer(buffer, DataBufferShared);
	uint8_t *end = bytes ? bytes + size : NULL;
	const uint32_t zero = 0;
	memcpy(shared + SharedBegin, &bytes, sizeof bytes);
	memcpy(shared + SharedEnd, &end, sizeof end);
	memcpy(shared + SharedCapacity, &end, sizeof end);
	memcpy(shared + SharedPosition, &zero, sizeof zero);
	memcpy(memory_getPointer(buffer, DataBufferInput) + StreamError, &zero, sizeof zero);
}

static void readSide(const uint8_t *team, MatchSide *side) {
	*side = (MatchSide){.goals = team[TeamGoals]};
	uint32_t flags = 0;
	memcpy(&flags, memory_getPointer(team, TeamManager) + ManagerFlags, sizeof flags);
	side->human = (flags & ManagerHumanInControl) != 0;
	const int count = countPlayers(team);
	for (int i = 0; i < count; ++i) {
		const uint8_t *player = memory_getPointer(team, TeamPlayers + 8 * (ptrdiff_t)i);
		const uint8_t *stats = player ? memory_getPointer(player, PlayerStats) : NULL;
		int32_t person = -1;
		if (stats) {
			memcpy(&person, stats + StatsPerson, sizeof person);
		}
		if (person == -1) {
			continue;
		}
		side->yellowCards += stats[StatsYellowCards];
		side->redCards += stats[StatsRedCards];
		side->injuredOff += stats[StatsInjuredOffMinute] != 0;
	}
}

static void readSideStats(const uint8_t *team, MatchSideStats *out) {
	*out = (MatchSideStats){0};
	const int count = countPlayers(team);
	for (int i = 0; i < count; ++i) {
		const uint8_t *player = memory_getPointer(team, TeamPlayers + 8 * (ptrdiff_t)i);
		const uint8_t *stats = player ? memory_getPointer(player, PlayerStats) : NULL;
		if (!stats) {
			continue;
		}
		float expectedGoals = 0;
		memcpy(&expectedGoals, stats + StatsExpectedGoals, sizeof expectedGoals);
		out->expectedGoals += expectedGoals;
		out->shots += stats[StatsShots];
		out->shotsOnTarget += stats[StatsShotsOnTarget];
		out->corners += stats[StatsCorners];
		out->fouls += stats[StatsFouls];
		out->passesAttempted += stats[StatsPassesAttempted];
		out->passesCompleted += stats[StatsPassesCompleted];
	}
}

static int countPlayers(const uint8_t *team) {
	const int count = team[TeamPlayerCount];
	if (count > INT8_MAX) {
		return 0; // the game reads the count as signed: a "negative" one means no players
	}
	return count < MatchMaxPlayers ? count : MatchMaxPlayers;
}

static bool isNotable(const unsigned type) {
	switch (type) {
		case IncidentGoal:
		case IncidentOwnGoal:
		case IncidentPenaltyGoal:
		case IncidentMissedPenalty:
		case IncidentRedCard:
		case IncidentInjury:
		case IncidentSecondYellow:
		case IncidentAssist:
		case IncidentWonAssist:
		case IncidentYellowCard: return true;
		default: return false;
	}
}
