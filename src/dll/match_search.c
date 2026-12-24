// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "dll/match_search.h"

#include "common/buffer.h"
#include "common/match_search.h"
#include "dll/freeze.h"
#include "dll/game.h"
#include "dll/log.h"
#include "dll/match.h"
#include "dll/match_pause.h"
#include "dll/match_record.h"
#include "dll/match_shout.h"
#include "dll/parallel.h"
#include "enums/match.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>


typedef enum SearchState {
	SearchIdle,
	SearchPreparing, // replaying to the first time and playing the no-shout ending
	SearchRunning,
	SearchDone,
	SearchTooLate, // no time left before half-time
	SearchStale,
	SearchStopped,
	SearchFailed,
} SearchState;

// Set by matchSearch_start before the thread starts; read-only until it ends.
static uint32_t goals;
static int side;
static uint64_t generation;
static uint32_t standsAt; // where the live match stands, at most firstTick
static uint32_t firstTick;
static uint8_t *paused; // the match at firstTick (not yet played), the thread's to delete

// Written by the search thread, read by polls: under `lock`.
static SRWLOCK lock = SRWLOCK_INIT;
static SearchState state;
static MatchPrediction atFirst;  // the match at firstTick
static MatchPrediction baseline; // the no-shout ending
static bool firstHalf;           // futures end at half-time; the search thread's to set
static size_t tickCount;
static uint32_t ticks[MatchSearchMaxTicks];
static MatchFuture found[(size_t)MatchSearchMaxTicks * (size_t)ShoutCount];
static size_t foundCount;

static HANDLE thread;
static volatile long cancelled;
static volatile long tried;

static DWORD WINAPI runSearch(LPVOID parameter);
static void tryTick(void *context, size_t index);
static bool
tryShout(const uint8_t *atTick, const MatchPrediction *before, uint32_t code, uint32_t tick);
static void playOut(uint8_t *match);
static void setState(SearchState next);
static void endThread(void);
static void appendLine(ByteBuffer *list, const char *line);
static void formatTime(uint32_t tick, char *out, size_t size);

bool matchSearch_start(const uint32_t wanted, char *out, const size_t size) {
	AcquireSRWLockShared(&lock);
	const bool busy = state == SearchPreparing || state == SearchRunning;
	ReleaseSRWLockShared(&lock);
	if (busy) {
		(void)snprintf(out, size, "error: a search is running; stop it first");
		return false;
	}
	endThread();
	uint32_t runUntil = 0;
	bool isPaused = false;
	if (!matchShout_readLive(&runUntil, &isPaused)) {
		(void)snprintf(out, size, "error: no watched match is in progress");
		return false;
	}
	if (!isPaused) {
		(void)snprintf(out, size, "error: pause the match first");
		return false;
	}
	uint8_t *match = NULL;
	MatchPrediction info = {0};
	uint64_t built = 0;
	switch (matchPause_copy(&match, &info, &built)) {
		case MatchPauseOk: break;
		case MatchPauseNoRecord:
			(void)snprintf(out, size, "error: no watched match recorded yet");
			return false;
		case MatchPauseNotLoaded:
			(void)snprintf(out, size, "error: the match record does not load; see the log");
			return false;
		case MatchPauseTimedOut:
			(void)snprintf(out, size, "error: the replay up to the latest change took too long");
			return false;
	}
	side = match_findHumanSide(match);
	if (side < 0) {
		match_delete(match);
		(void)snprintf(out, size, "error: no single human side in this match");
		return false;
	}
	const uint32_t latest = info.recordTick == (uint32_t)MatchNoTick ? 0 : info.recordTick;
	goals = wanted;
	generation = built;
	const uint32_t earliest = runUntil + ShoutLeadTicks;
	standsAt = runUntil > latest ? runUntil : latest + 1;
	firstTick = earliest > latest ? earliest : latest + 1;
	paused = match;
	cancelled = 0;
	tried = 0;
	AcquireSRWLockExclusive(&lock);
	state = SearchPreparing;
	firstHalf = false;
	tickCount = 0;
	foundCount = 0;
	ReleaseSRWLockExclusive(&lock);
	thread = CreateThread(NULL, 0, runSearch, NULL, 0, NULL);
	if (!thread) {
		const DWORD error = GetLastError();
		match_delete(match);
		paused = NULL;
		setState(SearchFailed);
		(void)snprintf(out, size, "error: cannot start the search (Windows error %lu)", error);
		return false;
	}
	char from[MatchSearchTimeLength];
	formatTime(firstTick, from, sizeof from);
	(void)snprintf(out, size, "ok: searching from %s", from);
	log_message("search: %s, goals %u", out, (unsigned)goals);
	return true;
}

