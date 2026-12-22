// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "dll/match_record.h"

#include "common/buffer.h"
#include "common/match_prediction.h"
#include "dll/freeze.h"
#include "dll/game.h"
#include "dll/hook.h"
#include "dll/log.h"
#include "dll/match_pause.h"
#include "dll/match_shout.h"
#include "enums/game.h"
#include "enums/match.h"

#include <stdio.h>
#include <string.h>
#include <windows.h>


static CallHook serializeHook = {RvaMatchSerializeCall, RvaMatchSerialize, NULL};
static bool enabled; // the job thread's alone

// The latest record, written on the game's thread and read on the job thread.
static SRWLOCK recordLock = SRWLOCK_INIT;
static ByteBuffer record;
static uint32_t recordTick = (uint32_t)MatchNoTick;
static size_t recordChanges;
static uint64_t recordGeneration;

static void installHook(void *context);
static char onSerialize(uint8_t *match, uint8_t *stream, int64_t zero);
static void keepRecord(const uint8_t *match, const uint8_t *stream);

bool matchRecord_enable(char *error, const size_t size) {
	if (!enabled) {
		bool installed = false;
		const FreezeResult frozen = freeze_run(installHook, &installed);
		if (frozen != FreezeOk || !installed) {
			(void)snprintf(
				error,
				size,
				frozen == FreezeNotPaused ? "the game is busy (is the match harness running?)"
																	: "cannot install the match recorder; see the log"
			);
			log_message("match recorder: cannot install its hook");
			return false;
		}
		enabled = true;
		log_message("match recorder on");
	}
	if (!matchPause_start()) {
		(void)snprintf(error, size, "cannot start the match recorder; see the log");
		return false;
	}
	return true;
}

bool matchRecord_copy(ByteBuffer *out, uint32_t *tick, size_t *changes, uint64_t *generation) {
	AcquireSRWLockShared(&recordLock);
	buffer_clear(out);
	const bool ok = record.length && buffer_append(out, record.data, record.length);
	*tick = recordTick;
	*changes = recordChanges;
	*generation = recordGeneration;
	ReleaseSRWLockShared(&recordLock);
	return ok;
}

uint64_t matchRecord_getGeneration(void) {
	AcquireSRWLockShared(&recordLock);
	const uint64_t generation = recordGeneration;
	ReleaseSRWLockShared(&recordLock);
	return generation;
}

static void installHook(void *context) {
	*(bool *)context = hook_installCall(&serializeHook, (VoidFn)onSerialize);
}

// Runs on the game's thread in place of the session's serialise call.
static char onSerialize(uint8_t *match, uint8_t *stream, const int64_t zero) {
	matchShout_stamp(match);
	const char ok = ((MatchSerializeFn)game_getFunction(RvaMatchSerialize))(match, stream, zero);
	if (ok) {
		keepRecord(match, stream);
	}
	return ok;
}

static void keepRecord(const uint8_t *match, const uint8_t *stream) {
	const uint8_t *shared = NULL;
	const uint8_t *begin = NULL;
	uint32_t size = 0;
	memcpy(&shared, stream + StreamSharedBuffer, sizeof shared);
	if (shared) {
		memcpy(&begin, shared + SharedBegin, sizeof begin);
		memcpy(&size, shared + SharedPosition, sizeof size);
	}
	if (!matchPrediction_isRecord(begin, size)) {
		log_message("match recorder: the session's buffer holds no match record");
		return;
	}
	// The scratch match it serialised holds the changes the record carries.
	const uint8_t *const *change = NULL;
	const uint8_t *const *end = NULL;
	memcpy(&change, match + MatchChanges, sizeof change);
	memcpy(&end, match + MatchChanges + sizeof change, sizeof end);
	uint32_t tick = (uint32_t)MatchNoTick;
	size_t count = 0;
	for (; change && change < end; ++change, ++count) {
		int32_t at = 0;
		memcpy(&at, *change + ChangeTick, sizeof at);
		if (at >= 0 && (tick == (uint32_t)MatchNoTick || (uint32_t)at > tick)) {
			tick = (uint32_t)at;
		}
	}
	AcquireSRWLockExclusive(&recordLock);
	buffer_clear(&record);
	const bool kept = buffer_append(&record, begin, size);
	if (kept) {
		recordTick = tick;
		recordChanges = count;
		++recordGeneration;
	} else {
		log_message("match recorder: out of memory keeping a %u-byte record", (unsigned)size);
	}
	const uint64_t generation = recordGeneration;
	ReleaseSRWLockExclusive(&recordLock);
	if (kept) {
		matchPause_notify(generation);
	}
}
