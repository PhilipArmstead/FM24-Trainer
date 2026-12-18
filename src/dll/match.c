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

static void setInput(uint8_t *buffer, uint8_t *bytes, size_t size);
static void readSide(const uint8_t *team, MatchSide *side);
static const uint8_t *readPointer(const uint8_t *base, ptrdiff_t offset);

bool match_playToEnd(ByteBuffer *bytes, MatchPrediction *out) {
	game_initThread();
	uint8_t *match = match_load(bytes);
	if (!match) {
		log_message("match: the record does not load");
		return false;
	}
	match_run(match, MatchNoTick);
	match_read(match, out);
	match_delete(match);
	return true;
}

uint8_t *match_load(ByteBuffer *bytes) {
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
	uint8_t *copy = ((MatchCreateFn)game_getFunction(RvaMatchCreate))();
	if (copy) {
		((MatchCopyFn)game_getFunction(RvaMatchCopy))(copy, match);
	}
	return copy;
}

void match_read(const uint8_t *match, MatchPrediction *out) {
	readSide(readPointer(match, MatchTeamHome), &out->home);
	readSide(readPointer(match, MatchTeamAway), &out->away);
	uint32_t flags = 0;
	memcpy(&flags, match + MatchFlags, sizeof flags);
	out->finished = (flags & MatchFinishedFlag) != 0;
	memcpy(&out->clock, match + MatchClock, sizeof out->clock);
	memcpy(&out->rng, match + MatchRng, sizeof out->rng);
}

// The scalar deleting destructor (vtable slot 0), as the game's session uses.
void match_delete(uint8_t *match) {
	MatchDeleteFn destroy = NULL;
	memcpy(&destroy, readPointer(match, 0), sizeof destroy);
	destroy(match, 1);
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
