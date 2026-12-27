// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "dll/match_shout.h"

#include "common/buffer.h"
#include "common/match_prediction.h"
#include "dll/freeze.h"
#include "dll/game.h"
#include "dll/log.h"
#include "dll/match.h"
#include "dll/match_pause.h"
#include "dll/memory.h"
#include "enums/game.h"
#include "enums/match.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>


typedef struct Queue {
	uint8_t *shout; // the session's once `ok`
	bool ok;
} Queue;

static uint8_t *
buildShoutAt(uint32_t code, uint32_t tick, int *side, unsigned *players, char *out, size_t size);
static void queueShout(void *context);
static void moveFutureChangesFirst(uint8_t **start, uint8_t **end, int32_t applied);
static uint8_t *findSession(void);
static uint8_t *findClient(const uint8_t *session);
static uint8_t *
buildShout(const uint8_t *match, int side, uint32_t code, int32_t clock, unsigned *players);
static unsigned fillEntries(uint8_t *shout, const uint8_t *team, uint32_t code);
static bool isQueuedShout(const uint8_t *change);
static bool replaceQueuedShout(uint8_t *session, uint8_t *shout);
static bool pushChange(uint8_t *session, uint8_t *change);
static int32_t readI32(const uint8_t *base, ptrdiff_t offset);
static void writeI32(uint8_t *base, ptrdiff_t offset, int32_t value);

bool matchShout_readLive(MatchLive *out) {
	const uint8_t *client = findClient(findSession());
	uint8_t state[ClientPausedOther + 1 - ClientStopTick];
	if (!client || !memory_read(client + ClientStopTick, state, sizeof state)) {
		return false;
	}
	const int32_t stopTick = readI32(state, 0);
	const int32_t runUntil = readI32(state, ClientRunUntil - ClientStopTick);
	*out = (MatchLive){
		.stopTick = stopTick > 0 ? (uint32_t)stopTick : 0,
		.stopKind = state[ClientStopKind - ClientStopTick],
		.runUntil = runUntil > 0 ? (uint32_t)runUntil : 0,
		.paused =
			state[ClientPauseRequested - ClientStopTick] || state[ClientPausedOther - ClientStopTick],
	};
	return true;
}

bool matchShout_copySessionBytes(ByteBuffer *out) {
	const uint8_t *session = findSession();
	uint8_t *shared = NULL;
	uint8_t *begin = NULL;
	uint32_t size = 0;
	if (!session || !memory_readPointer(session, SessionSharedBuffer, &shared) ||
			!memory_readPointer(shared, SharedBegin, &begin) ||
			!memory_readU32(shared, SharedPosition, &size) || size > MatchRecordMaxBytes) {
		return false;
	}
	uint8_t *bytes = malloc((size_t)size + 1);
	if (!bytes) {
		return false;
	}
	if (!memory_read(begin, bytes, size) || !matchPrediction_isRecord(bytes, size)) {
		free(bytes);
		return false;
	}
	bytes[size] = 0;
	buffer_free(out);
	*out = (ByteBuffer){bytes, size, (size_t)size + 1};
	return true;
}

bool matchShout_add(uint8_t *match, const int side, const uint32_t code, const uint32_t tick) {
	unsigned players = 0;
	uint8_t *shout = buildShout(match, side, code, (int32_t)tick, &players);
	if (!shout) {
		return false;
	}
	match_addChange(match, shout, tick);
	return true;
}

bool matchShout_queue(const uint32_t code, const uint32_t tick, char *out, const size_t size) {
	MatchLive live = {0};
	if (!matchShout_readLive(&live)) {
		(void)snprintf(out, size, "error: no watched match is in progress");
		return false;
	}
	if (!live.paused) {
		(void)snprintf(out, size, "error: pause the match first");
		return false;
	}
	if (tick < live.runUntil + ShoutLeadTicks) {
		(void)snprintf(
			out,
			size,
			"error: too late: the match has reached %u:%02u",
			(unsigned)(live.runUntil / MatchTicksPerMinute),
			(unsigned)(live.runUntil / (MatchTicksPerMinute / 60) % 60)
		);
		return false;
	}
	int side = 0;
	unsigned players = 0;
	Queue queue = {buildShoutAt(code, tick, &side, &players, out, size), false};
	if (!queue.shout) {
		return false;
	}
	(void)freeze_run(queueShout, &queue);
	if (!queue.ok) {
		match_deleteChange(queue.shout);
		(void)snprintf(out, size, "error: cannot queue the shout; see the log");
		return false;
	}
	(void)snprintf(
		out,
		size,
		"ok: shout %u queued for the %s side (%u players) at %u:%02u",
		(unsigned)code,
		side ? "away" : "home",
		players,
		(unsigned)(tick / MatchTicksPerMinute),
		(unsigned)(tick / (MatchTicksPerMinute / 60) % 60)
	);
	log_message("%s", out);
	return true;
}

