// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "dll/cheat_experience.h"

#include "common/match_experience.h"
#include "dll/database.h"
#include "dll/freeze.h"
#include "dll/log.h"
#include "dll/memory.h"
#include "enums/game.h"
#include "enums/match_experience.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>


enum {
	HumanClubCapacity = 16,
};

// One pass: the buffers are allocated before the game is paused, as its threads may hold the heap.
typedef struct Pass {
	PeopleIndex people;
	uint32_t *current; // the human clubs' players found, sorted (room for people.count)
	size_t currentCount;
	uint32_t *leavers; // room for trackedCount
	size_t leaverCount;
	size_t clubCount;
} Pass;

// The players given the values, sorted; only the pass touches it, and passes run one at a time.
static uint32_t *tracked;
static size_t trackedCount;
static HANDLE stopEvent;
static HANDLE timer;

static bool runPass(Pass *pass);
static void applyPass(void *context);
static void setValues(uint8_t *player, int16_t points, uint8_t tier);
static bool isAmong(const uint32_t *ids, size_t count, uint32_t id);
static int comparePeople(const void *a, const void *b);
static void stopTimer(void);
static DWORD WINAPI runTimer(LPVOID parameter);

size_t cheatExperience_enable(char *error, const size_t size) {
	stopTimer();
	Pass pass = {0};
	if (!runPass(&pass)) {
		(void)snprintf(
			error, size, "cannot read or pause the game; load a save, keep it idle and try again"
		);
		return 0;
	}
	if (pass.clubCount == 0 || trackedCount == 0) {
		(void)snprintf(error, size, "cannot find a club with a human manager; is a save loaded?");
		return 0;
	}
	stopEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
	timer = stopEvent ? CreateThread(NULL, 0, runTimer, NULL, 0, NULL) : NULL;
	if (!timer) {
		log_message("max match experience: cannot start the timer (Windows error %lu)", GetLastError());
		stopTimer();
		(void)snprintf(error, size, "cannot start the timer; see the log");
		return 0;
	}
	log_message("max match experience on for %zu players", trackedCount);
	return trackedCount;
}

void cheatExperience_disable(void) {
	stopTimer();
	free(tracked);
	tracked = NULL;
	trackedCount = 0;
	log_message("max match experience off");
}

// Gives the human clubs' players the values and resets the players who have left; false if the
// game couldn't be paused or memory ran out (the list then stays as it was).
static bool runPass(Pass *pass) {
	if (!database_loadPeople(&pass->people)) {
		return false;
	}
	pass->current = malloc((pass->people.count + 1) * sizeof *pass->current);
	pass->leavers = malloc((trackedCount + 1) * sizeof *pass->leavers);
	const bool ok = pass->current && pass->leavers && freeze_run(applyPass, pass) == FreezeOk;
	if (ok) {
		free(tracked);
		tracked = pass->current;
		trackedCount = pass->currentCount;
		pass->current = NULL;
		if (pass->leaverCount) {
			log_message(
				"max match experience: %zu players left human clubs and were reset", pass->leaverCount
			);
		}
	}
	free(pass->current);
	free(pass->leavers);
	database_freePeople(&pass->people);
	return ok;
}

// Runs while the game's threads are paused: no heap or log calls.
static void applyPass(void *context) {
	Pass *pass = context;
	uint32_t clubs[HumanClubCapacity];
	pass->clubCount = database_findHumanClubIds(clubs, HumanClubCapacity);
	for (size_t i = 0; i < pass->people.count; ++i) {
		const uint8_t *person = pass->people.people[i].address;
		const uint8_t *club = database_findPersonClub(person);
		uint32_t clubId = 0;
		uint8_t *player = NULL;
		if (club && memory_readU32(club, ClubUniqueId, &clubId) &&
				isAmong(clubs, pass->clubCount, clubId) && (player = database_findPlayerRecord(person))) {
			setValues(player, MatchExperienceHigh, AbilityCapTierHigh);
			pass->current[pass->currentCount++] = pass->people.people[i].uniqueId;
		}
	}
	pass->leaverCount = matchExperience_findLeavers(
		tracked, trackedCount, pass->current, pass->currentCount, pass->leavers
	);
	for (size_t i = 0; i < pass->leaverCount; ++i) {
		const Person key = {pass->leavers[i], NULL};
		const Person *found =
			bsearch(&key, pass->people.people, pass->people.count, sizeof key, comparePeople);
		// A player no longer in the database (retired, deleted) has nothing to reset.
		uint8_t *player = found ? database_findPlayerRecord(found->address) : NULL;
		if (player) {
			setValues(player, MatchExperienceLow, AbilityCapTierLow);
		}
	}
}

static void setValues(uint8_t *player, const int16_t points, const uint8_t tier) {
	memcpy(player + PlayerMatchPoints, &points, sizeof points);
	memcpy(player + PlayerLastMatchPoints, &points, sizeof points);
	player[PlayerAbilityCapTier] = tier;
}

static bool isAmong(const uint32_t *ids, const size_t count, const uint32_t id) {
	for (size_t i = 0; i < count; ++i) {
		if (ids[i] == id) {
			return true;
		}
	}
	return false;
}

static int comparePeople(const void *a, const void *b) {
	const uint32_t left = ((const Person *)a)->uniqueId;
	const uint32_t right = ((const Person *)b)->uniqueId;
	return (left > right) - (left < right);
}

static void stopTimer(void) {
	if (timer) {
		SetEvent(stopEvent);
		WaitForSingleObject(timer, INFINITE);
		CloseHandle(timer);
		timer = NULL;
	}
	if (stopEvent) {
		CloseHandle(stopEvent);
		stopEvent = NULL;
	}
}

// shortcut: a pass that can't pause the game (it is processing) is skipped silently; log the
// streaks if a missed pass ever needs explaining.
static DWORD WINAPI runTimer(LPVOID parameter) {
	(void)parameter;
	while (WaitForSingleObject(stopEvent, MatchExperienceIntervalMs) == WAIT_TIMEOUT) {
		if (freeze_isBusy()) {
			continue; // waiting to freeze would stall every replay thread of a running search
		}
		Pass pass = {0};
		(void)runPass(&pass);
	}
	return 0;
}
