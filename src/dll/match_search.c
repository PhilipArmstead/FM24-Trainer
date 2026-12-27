// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "dll/match_search.h"

#include "common/buffer.h"
#include "common/match_details.h"
#include "common/match_search.h"
#include "dll/database.h"
#include "dll/freeze.h"
#include "dll/game.h"
#include "dll/log.h"
#include "dll/match.h"
#include "dll/match_pause.h"
#include "dll/match_record.h"
#include "dll/match_shout.h"
#include "dll/match_talk.h"
#include "dll/parallel.h"
#include "enums/game.h"
#include "enums/match.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>


typedef enum SearchState {
	SearchIdle,
	SearchPreparing, // replaying to the first time and playing the no-shout (or no-talk) ending
	SearchRunning,
	SearchDone,
	SearchTooLate, // no time left before half-time
	SearchStale,
	SearchStopped,
	SearchFailed,
} SearchState;

// Set by matchSearch_start before the thread starts; read-only until it ends.
static int side;
static uint64_t generation;
static uint32_t standsAt; // where the live match stands, at most firstTick
static uint32_t firstTick;
static MatchNames names; // the squads'
static bool talking;     // the futures are `talks`', all at firstTick, rather than shouts'
static MatchTalks talks;
static uint8_t *paused; // the match at firstTick (not yet played), the thread's to delete

// Written by the search thread, read by polls: under `lock`.
static SRWLOCK lock = SRWLOCK_INIT;
static SearchState state;
static MatchPrediction atFirst;  // the match at firstTick
static MatchPrediction baseline; // the no-shout (or no-talk) ending
static MatchDetails baselineDetails;
static bool firstHalf; // futures end at half-time; the search thread's to set
static size_t tickCount;
static uint32_t ticks[MatchSearchMaxTicks];
static MatchFuture found[(size_t)MatchSearchMaxTicks * (size_t)ShoutCount];
static size_t foundCount;
static const MatchFuture *listed[sizeof found / sizeof *found]; // the last poll's, best first

// The match at the first pass's times (firstTick + index x MatchSearchCheckpointTicks), NULL until
// played there: later times start from these. Under `lock`; deleted once every worker has ended.
static uint8_t *checkpoints[MatchSearchMaxCheckpoints];

static HANDLE thread;
static volatile long cancelled;
static volatile long tried;

static uint8_t *copyMatch(const MatchLive *live, uint32_t *latest, char *out, size_t size);
static uint8_t *loadKickOff(void);
static void loadNames(const uint8_t *match);
static DWORD WINAPI runSearch(LPVOID parameter);
static void tryTick(void *context, size_t index);
static uint8_t *findCheckpoint(uint32_t tick);
static bool keepCheckpoint(uint8_t *match, uint32_t tick);
static void tryTalk(void *context, size_t index);
static bool playFuture(uint8_t *match, bool added, MatchFuture future);
static void playOut(uint8_t *match);
static void setState(SearchState next);
static void endThread(void);
static void appendFuture(ByteBuffer *list, const MatchFuture *future, bool meetsGoals);
static void formatTime(uint32_t tick, char *out, size_t size);

