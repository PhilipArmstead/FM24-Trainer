// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "dll/match.h"

#include "dll/game.h"
#include "dll/log.h"
#include "enums/game.h"
#include "enums/match.h"

#include <string.h>
#include <windows.h>
#include <xmmintrin.h>


// The job thread's input stream: the game constructs it and owns its storage, so it is kept.
static uint8_t *inputBuffer;

static uint8_t *loadMatch(ByteBuffer *bytes);
static void setInput(uint8_t *buffer, uint8_t *bytes, size_t size);
static void deleteMatch(uint8_t *match);
static void readSide(const uint8_t *team, MatchSide *side);
static const uint8_t *readPointer(const uint8_t *base, ptrdiff_t offset);

bool match_playToEnd(ByteBuffer *bytes, MatchPrediction *out) {
	game_initThread();
	uint8_t *match = loadMatch(bytes);
	if (!match) {
		log_message("match: the record does not load");
		return false;
	}
	const unsigned csr = _mm_getcsr();
	((MatchPrepareFn)game_getFunction(RvaMatchPrepare))(match, 0);
	((MatchRunFn)game_getFunction(RvaMatchRun))(match, MatchRunToEnd, -1);
	_mm_setcsr(csr); // Run switches to round-to-nearest and flush-to-zero; restore ours
	readSide(readPointer(match, MatchTeamHome), &out->home);
	readSide(readPointer(match, MatchTeamAway), &out->away);
	uint32_t flags = 0;
	memcpy(&flags, match + MatchFlags, sizeof flags);
	out->finished = (flags & MatchFinishedFlag) != 0;
	deleteMatch(match);
	return true;
}

static uint8_t *loadMatch(ByteBuffer *bytes) {
	if (!inputBuffer) {
		uint8_t *buffer = VirtualAlloc(NULL, DataBufferSize, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
		if (!buffer) {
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
	if (!ok && match) {
		deleteMatch(match);
	}
	return ok ? match : NULL;
}

// Points the buffer's input stream at `bytes` and clears its error.
static void setInput(uint8_t *buffer, uint8_t *bytes, const size_t size) {
	uint8_t *shared = (uint8_t *)readPointer(buffer, DataBufferShared);
	uint8_t *end = bytes ? bytes + size : NULL;
	const uint32_t zero = 0;
	memcpy(shared + SharedBegin, &bytes, sizeof bytes);
	memcpy(shared + SharedEnd, &end, sizeof end);
	memcpy(shared + SharedCapacity, &end, sizeof end);
	memcpy(shared + SharedPosition, &zero, sizeof zero);
	memcpy((uint8_t *)readPointer(buffer, DataBufferInput) + StreamError, &zero, sizeof zero);
}

// The scalar deleting destructor (vtable slot 0), as the game's session uses.
static void deleteMatch(uint8_t *match) {
	MatchDeleteFn destroy = NULL;
	memcpy(&destroy, readPointer(match, 0), sizeof destroy);
	destroy(match, 1);
}

static void readSide(const uint8_t *team, MatchSide *side) {
	*side = (MatchSide){.goals = team[TeamGoals]};
	uint32_t flags = 0;
	memcpy(&flags, readPointer(team, TeamManager) + ManagerFlags, sizeof flags);
	side->human = (flags & ManagerHumanInControl) != 0;
	// The game reads the count as signed: a "negative" one means no players.
	const int count = team[TeamPlayerCount] <= INT8_MAX ? team[TeamPlayerCount] : 0;
	for (int i = 0; i < count && i < MatchMaxPlayers; ++i) {
		const uint8_t *player = readPointer(team, TeamPlayers + 8 * (ptrdiff_t)i);
		const uint8_t *stats = player ? readPointer(player, PlayerStats) : NULL;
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

static const uint8_t *readPointer(const uint8_t *base, const ptrdiff_t offset) {
	const uint8_t *pointer = NULL;
	memcpy(&pointer, base + offset, sizeof pointer);
	return pointer;
}
