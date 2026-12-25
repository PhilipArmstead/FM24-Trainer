// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "dll/cheat_sons.h"

#include "common/youth_sons.h"
#include "dll/database.h"
#include "dll/freeze.h"
#include "dll/game.h"
#include "dll/log.h"
#include "dll/memory.h"
#include "enums/game.h"

#include <stdio.h>
#include <string.h>


typedef struct SonsRequest {
	const uint8_t *club;
	const uint8_t *father;
	size_t wanted;
	YouthSonsResult result;
} SonsRequest;

static bool isFirstTeamManager(const uint8_t *club, const uint8_t *manager);
static void applyFrozen(void *context);
static bool findIntake(const uint8_t *regeneration, const uint8_t *club, uint8_t *range[2]);
static bool readSecondNation(const uint8_t *person, uint8_t **nation);

bool cheatSons_make(const size_t wanted, YouthSonsResult *result, char *error, const size_t size) {
	uint8_t *team = NULL;
	uint8_t *club = NULL;
	const uint8_t *manager = database_findHumanManager(&team);
	SonsRequest request = {.father = database_findHumanPerson(), .wanted = wanted};
	if (!manager || !request.father || !memory_readPointer(team, TeamClub, &club)) {
		(void)snprintf(error, size, "cannot find a club with a human manager; is a save loaded?");
		return false;
	}
	request.club = club;
	if (!isFirstTeamManager(club, manager)) {
		(void)snprintf(error, size, "only the first team's manager can have sons in the intake");
		return false;
	}
	if (freeze_run(applyFrozen, &request) == FreezeNotPaused) {
		(void)snprintf(error, size, "cannot pause the game; keep it idle and try again");
		return false;
	}
	*result = request.result;
	switch (result->outcome) {
		case YouthSonsOk:
			log_message(
				"sons: %zu wanted, %zu before, %zu added, %zu players",
				wanted,
				result->before,
				result->added,
				result->players
			);
			return true;
		case YouthSonsNoIntake:
			(void)snprintf(
				error, size, "no intake is stored yet; do this between preview day and intake day"
			);
			return false;
		case YouthSonsUnreadable: break;
	}
	(void)snprintf(error, size, "cannot read the stored intake; nothing was changed");
	return false;
}

void cheatSons_apply(
	const uint8_t *regeneration,
	const uint8_t *club,
	const uint8_t *father,
	const size_t wanted,
	YouthSonsResult *result
) {
	*result = (YouthSonsResult){.outcome = YouthSonsNoIntake};
	uint8_t *range[2] = {NULL, NULL};
	if (!findIntake(regeneration, club, range) || range[0] == range[1]) {
		return;
	}
	result->outcome = YouthSonsUnreadable;
	uint8_t *surname = NULL;
	uint8_t *nation = NULL;
	uint8_t *secondNation = NULL;
	uint8_t templates[YouthSonsCapacity][TemplateSize];
	const size_t bytes = (uintptr_t)range[1] - (uintptr_t)range[0];
	if (range[1] < range[0] || bytes > sizeof templates || bytes % TemplateSize ||
			!memory_read(range[0], templates, bytes) ||
			!memory_readPointer(father, PersonSurname, &surname) ||
			!memory_readPointer(father, PersonNation, &nation) ||
			!readSecondNation(father, &secondNation)) {
		return;
	}
	const size_t count = bytes / TemplateSize;
	YouthCandidate candidates[YouthSonsCapacity];
	for (size_t i = 0; i < count; ++i) {
		const uint8_t *owner = NULL;
		const uint8_t *itsNation = NULL;
		const uint8_t *itsFather = NULL;
		const uint8_t *brothers[2] = {NULL, NULL};
		memcpy(&owner, templates[i] + TemplateClub, sizeof owner);
		memcpy(&itsNation, templates[i] + TemplateNation, sizeof itsNation);
		memcpy(&itsFather, templates[i] + TemplateFather, sizeof itsFather);
		memcpy(brothers, templates[i] + TemplateBrothers, sizeof brothers);
		if (owner != club) {
			return;
		}
		candidates[i] = (YouthCandidate){
			.tier = templates[i][TemplateType],
			.foreign = itsNation != nation,
			.taken = itsFather || brothers[0] != brothers[1],
			.son = itsFather == father,
		};
	}
	result->players = count;
	result->before = youthSons_count(candidates, count);
	result->added = youthSons_choose(candidates, count, wanted);
	for (size_t i = 0; i < count; ++i) {
		if (candidates[i].son && !candidates[i].taken) {
			uint8_t *stored = range[0] + i * TemplateSize;
			memcpy(stored + TemplateSurname, &surname, sizeof surname);
			memcpy(stored + TemplateNation, &nation, sizeof nation);
			memcpy(stored + TemplateSecondNation, &secondNation, sizeof secondNation);
			memcpy(stored + TemplateFather, &father, sizeof father);
		}
	}
	result->outcome = YouthSonsOk;
}