bool matchSearch_start(char *out, const size_t size) {
	AcquireSRWLockShared(&lock);
	const bool busy = state == SearchPreparing || state == SearchRunning;
	ReleaseSRWLockShared(&lock);
	if (busy) {
		(void)snprintf(out, size, "error: a search is running; stop it first");
		return false;
	}
	endThread();
	MatchLive live = {0};
	if (!matchShout_readLive(&live)) {
		(void)snprintf(out, size, "error: no watched match is in progress");
		return false;
	}
	if (!live.paused) {
		(void)snprintf(out, size, "error: pause the match first");
		return false;
	}
	uint32_t latest = 0;
	uint8_t *match = copyMatch(&live, &latest, out, size);
	if (!match) {
		return false;
	}
	talking = false;
	// The talk is due until the change it makes goes in.
	if ((live.stopKind == ClientStopKickOff || live.stopKind == ClientStopHalfTime) &&
			latest <= live.stopTick && !match_hasChange(match, side, live.stopTick)) {
		freeze_hold();
		match_run(match, (int32_t)live.stopTick);
		freeze_release();
		talking = matchTalk_isDue(match);
	}
	if (talking) {
		standsAt = live.stopTick;
		firstTick = live.stopTick;
		if (!matchTalk_list(match, side, &talks)) {
			match_delete(match);
			AcquireSRWLockExclusive(&lock);
			state = SearchIdle;
			foundCount = 0; // the last search's futures may point at the talks just overwritten
			ReleaseSRWLockExclusive(&lock);
			(void)snprintf(out, size, "error: cannot list the team talks; see the log");
			return false;
		}
	} else {
		const uint32_t earliest = live.runUntil + ShoutLeadTicks;
		standsAt = live.runUntil > latest ? live.runUntil : latest + 1;
		firstTick = earliest > latest ? earliest : latest + 1;
	}
	loadNames(match);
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
	log_message("search: %s", out);
	return true;
}

// The live match at its latest change, for the caller to delete, with that change's tick (0 if
// none); sets `side` and `generation`. NULL with the reason in `out`.
static uint8_t *copyMatch(const MatchLive *live, uint32_t *latest, char *out, const size_t size) {
	uint8_t *match = NULL;
	if (live->stopKind == ClientStopKickOff && !live->stopTick) {
		// No change has been applied to record yet, or the record is the last match's.
		generation = matchRecord_getGeneration();
		match = loadKickOff();
	}
	if (!match) {
		MatchPrediction info = {0};
		switch (matchPause_copy(&match, &info, &generation)) {
			case MatchPauseOk: break;
			case MatchPauseNoRecord:
				(void)snprintf(out, size, "error: no watched match recorded yet");
				return NULL;
			case MatchPauseNotLoaded:
				(void)snprintf(out, size, "error: the match record does not load; see the log");
				return NULL;
			case MatchPauseTimedOut:
				(void)snprintf(out, size, "error: the replay up to the latest change took too long");
				return NULL;
		}
		*latest = info.recordTick == (uint32_t)MatchNoTick ? 0 : info.recordTick;
	}
	side = match_findHumanSide(match);
	if (side < 0) {
		match_delete(match);
		(void)snprintf(out, size, "error: no single human side in this match");
		return NULL;
	}
	return match;
}

// The match at its kick-off, before the human side's talk; NULL once that has been applied.
static uint8_t *loadKickOff(void) {
	ByteBuffer bytes = {0};
	if (!matchShout_copySessionBytes(&bytes)) {
		return NULL;
	}
	game_initThread();
	freeze_hold();
	uint8_t *match = match_load(&bytes);
	const int human = match ? match_findHumanSide(match) : -1;
	if (human >= 0 && match_hasChange(match, human, 0)) {
		match_delete(match);
		match = NULL;
	}
	freeze_release();
	buffer_free(&bytes);
	return match;
}

