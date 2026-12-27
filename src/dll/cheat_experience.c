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

// One pass: the players are found and the buffers allocated before the game is paused, as finding
// them takes long and its threads may hold the heap.
typedef struct Pass {
	PeopleIndex people;
	uint32_t clubs[HumanClubCapacity];
	size_t clubCount;
	Person *members; // the human clubs' players, sorted by ID (room for people.count)
	size_t memberCount;
	uint32_t *current; // those still there once the game was paused (room for memberCount)
	size_t currentCount;
	uint32_t *leavers; // room for trackedCount
	size_t resetCount;
} Pass;

// The players given the values, sorted; only the pass touches it, and passes run one at a time.
static uint32_t *tracked;
static size_t trackedCount;
static HANDLE stopEvent;
static HANDLE timer;

static bool runPass(Pass *pass, bool insist);
static void findMembers(Pass *pass);
static void applyPass(void *context);
static bool isAtHumanClub(const Pass *pass, const uint8_t *person);
static uint8_t *findPlayer(const uint8_t *person, uint32_t uniqueId);
static void setValues(uint8_t *player, int16_t points, uint8_t tier);
static bool isAmong(const uint32_t *ids, size_t count, uint32_t id);
static void stopTimer(void);
static DWORD WINAPI runTimer(LPVOID parameter);

size_t cheatExperience_enable(char *error, const size_t size) {
	stopTimer();
	Pass pass = {0};
	if (!runPass(&pass, true)) {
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
// game couldn't be paused or memory ran out (the list then stays as it was). Retries a busy game
// only if `insist`.
static bool runPass(Pass *pass, const bool insist) {
	if (!database_loadPeople(&pass->people)) {
		return false;
	}
	pass->members = malloc((pass->people.count + 1) * sizeof *pass->members);
	if (pass->members) {
		findMembers(pass);
	}
	pass->current = malloc((pass->memberCount + 1) * sizeof *pass->current);
	pass->leavers = malloc((trackedCount + 1) * sizeof *pass->leavers);
	const bool ok = pass->members && pass->current && pass->leavers &&
									(insist ? freeze_run : freeze_tryRun)(applyPass, pass) == FreezeOk;
	if (ok) {
		free(tracked);
		tracked = pass->current;
		trackedCount = pass->currentCount;
		pass->current = NULL;
		if (pass->resetCount) {
			log_message(
				"max match experience: %zu players left human clubs and were reset", pass->resetCount
			);
		}
	}
	free(pass->members);
	free(pass->current);
	free(pass->leavers);
	database_freePeople(&pass->people);
	return ok;
}

// Runs beside the game's threads, so applyPass checks what it finds.
static void findMembers(Pass *pass) {
	pass->clubCount = database_findHumanClubIds(pass->clubs, HumanClubCapacity);
	for (size_t i = 0; i < pass->people.count; ++i) {
		const Person *person = &pass->people.people[i];
		if (isAtHumanClub(pass, person->address) && database_findPlayerRecord(person->address)) {
			pass->members[pass->memberCount++] = *person;
		}
	}
}

// Runs while the game's threads are paused: no heap or log calls.
static void applyPass(void *context) {
	Pass *pass = context;
	for (size_t i = 0; i < pass->memberCount; ++i) {
		const Person *member = &pass->members[i];
		uint8_t *player =
			isAtHumanClub(pass, member->address) ? findPlayer(member->address, member->uniqueId) : NULL;
		if (player) {
			setValues(player, MatchExperienceHigh, AbilityCapTierHigh);
			pass->current[pass->currentCount++] = member->uniqueId;
		}
	}
	const size_t leaverCount = matchExperience_findLeavers(
		tracked, trackedCount, pass->current, pass->currentCount, pass->leavers
	);
	if (leaverCount) {
		// findMembers may have misread a changing game: make sure of the clubs before any reset.
		pass->clubCount = database_findHumanClubIds(pass->clubs, HumanClubCapacity);
	}
	for (size_t i = 0; i < leaverCount; ++i) {
		const uint8_t *person = database_findPerson(&pass->people, pass->leavers[i]);
		// A player no longer in the database (retired, deleted) has nothing to reset.
		uint8_t *player =
			person && !isAtHumanClub(pass, person) ? findPlayer(person, pass->leavers[i]) : NULL;
		if (player) {
			setValues(player, MatchExperienceLow, AbilityCapTierLow);
			++pass->resetCount;
		}
	}
}

static bool isAtHumanClub(const Pass *pass, const uint8_t *person) {
	const uint8_t *club = database_findPersonClub(person);
	uint32_t id = 0;
	return club && memory_readU32(club, ClubUniqueId, &id) &&
				 isAmong(pass->clubs, pass->clubCount, id);
}

// The player record of the person at an address read before the pause, or NULL if it no longer
// holds him.
static uint8_t *findPlayer(const uint8_t *person, const uint32_t uniqueId) {
	uint32_t id = 0;
	return memory_readU32(person, PersonUniqueId, &id) && id == uniqueId
					 ? database_findPlayerRecord(person)
					 : NULL;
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
			continue; // the pass would be for nothing
		}
		Pass pass = {0};
		(void)runPass(&pass, false);
	}
	return 0;
}
