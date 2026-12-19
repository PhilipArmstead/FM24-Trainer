// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "dll/match_pause.h"

#include "common/buffer.h"
#include "dll/freeze.h"
#include "dll/game.h"
#include "dll/log.h"
#include "dll/match.h"
#include "dll/match_record.h"
#include "enums/match.h"

#include <windows.h>


static SRWLOCK lock = SRWLOCK_INIT;
static CONDITION_VARIABLE changed = CONDITION_VARIABLE_INIT;
static bool started;         // the job thread's alone
static uint64_t wanted;      // the latest record's generation (0: none yet)
static uint64_t built;       // the generation `paused` was built from
static uint8_t *paused;      // NULL if that record did not load
static MatchPrediction info; // its record's tick and change count

static DWORD WINAPI runBuilder(LPVOID parameter);
static uint8_t *build(ByteBuffer *record, MatchPrediction *fields, uint64_t *generation);

bool matchPause_start(void) {
	if (started) {
		return true;
	}
	HANDLE thread = CreateThread(NULL, 0, runBuilder, NULL, 0, NULL);
	if (!thread) {
		log_message("match pause: cannot start its thread (Windows error %lu)", GetLastError());
		return false;
	}
	CloseHandle(thread);
	started = true;
	return true;
}

void matchPause_notify(const uint64_t generation) {
	AcquireSRWLockExclusive(&lock);
	wanted = generation;
	WakeAllConditionVariable(&changed);
	ReleaseSRWLockExclusive(&lock);
}

MatchPauseResult matchPause_copy(uint8_t **match, MatchPrediction *fields, uint64_t *generation) {
	*match = NULL;
	MatchPauseResult result = MatchPauseOk;
	AcquireSRWLockExclusive(&lock);
	while (built != wanted && result == MatchPauseOk) {
		if (!SleepConditionVariableSRW(&changed, &lock, MatchPauseWaitMs, 0)) {
			result = MatchPauseTimedOut;
		}
	}
	if (result == MatchPauseOk) {
		*fields = info;
		*generation = built;
		if (!wanted) {
			result = MatchPauseNoRecord;
		} else if (!paused || !(*match = match_copy(paused))) {
			result = MatchPauseNotLoaded;
		}
	}
	ReleaseSRWLockExclusive(&lock);
	return result;
}

static DWORD WINAPI runBuilder(LPVOID parameter) {
	(void)parameter;
	game_initThread();
	ByteBuffer record = {0};
	for (;;) {
		AcquireSRWLockExclusive(&lock);
		while (built == wanted) {
			SleepConditionVariableSRW(&changed, &lock, INFINITE, 0);
		}
		uint64_t generation = wanted; // kept if the copy fails, so a failure isn't retried forever
		ReleaseSRWLockExclusive(&lock);
		MatchPrediction fields = {0};
		uint8_t *next = build(&record, &fields, &generation);
		AcquireSRWLockExclusive(&lock);
		uint8_t *old = paused;
		paused = next;
		info = fields;
		built = generation;
		WakeAllConditionVariable(&changed);
		ReleaseSRWLockExclusive(&lock);
		if (old) {
			freeze_hold();
			match_delete(old);
			freeze_release();
		}
	}
}

// The latest record's match, replayed up to (not through) its latest change; NULL if it won't load.
static uint8_t *build(ByteBuffer *record, MatchPrediction *fields, uint64_t *generation) {
	if (!matchRecord_copy(record, &fields->recordTick, &fields->changes, generation)) {
		log_message("match pause: cannot copy the record");
		return NULL;
	}
	freeze_hold(); // this thread never blocks in the kernel while replaying, so a freeze would fail
	uint8_t *match = match_load(record);
	if (match && fields->recordTick != (uint32_t)MatchNoTick) {
		match_run(match, (int32_t)fields->recordTick);
	}
	freeze_release();
	if (!match) {
		log_message("match pause: the record does not load");
	}
	return match;
}