// The game takes the father of a newgen from the manager of the club's first team.
static bool isFirstTeamManager(const uint8_t *club, const uint8_t *manager) {
	uint8_t *teams = NULL;
	uint8_t *first = NULL;
	uint8_t *holder = NULL;
	return memory_readPointer(club, ClubTeams, &teams) && memory_readPointer(teams, 0, &first) &&
				 memory_readPointer(first, TeamManagerObject, &holder) && holder == manager;
}

static void applyFrozen(void *context) {
	SonsRequest *request = context;
	uint8_t *regeneration = NULL;
	if (!memory_readPointer(game_getAddress(RvaRegenerationManager), 0, &regeneration)) {
		request->result.outcome = YouthSonsUnreadable;
		return;
	}
	cheatSons_apply(regeneration, request->club, request->father, request->wanted, &request->result);
}

// The club's stored newgens, in the manager's map from club index to vector of templates; false if
// it has none.
static bool findIntake(const uint8_t *regeneration, const uint8_t *club, uint8_t *range[2]) {
	uint8_t *head = NULL;
	uint8_t *node = NULL;
	int32_t index = 0;
	if (!memory_read(club + ClubIndex, &index, sizeof index) ||
			!memory_readPointer(regeneration, RegenIntakes, &head) ||
			!memory_readPointer(head, MapNodeParent, &node)) {
		return false;
	}
	for (int depth = 0; depth < YouthSonsTreeDepth; ++depth) {
		uint8_t isNil = 1;
		int32_t key = 0;
		if (!memory_read(node + MapNodeIsNil, &isNil, sizeof isNil) || isNil ||
				!memory_read(node + MapNodeKey, &key, sizeof key)) {
			return false;
		}
		if (key == index) {
			return memory_read(node + IntakeTemplates, range, 2 * sizeof *range);
		}
		if (!memory_readPointer(node, key < index ? MapNodeRight : MapNodeLeft, &node)) {
			return false;
		}
	}
	return false;
}

// As the game's template filler: from the person's first relationship that gives a nationality,
// NULL if there is none. Returns false if it can't be read.
static bool readSecondNation(const uint8_t *person, uint8_t **nation) {
	*nation = NULL;
	uint8_t *list = NULL;
	uint8_t *range[2] = {NULL, NULL};
	if (!memory_read(person + PersonRelationships, &list, sizeof list)) {
		return false;
	}
	if (!list) {
		return true;
	}
	if (!memory_read(list, range, sizeof range)) {
		return false;
	}
	for (const uint8_t *at = range[0]; at < range[1]; at += RelationshipSize) {
		uint8_t entry[RelationshipSize];
		if (!memory_read(at, entry, sizeof entry)) {
			return false;
		}
		if (entry[RelationshipCategory] == RelationshipNationality) {
			uint8_t *object = NULL;
			memcpy(&object, entry, sizeof object);
			if (entry[RelationshipKind] == RelationshipWithNation) {
				*nation = object;
			} else if (entry[RelationshipKind] == RelationshipWithPlace && object) {
				return memory_read(object + PlaceNation, nation, sizeof *nation);
			}
			return true;
		}
	}
	return true;
}