// The human side's shout for the players on the pitch at `tick`, marked for the recorder's hook;
// NULL with the reason in `out`. The session's own match won't do: it stays at the kick-off
// line-up, so after a substitution the shout would miss players and not be the one the search
// tried.
static uint8_t *buildShoutAt(
	const uint32_t code,
	const uint32_t tick,
	int *side,
	unsigned *players,
	char *out,
	const size_t size
) {
	game_initThread();
	uint8_t *match = NULL;
	MatchPrediction info = {0};
	uint64_t generation = 0;
	if (matchPause_copy(&match, &info, &generation) != MatchPauseOk) {
		(void)snprintf(out, size, "error: cannot replay the match; see the log");
		return NULL;
	}
	uint8_t *shout = NULL;
	*side = match_findHumanSide(match);
	freeze_hold();
	if (*side < 0) {
		(void)snprintf(out, size, "error: no single human side in this match");
	} else if (info.recordTick != (uint32_t)MatchNoTick && tick <= info.recordTick) {
		(void)snprintf(out, size, "error: a later change is already in the match");
	} else {
		match_run(match, (int32_t)tick);
		shout = buildShout(match, *side, code, ShoutTickMarker - (int32_t)tick, players);
		if (!shout) {
			(void)snprintf(out, size, "error: out of game memory");
		}
	}
	match_delete(match);
	freeze_release();
	return shout;
}

void matchShout_stamp(uint8_t *match) {
	uint8_t **start = (uint8_t **)memory_getPointer(match, MatchChanges);
	uint8_t **end = (uint8_t **)memory_getPointer(match, MatchChanges + (ptrdiff_t)sizeof start);
	int32_t applied = MatchNoTick;
	for (uint8_t **change = start; change && change < end; ++change) {
		if (!*change || !isQueuedShout(*change)) {
			continue;
		}
		applied = readI32(*change, ChangeTick);
		const int32_t wanted = ShoutTickMarker - readI32(*change, ShoutClock);
		const int32_t tick = wanted > applied ? wanted : applied;
		writeI32(*change, ChangeTick, tick);
		writeI32(*change, ShoutClock, tick);
		log_message(
			"shout: applied at tick %d, moved to tick %d%s",
			(int)applied,
			(int)tick,
			wanted >= applied ? "" : " (its tick had passed)"
		);
	}
	if (applied != MatchNoTick) {
		moveFutureChangesFirst(start, end, applied);
		uint8_t *client = findClient(findSession());
		if (client) {
			// As the session does once it has applied the viewer's own changes.
			writeI32(client, ClientApplyChanges, 0);
		}
	}
}

// The viewer takes the last change's tick as where the match now stands (sub_1412A9580), so a
// future change there pauses it; the engine applies every change whose tick is the clock wherever
// it sits in the list (GAME_MATCH__apply_due_tactic_changes). So changes after `applied` go first,
// each part keeping its order.
static void moveFutureChangesFirst(uint8_t **start, uint8_t **end, const int32_t applied) {
	uint8_t *past[ShoutMaxChanges];
	const size_t count = (size_t)(end - start);
	if (count > ShoutMaxChanges) {
		log_message("shout: %zu changes is too many to reorder; the viewer will pause", count);
		return;
	}
	size_t future = 0;
	size_t pastCount = 0;
	for (size_t i = 0; i < count; ++i) {
		if (start[i] && readI32(start[i], ChangeTick) > applied) {
			start[future++] = start[i];
		} else {
			past[pastCount++] = start[i];
		}
	}
	memcpy(start + future, past, pastCount * sizeof *past);
}

// Runs while the game's threads are paused.
static void queueShout(void *context) {
	Queue *queue = context;
	game_initThread();
	uint8_t *session = findSession();
	uint8_t *client = findClient(session);
	if (!client ||
			!(replaceQueuedShout(session, queue->shout) || pushChange(session, queue->shout))) {
		return;
	}
	// The game sets this only for changes made in its own UI; without it the shout waits for the next
	// stoppage, which can be minutes past its tick.
	writeI32(client, ClientApplyChanges, 1);
	queue->ok = true;
}

// The first session the manager holds, if it is a GAME_MATCH_SESSION with a viewer.
static uint8_t *findSession(void) {
	uint8_t *manager = NULL;
	uint8_t *first = NULL;
	uint8_t *last = NULL;
	uint8_t *session = NULL;
	uint8_t *vtable = NULL;
	if (!memory_readPointer(game_getAddress(RvaSessionManager), 0, &manager) ||
			!memory_readPointer(manager, SessionManagerSessions, &first) ||
			!memory_readPointer(manager, SessionManagerSessions + 8, &last) || first >= last ||
			!memory_readPointer(first, 0, &session) || !memory_readPointer(session, 0, &vtable) ||
			vtable != game_getAddress(RvaSessionVtable)) {
		return NULL;
	}
	return session;
}