void matchSearch_poll(char *out, const size_t size, ByteBuffer *list) {
	buffer_clear(list);
	AcquireSRWLockExclusive(&lock);
	if ((state == SearchPreparing || state == SearchRunning) &&
			matchRecord_getGeneration() != generation) {
		cancelled = 1;
		state = SearchStale;
	}
	qsort(found, foundCount, sizeof *found, matchSearch_compareFutures);
	char line[MatchSearchLineLength];
	if (state != SearchIdle && state != SearchPreparing && state != SearchTooLate &&
			state != SearchFailed) {
		const MatchFuture none = {.ending = baseline};
		matchSearch_formatFuture(
			&none, matchSearch_meetsGoals(goals, side, &atFirst, &baseline, &baseline), line, sizeof line
		);
		appendLine(list, line);
	}
	for (size_t i = 0; i < foundCount && i < MatchSearchMaxShown; ++i) {
		matchSearch_formatFuture(&found[i], true, line, sizeof line);
		appendLine(list, line);
	}
	char from[MatchSearchTimeLength];
	formatTime(firstTick, from, sizeof from);
	const unsigned total = (unsigned)(tickCount * ShoutCount);
	const char *until = firstHalf ? " to half-time" : "";
	switch (state) {
		case SearchIdle: (void)snprintf(out, size, "ok: no search yet"); break;
		case SearchPreparing: (void)snprintf(out, size, "ok: searching: replaying to %s", from); break;
		case SearchRunning:
			(void)snprintf(
				out,
				size,
				"ok: searching from %s%s: %ld of %u futures tried, %zu meet the goals",
				from,
				until,
				tried,
				total,
				foundCount
			);
			break;
		case SearchDone:
			(void)snprintf(
				out,
				size,
				"ok: done: %u futures tried from %s%s, %zu meet the goals",
				total,
				from,
				until,
				foundCount
			);
			break;
		case SearchTooLate:
			(void)snprintf(
				out, size, "ok: too late to shout before half-time; search again in the second half"
			);
			break;
		case SearchStale:
			(void)snprintf(out, size, "ok: stale: a change was applied after the search started");
			break;
		case SearchStopped:
			(void)snprintf(
				out,
				size,
				"ok: stopped: %ld of %u futures tried, %zu meet the goals",
				tried,
				total,
				foundCount
			);
			break;
		case SearchFailed: (void)snprintf(out, size, "error: the search failed; see the log"); break;
	}
	ReleaseSRWLockExclusive(&lock);
}

void matchSearch_stop(char *out, const size_t size) {
	cancelled = 1;
	endThread();
	AcquireSRWLockExclusive(&lock);
	if (state == SearchPreparing || state == SearchRunning) {
		state = SearchStopped;
	}
	ReleaseSRWLockExclusive(&lock);
	(void)snprintf(out, size, "ok: stopped");
}