void matchSearch_poll(const uint32_t goals, char *out, const size_t size, ByteBuffer *list) {
	buffer_clear(list);
	AcquireSRWLockExclusive(&lock);
	if ((state == SearchPreparing || state == SearchRunning) &&
			matchRecord_getGeneration() != generation) {
		cancelled = 1;
		state = SearchStale;
	}
	const size_t count = matchSearch_selectFutures(goals, side, &baseline, found, foundCount, listed);
	if (state != SearchIdle && state != SearchPreparing && state != SearchTooLate &&
			state != SearchFailed) {
		const MatchFuture none = {
			.talk = talking ? "No talk" : NULL, .ending = baseline, .details = baselineDetails};
		appendFuture(list, &none, matchSearch_meetsGoals(goals, side, &atFirst, &baseline, &baseline));
	}
	for (size_t i = 0; i < count && i < MatchSearchMaxShown; ++i) {
		appendFuture(list, listed[i], true);
	}
	char from[MatchSearchTimeLength];
	formatTime(firstTick, from, sizeof from);
	const unsigned total = (unsigned)(talking ? talks.count : tickCount * ShoutCount);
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
				count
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
				count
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
				out, size, "ok: stopped: %ld of %u futures tried, %zu meet the goals", tried, total, count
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

// Reading everyone in the database is slow, so the names are kept while the squads are the same.
static void loadNames(const uint8_t *match) {
	static uint32_t loaded[2][MatchMaxPlayers];
	uint32_t ids[2][MatchMaxPlayers];
	match_readPlayerIds(match, ids);
	if (memcmp(ids, loaded, sizeof ids) == 0) {
		return;
	}
	memset(&names, 0, sizeof names);
	PeopleIndex people = {0};
	if (!database_loadPeople(&people)) {
		log_message("search: cannot read the players' names");
		return;
	}
	for (int team = 0; team < 2; ++team) {
		for (int i = 0; i < MatchMaxPlayers; ++i) {
			const uint8_t *person = ids[team][i] ? database_findPerson(&people, ids[team][i]) : NULL;
			char *name = names.names[team][i];
			if (person && !database_getShortName(person, name, sizeof names.names[team][i])) {
				name[0] = 0;
			}
		}
	}
	database_freePeople(&people);
	memcpy(loaded, ids, sizeof loaded);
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
	MatchDetails endingDetails = {0};
	uint32_t last = 0;
	AcquireSRWLockExclusive(&lock);
	firstHalf = toHalfTime;
	ReleaseSRWLockExclusive(&lock);
	if (rest && talking && !matchTalk_add(rest, &talks, NULL)) {
		match_delete(rest);
		rest = NULL;
	}
	if (rest) {
		playOut(rest);
		match_read(rest, &ending);
		match_readDetails(rest, &endingDetails);
		// The whistle's own tick has the team talk, so it is too late for a shout.
		last = match_getClock(rest) - toHalfTime;
		match_delete(rest);
	}
	freeze_release();
	AcquireSRWLockExclusive(&lock);
	atFirst = first;
	baseline = ending;
	baselineDetails = endingDetails;
	tickCount =
		rest && !talking ? matchSearch_orderTicks(firstTick, last, ticks, MatchSearchMaxTicks) : 0;
	if (state == SearchPreparing) {
		state = !rest                                  ? SearchFailed
						: toHalfTime && !talking && !tickCount ? SearchTooLate
																									 : SearchRunning;
	}
	const size_t count = talking ? talks.count : tickCount;
	ReleaseSRWLockExclusive(&lock);
	if (!rest) {
		log_message("search: cannot play the match as it stands");
	} else if (!parallel_run(talking ? tryTalk : tryTick, NULL, count)) {
		cancelled = 1;
	}
	AcquireSRWLockExclusive(&lock);
	if (state == SearchRunning) {
		state = cancelled ? SearchStopped : SearchDone;
	}
	ReleaseSRWLockExclusive(&lock);
	freeze_hold();
	match_delete(paused);
	for (size_t i = 0; i < MatchSearchMaxCheckpoints; ++i) {
		if (checkpoints[i]) {
			match_delete(checkpoints[i]);
			checkpoints[i] = NULL;
		}
	}
	freeze_release();
	paused = NULL;
	log_message("search: ended, %ld futures tried", tried);
	return 0;
}

// Plays a copy of the latest checkpoint to the time, then tries each shout there on copies of that.
static void tryTick(void *context, const size_t index) {
	(void)context;
	if (cancelled) {
		return;
	}
	const uint32_t tick = ticks[index];
	freeze_hold();
	uint8_t *atTick = match_copy(findCheckpoint(tick));
	MatchPrediction before = {0};
	if (atTick) {
		match_run(atTick, (int32_t)tick);
		match_read(atTick, &before);
	}
	freeze_release();
	if (!atTick) {
		return;
	}
	const bool kept = keepCheckpoint(atTick, tick);
	for (unsigned i = 0; i < ShoutCount && !cancelled; ++i) {
		const uint32_t code = (uint32_t)ShoutEncourage << i;
		freeze_hold();
		uint8_t *copy = match_copy(atTick);
		const bool added = copy && matchShout_add(copy, side, code, tick);
		const MatchFuture future = {.shout = code, .tick = tick, .atShout = before};
		if (playFuture(copy, added, future)) {
			InterlockedIncrement(&tried);
		}
	}
	if (!kept) {
		freeze_hold();
		match_delete(atTick);
		freeze_release();
	}
}

// The latest match played no further than `tick`: a checkpoint, or the paused match.
static uint8_t *findCheckpoint(const uint32_t tick) {
	uint8_t *match = NULL;
	AcquireSRWLockShared(&lock);
	for (size_t i = (tick - firstTick) / MatchSearchCheckpointTicks; i > 0 && !match; --i) {
		match = checkpoints[i];
	}
	ReleaseSRWLockShared(&lock);
	return match ? match : paused;
}

// Keeps the match at `tick`, which is only copied from now on, if that is a checkpoint's time.
static bool keepCheckpoint(uint8_t *match, const uint32_t tick) {
	const uint32_t offset = tick - firstTick;
	if (!offset || offset % MatchSearchCheckpointTicks) {
		return false; // the paused match serves for the first
	}
	AcquireSRWLockExclusive(&lock);
	checkpoints[offset / MatchSearchCheckpointTicks] = match;
	ReleaseSRWLockExclusive(&lock);
	return true;
}

// Gives the talk in a copy of the paused match.
static void tryTalk(void *context, const size_t index) {
	(void)context;
	if (cancelled) {
		return;
	}
	const MatchTalk *talk = &talks.talks[index];
	freeze_hold();
	uint8_t *copy = match_copy(paused);
	const bool added = copy && matchTalk_add(copy, &talks, talk);
	const MatchFuture future = {
		.shout = TalkFirstId + (uint32_t)index,
		.tick = firstTick,
		.talk = talk->text,
		.atShout = atFirst,
	};
	if (playFuture(copy, added, future)) {
		InterlockedIncrement(&tried);
	}
}

// Plays `match` (NULL if it could not be copied) out if its shout or talk was `added`, keeps the
// ending in `future`, and deletes it. Ends the caller's freeze_hold.
static bool playFuture(uint8_t *match, const bool added, MatchFuture future) {
	if (added) {
		playOut(match);
		match_read(match, &future.ending);
		match_readDetails(match, &future.details);
		future.goalDifference = matchSearch_getGoalDifference(&future.ending, side);
	}
	if (match) {
		match_delete(match);
	}
	freeze_release();
	if (!added) {
		return false;
	}
	AcquireSRWLockExclusive(&lock);
	if (foundCount < sizeof found / sizeof *found) {
		found[foundCount++] = future;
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

// Under `lock`.
static void appendFuture(ByteBuffer *list, const MatchFuture *future, const bool meetsGoals) {
	char line[MatchSearchLineLength];
	matchSearch_formatFuture(future, meetsGoals, line, sizeof line);
	if (!buffer_append(list, line, strlen(line)) || !buffer_append(list, "\n", 1) ||
			!matchDetails_append(&future->details, &future->ending, firstHalf, &names, list)) {
		log_message("search: out of memory listing the futures");
	}
}

static void formatTime(const uint32_t tick, char *out, const size_t size) {
	if (talking) {
		(void)snprintf(out, size, "%s", tick ? "half-time" : "kick-off");
		return;
	}
	(void)snprintf(
		out,
		size,
		"%u:%02u",
		(unsigned)(tick / MatchTicksPerMinute),
		(unsigned)(tick / (MatchTicksPerMinute / 60) % 60)
	);
}