// The session's first client (the viewer's); NULL if there is none.
static uint8_t *findClient(const uint8_t *session) {
	uint8_t *first = NULL;
	uint8_t *last = NULL;
	uint8_t *client = NULL;
	if (!session || !memory_readPointer(session, SessionClients, &first) ||
			!memory_readPointer(session, SessionClients + 8, &last) || first >= last ||
			!memory_readPointer(first, 0, &client)) {
		return NULL;
	}
	return client;
}

// The side's team shout `code` for the players on the pitch in `match`, with clock `clock`; NULL if
// the game is out of memory.
static uint8_t *buildShout(
	const uint8_t *match,
	const int side,
	const uint32_t code,
	const int32_t clock,
	unsigned *players
) {
	uint8_t *shout = ((GameNewFn)game_getFunction(RvaGameNew))(ShoutSize);
	if (!shout) {
		return NULL;
	}
	((ShoutCreateFn)game_getFunction(RvaShoutCreate))(shout);
	*players =
		fillEntries(shout, memory_getPointer(match, MatchTeamHome + 8 * (ptrdiff_t)side), code);
	writeI32(shout, ShoutTeamCode, (int32_t)code);
	writeI32(shout, ShoutClock, clock);
	shout[ChangeSide] = (uint8_t)side;
	return shout;
}

// As the UI's team shout: each player on the pitch gets the code, in the constructor's entries.
static unsigned fillEntries(uint8_t *shout, const uint8_t *team, const uint32_t code) {
	uint8_t **entry = (uint8_t **)memory_getPointer(shout, ShoutEntries);
	uint8_t **end = (uint8_t **)memory_getPointer(shout, ShoutEntries + 8);
	const int listed = team[TeamListedPlayers] <= INT8_MAX ? team[TeamListedPlayers] : 0;
	unsigned filled = 0;
	for (int i = 0; i < TeamPlayerSlots && i < listed && entry < end; ++i) {
		const uint8_t *player = memory_getPointer(team, TeamPlayers + 8 * (ptrdiff_t)i);
		if (!player || player[PlayerOnPitch] != 1) {
			continue;
		}
		writeI32(*entry, 0, readI32(player, PlayerUid));
		writeI32(*entry, 4, (int32_t)code);
		++entry;
		++filled;
	}
	return filled;
}

// Whether `change` is a shout the trainer queued and the recorder's hook hasn't stamped yet.
static bool isQueuedShout(const uint8_t *change) {
	if (change[ChangeType] != ChangeTypeShout) {
		return false;
	}
	const int32_t clock = readI32(change, ShoutClock);
	return clock <= ShoutTickMarker && clock >= ShoutTickMarker - ShoutMaxTick;
}

// Puts `shout` in place of one still waiting in the session's list, so a second Apply changes the
// choice rather than giving two shouts; false if none is waiting.
static bool replaceQueuedShout(uint8_t *session, uint8_t *shout) {
	uint8_t **end = (uint8_t **)memory_getPointer(session, SessionChanges + 8);
	for (uint8_t **change = (uint8_t **)memory_getPointer(session, SessionChanges); change < end;
		++change) {
		if (*change && isQueuedShout(*change)) {
			match_deleteChange(*change);
			*change = shout;
			return true;
		}
	}
	return false;
}

// Appends to the session's change list, growing it in the game's pool as its vectors do.
static bool pushChange(uint8_t *session, uint8_t *change) {
	uint8_t **list = (uint8_t **)(session + SessionChanges); // {start, end, capacity}
	if (list[1] < list[2]) {
		memcpy(list[1], &change, sizeof change);
		list[1] += sizeof change;
		return true;
	}
	uint8_t *pool = memory_getPointer(game_getAddress(RvaChangePool), 0);
	if (!pool) {
		return false;
	}
	const size_t used = (size_t)(list[1] - list[0]);
	const size_t capacity = used ? 2 * used : 4 * sizeof change;
	uint8_t *block = ((PoolAllocateFn)game_getFunction(RvaPoolAllocate))(pool, capacity);
	if (!block) {
		return false;
	}
	if (used) {
		memcpy(block, list[0], used);
	}
	memcpy(block + used, &change, sizeof change);
	if (list[0]) {
		((PoolFreeFn)game_getFunction(RvaPoolFree))(pool, list[0], (size_t)(list[2] - list[0]));
	}
	list[0] = block;
	list[1] = block + used + sizeof change;
	list[2] = block + capacity;
	return true;
}

static int32_t readI32(const uint8_t *base, const ptrdiff_t offset) {
	int32_t value = 0;
	memcpy(&value, base + offset, sizeof value);
	return value;
}

static void writeI32(uint8_t *base, const ptrdiff_t offset, const int32_t value) {
	memcpy(base + offset, &value, sizeof value);
}