static DWORD WINAPI runSearch(LPVOID parameter) {
	(void)parameter;
	game_initThread();
	freeze_hold(); // replays never block in the kernel, so a freeze could not pause this thread
	match_run(paused, (int32_t)standsAt);
	const bool toHalfTime = match_isFirstHalf(paused);
	match_run(paused, (int32_t)firstTick);
	MatchPrediction first = {0};
	match_read(paused, &first);
	uint8_t *rest = match_copy(paused);
	MatchPrediction ending = {0};
	uint32_t last = 0;
	AcquireSRWLockExclusive(&lock);
	firstHalf = toHalfTime;
	ReleaseSRWLockExclusive(&lock);
	if (rest) {
		playOut(rest);
		match_read(rest, &ending);
		// The whistle's own tick has the team talk, so it is too late for a shout.
		last = match_getClock(rest) - toHalfTime;
		match_delete(rest);
	}
	freeze_release();
	AcquireSRWLockExclusive(&lock);
	atFirst = first;
	baseline = ending;
	tickCount = rest ? matchSearch_orderTicks(firstTick, last, ticks, MatchSearchMaxTicks) : 0;
	if (state == SearchPreparing) {
		state = !rest ? SearchFailed : toHalfTime && !tickCount ? SearchTooLate : SearchRunning;
	}
	const size_t count = tickCount;
	ReleaseSRWLockExclusive(&lock);
	if (!rest) {
		log_message("search: cannot copy the paused match");
	} else if (!parallel_run(tryTick, NULL, count)) {
		cancelled = 1;
	}
	AcquireSRWLockExclusive(&lock);
	if (state == SearchRunning) {
		state = cancelled ? SearchStopped : SearchDone;
	}
	const size_t kept = foundCount;
	ReleaseSRWLockExclusive(&lock);
	freeze_hold();
	match_delete(paused);
	freeze_release();
	paused = NULL;
	log_message("search: ended, %ld futures tried, %zu meet the goals", tried, kept);
	return 0;
}

// Plays a copy of the paused match to the time, then tries each shout there on copies of that.
static void tryTick(void *context, const size_t index) {
	(void)context;
	if (cancelled) {
		return;
	}
	const uint32_t tick = ticks[index];
	freeze_hold();
	uint8_t *atTick = match_copy(paused);
	MatchPrediction before = {0};
	if (atTick) {
		match_run(atTick, (int32_t)tick);
		match_read(atTick, &before);
	}
	freeze_release();
	if (!atTick) {
		return;
	}
	for (unsigned i = 0; i < ShoutCount && !cancelled; ++i) {
		if (tryShout(atTick, &before, (uint32_t)ShoutEncourage << i, tick)) {
			InterlockedIncrement(&tried);
		}
	}
	freeze_hold();
	match_delete(atTick);
	freeze_release();
}

static bool tryShout(
	const uint8_t *atTick,
	const MatchPrediction *before,
	const uint32_t code,
	const uint32_t tick
) {
	freeze_hold();
	uint8_t *copy = match_copy(atTick);
	const bool ok = copy && matchShout_add(copy, side, code, tick);
	MatchPrediction ending = {0};
	if (ok) {
		playOut(copy);
		match_read(copy, &ending);
	}
	if (copy) {
		match_delete(copy);
	}
	freeze_release();
	if (!ok) {
		return false;
	}
	AcquireSRWLockExclusive(&lock);
	if (matchSearch_meetsGoals(goals, side, before, &ending, &baseline) &&
			foundCount < sizeof found / sizeof *found) {
		found[foundCount++] = (MatchFuture){
			.shout = code,
			.tick = tick,
			.goalDifference = matchSearch_getGoalDifference(&ending, side),
			.ending = ending,
		};
	}
	ReleaseSRWLockExclusive(&lock);
	return true;
}

// Plays a future to where it is judged.
static void playOut(uint8_t *match) {
	if (firstHalf) {
		match_runToHalfTime(match);
	} else {
		match_run(match, MatchNoTick);
	}
}

static void setState(const SearchState next) {
	AcquireSRWLockExclusive(&lock);
	state = next;
	ReleaseSRWLockExclusive(&lock);
}

// Waits for the search thread, if any, to end.
static void endThread(void) {
	if (thread) {
		WaitForSingleObject(thread, INFINITE);
		CloseHandle(thread);
		thread = NULL;
	}
}

static void appendLine(ByteBuffer *list, const char *line) {
	if (!buffer_append(list, line, strlen(line)) || !buffer_append(list, "\n", 1)) {
		log_message("search: out of memory listing the futures");
	}
}

static void formatTime(const uint32_t tick, char *out, const size_t size) {
	(void)snprintf(
		out,
		size,
		"%u:%02u",
		(unsigned)(tick / MatchTicksPerMinute),
		(unsigned)(tick / (MatchTicksPerMinute / 60) % 60)
	);
}
