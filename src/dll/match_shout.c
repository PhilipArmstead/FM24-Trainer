// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "dll/match_shout.h"

#include "dll/freeze.h"
#include "dll/game.h"
#include "dll/log.h"
#include "dll/memory.h"
#include "enums/game.h"
#include "enums/match.h"

#include <stdio.h>
#include <string.h>


typedef struct Queue {
	uint32_t code;
	uint32_t delay;
	char *out;
	size_t size;
	bool ok;
} Queue;

static void queueShout(void *context);
static void moveFutureChangesFirst(uint8_t **start, uint8_t **end, int32_t applied);
static uint8_t *findSession(void);
static int findHumanSide(const uint8_t *match);
static unsigned fillEntries(uint8_t *shout, const uint8_t *team, uint32_t code);
static bool pushChange(uint8_t *session, uint8_t *change);
static uint8_t *readPointer(const uint8_t *base, ptrdiff_t offset);
static int32_t readI32(const uint8_t *base, ptrdiff_t offset);
static void writeI32(uint8_t *base, ptrdiff_t offset, int32_t value);

bool matchShout_queue(const uint32_t code, const uint32_t delay, char *out, const size_t size) {
	Queue queue = {code, delay, out, size, false};
	(void)snprintf(out, size, "error: cannot pause the game; see the log");
	if (freeze_run(queueShout, &queue) != FreezeOk) {
		return false;
	}
	return queue.ok;
}

void matchShout_stamp(uint8_t *match) {
	uint8_t **start = (uint8_t **)readPointer(match, MatchChanges);
	uint8_t **end = (uint8_t **)readPointer(match, MatchChanges + (ptrdiff_t)sizeof start);
	int32_t applied = MatchNoTick;
	for (uint8_t **change = start; change && change < end; ++change) {
		if (!*change || (*change)[ChangeType] != ChangeTypeShout) {
			continue;
		}
		const int32_t clock = readI32(*change, ShoutClock);
		if (clock > ShoutDelayMarker || clock < ShoutDelayMarker - ShoutMaxDelay) {
			continue;
		}
		applied = readI32(*change, ChangeTick);
		const int32_t tick = applied + (ShoutDelayMarker - clock);
		writeI32(*change, ChangeTick, tick);
		writeI32(*change, ShoutClock, tick);
		log_message("shout: applied at tick %d, moved to tick %d", (int)applied, (int)tick);
	}
	if (applied != MatchNoTick) {
		moveFutureChangesFirst(start, end, applied);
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
	uint8_t *match = session ? readPointer(session, SessionMatch) : NULL;
	if (!match) {
		(void)snprintf(queue->out, queue->size, "error: no watched match is in progress");
		return;
	}
	const int side = findHumanSide(match);
	if (side < 0) {
		(void)snprintf(queue->out, queue->size, "error: no single human side in this match");
		return;
	}
	const uint8_t *team = readPointer(match, MatchTeamHome + 8 * (ptrdiff_t)side);
	uint8_t *shout = ((GameNewFn)game_getFunction(RvaGameNew))(ShoutSize);
	if (!shout) {
		(void)snprintf(queue->out, queue->size, "error: out of game memory");
		return;
	}
	((ShoutCreateFn)game_getFunction(RvaShoutCreate))(shout);
	const unsigned players = fillEntries(shout, team, queue->code);
	writeI32(shout, ShoutTeamCode, (int32_t)queue->code);
	writeI32(shout, ShoutClock, ShoutDelayMarker - (int32_t)queue->delay);
	shout[ChangeSide] = (uint8_t)side;
	if (!pushChange(session, shout)) {
		MatchDeleteFn destroy = NULL; // the change's deleting destructor, vtable slot 0
		memcpy(&destroy, readPointer(shout, 0), sizeof destroy);
		destroy(shout, 1);
		(void)snprintf(queue->out, queue->size, "error: out of game memory");
		return;
	}
	queue->ok = true;
	(void)snprintf(
		queue->out,
		queue->size,
		"ok: shout %u queued for the %s side (%u players); it applies %u ticks after the session's "
		"next stop",
		(unsigned)queue->code,
		side ? "away" : "home",
		players,
		(unsigned)queue->delay
	);
	log_message("%s", queue->out);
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

// 0 or 1 if exactly that side has a human in control, else -1.
static int findHumanSide(const uint8_t *match) {
	bool human[2] = {false, false};
	for (int side = 0; side < 2; ++side) {
		const uint8_t *team = readPointer(match, MatchTeamHome + 8 * (ptrdiff_t)side);
		const uint8_t *manager = team ? readPointer(team, TeamManager) : NULL;
		human[side] = manager && (readI32(manager, ManagerFlags) & ManagerHumanInControl) != 0;
	}
	return human[0] == human[1] ? -1 : human[1];
}

// As the UI's team shout: each player on the pitch gets the code, in the constructor's entries.
static unsigned fillEntries(uint8_t *shout, const uint8_t *team, const uint32_t code) {
	uint8_t **entry = (uint8_t **)readPointer(shout, ShoutEntries);
	uint8_t **end = (uint8_t **)readPointer(shout, ShoutEntries + 8);
	const int listed = team[TeamListedPlayers] <= INT8_MAX ? team[TeamListedPlayers] : 0;
	unsigned filled = 0;
	for (int i = 0; i < TeamPlayerSlots && i < listed && entry < end; ++i) {
		const uint8_t *player = readPointer(team, TeamPlayers + 8 * (ptrdiff_t)i);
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

// Appends to the session's change list, growing it in the game's pool as its vectors do.
static bool pushChange(uint8_t *session, uint8_t *change) {
	uint8_t **list = (uint8_t **)(session + SessionChanges); // {start, end, capacity}
	if (list[1] < list[2]) {
		memcpy(list[1], &change, sizeof change);
		list[1] += sizeof change;
		return true;
	}
	uint8_t *pool = readPointer(game_getAddress(RvaChangePool), 0);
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

static uint8_t *readPointer(const uint8_t *base, const ptrdiff_t offset) {
	uint8_t *pointer = NULL;
	memcpy(&pointer, base + offset, sizeof pointer);
	return pointer;
}

static int32_t readI32(const uint8_t *base, const ptrdiff_t offset) {
	int32_t value = 0;
	memcpy(&value, base + offset, sizeof value);
	return value;
}

static void writeI32(uint8_t *base, const ptrdiff_t offset, const int32_t value) {
	memcpy(base + offset, &value, sizeof value);
}
