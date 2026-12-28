// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "dll/database.h"

#include "dll/game.h"
#include "dll/memory.h"
#include "enums/database.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>


static uint8_t *findCompleteObject(const uint8_t *object, char *name, size_t size);
static uint8_t *findHumanPerson(uint8_t **team);
static uint8_t *findNextHuman(uint8_t ***entry, uint8_t **end, uint8_t **team);
static bool readString(const uint8_t *object, char *out, size_t size);
static bool readPersonString(const uint8_t *person, ptrdiff_t offset, char *out, size_t size);
static bool readPeopleRange(uint8_t ***start, uint8_t ***end);
static int comparePeople(const void *a, const void *b);

bool database_loadPeople(PeopleIndex *index) {
	*index = (PeopleIndex){0};
	uint8_t **start = NULL;
	uint8_t **end = NULL;
	if (!readPeopleRange(&start, &end)) {
		return false;
	}
	const size_t listed = (size_t)(end - start);
	uint8_t **addresses = malloc(listed * sizeof *addresses);
	index->people = malloc(listed * sizeof(Person));
	if (!addresses || !index->people || !memory_read(start, addresses, listed * sizeof *addresses)) {
		free(addresses);
		database_freePeople(index);
		return false;
	}
	for (size_t i = 0; i < listed; ++i) {
		uint32_t uniqueId = 0;
		if (memory_readU32(addresses[i], PersonUniqueId, &uniqueId)) {
			index->people[index->count++] = (Person){uniqueId, addresses[i]};
		}
	}
	free(addresses);
	qsort(index->people, index->count, sizeof(Person), comparePeople);
	return true;
}

void database_freePeople(PeopleIndex *index) {
	free(index->people);
	*index = (PeopleIndex){0};
}

uint8_t *database_findPerson(const PeopleIndex *index, const uint32_t uniqueId) {
	const Person key = {uniqueId, NULL};
	const Person *found =
		index->count ? bsearch(&key, index->people, index->count, sizeof(Person), comparePeople) : NULL;
	return found ? found->address : NULL;
}

uint8_t *database_findHumanManager(uint8_t **team) {
	const uint8_t *person = findHumanPerson(team);
	return person ? findCompleteObject(person, NULL, 0) : NULL;
}

uint8_t *database_findHumanPerson(void) {
	uint8_t *team = NULL;
	return findHumanPerson(&team);
}

uint8_t *database_findPlayerRecord(const uint8_t *person) {
	static const char *const playerClasses[] = {
		".?AVACTUAL_PLAYER@db@@",
		".?AVACTUAL_PLAYER_AND_NON_PLAYER@db@@",
	};
	char name[DatabaseClassNameLength] = "";
	uint8_t *object = findCompleteObject(person, name, sizeof name);
	for (size_t i = 0; object && i < sizeof playerClasses / sizeof playerClasses[0]; ++i) {
		if (strcmp(name, playerClasses[i]) == 0) {
			return object;
		}
	}
	return NULL;
}

size_t database_findHumanClubIds(uint32_t *ids, const size_t capacity) {
	uint8_t **entry = NULL;
	uint8_t **end = NULL;
	if (!readPeopleRange(&entry, &end)) {
		return 0;
	}
	size_t count = 0;
	uint8_t *team = NULL;
	while (count < capacity && findNextHuman(&entry, end, &team)) {
		uint8_t *club = NULL;
		uint32_t id = 0;
		if (memory_readPointer(team, TeamClub, &club) && memory_readU32(club, ClubUniqueId, &id)) {
			ids[count++] = id;
		}
	}
	return count;
}

size_t database_findHumanTeams(uint8_t **teams, const size_t capacity) {
	uint8_t **entry = NULL;
	uint8_t **end = NULL;
	if (!readPeopleRange(&entry, &end)) {
		return 0;
	}
	size_t count = 0;
	while (count < capacity && findNextHuman(&entry, end, &teams[count])) {
		++count;
	}
	return count;
}

bool database_getClubName(const uint8_t *club, char *out, const size_t size) {
	uint8_t *string = NULL;
	return memory_readPointer(club, ClubName, &string) && readString(string, out, size);
}

bool database_getNationName(const uint8_t *nation, char *out, const size_t size) {
	uint8_t *string = NULL;
	return memory_readPointer(nation, NationName, &string) && readString(string, out, size);
}

uint8_t *database_findPersonClub(const uint8_t *person) {
	uint8_t *contract = NULL;
	uint8_t *team = NULL;
	uint8_t *club = NULL;
	return memory_readPointer(person, PersonContract, &contract) &&
						 memory_readPointer(contract, ContractTeam, &team) &&
						 memory_readPointer(team, TeamClub, &club)
					 ? club
					 : NULL;
}

bool database_getPersonName(const uint8_t *person, char *out, const size_t size) {
	char forename[DatabaseNameLength + 1] = "";
	char surname[DatabaseNameLength + 1] = "";
	const bool ok = readPersonString(person, PersonForename, forename, sizeof forename) &&
									readPersonString(person, PersonSurname, surname, sizeof surname);
	const int written = snprintf(out, size, "%s %s", forename, surname);
	return ok && written > 0 && (size_t)written < size;
}

bool database_getShortName(const uint8_t *person, char *out, const size_t size) {
	char forename[DatabaseNameLength + 1] = "";
	char surname[DatabaseNameLength + 1] = "";
	if (readPersonString(person, PersonCommonName, out, size)) {
		return true;
	}
	if (!readPersonString(person, PersonForename, forename, sizeof forename) ||
			!readPersonString(person, PersonSurname, surname, sizeof surname)) {
		return false;
	}
	size_t initial = 1;
	while ((forename[initial] & 0xC0) == 0x80) { // the rest of a UTF-8 character
		++initial;
	}
	const int written = snprintf(out, size, "%.*s. %s", (int)initial, forename, surname);
	return written > 0 && (size_t)written < size;
}

// The first human manager (db::HUMAN_NON_PLAYER) with a team: his person, and the team in `team`.
// A save may hold another human with no contract.
static uint8_t *findHumanPerson(uint8_t **team) {
	uint8_t **entry = NULL;
	uint8_t **end = NULL;
	// Single-player saves have exactly one employed human manager.
	return readPeopleRange(&entry, &end) ? findNextHuman(&entry, end, team) : NULL;
}

// The next employed human manager in the people list from `*entry` on (his person, and his team in
// `team`), moving `*entry` past him; NULL when there is none.
static uint8_t *findNextHuman(uint8_t ***entry, uint8_t **end, uint8_t **team) {
	const uintptr_t humanVtable = (uintptr_t)game_getAddress(RvaHumanNonPlayerVtable);
	while (*entry < end) {
		uint8_t *person = NULL;
		uint8_t *vtable = NULL;
		uint8_t *contract = NULL;
		const bool found = memory_readPointer(*entry, 0, &person) &&
											 memory_readPointer(person, 0, &vtable) && (uintptr_t)vtable == humanVtable &&
											 memory_readPointer(person, PersonContract, &contract) &&
											 memory_readPointer(contract, ContractTeam, team);
		++*entry;
		if (found) {
			return person;
		}
	}
	return NULL;
}

// The complete object `object` is a subobject of, found through its RTTI, or NULL; its class's
// decorated name goes to `name` if given.
static uint8_t *findCompleteObject(const uint8_t *object, char *name, const size_t size) {
	// MSVC RTTI: vtable[-1] is the complete object locator: u32 signature (1 on x64), u32 offset of
	// this subobject in the complete object, u32 constructor displacement offset, u32 RVA of the
	// class's type descriptor, whose decorated name starts at +0x10.
	uint8_t *vtable = NULL;
	uint8_t *locator = NULL;
	uint32_t header[4] = {0};
	if (!memory_readPointer(object, 0, &vtable) || !memory_readPointer(vtable, -8, &locator) ||
			!memory_read(locator, header, sizeof header) || header[0] != RttiLocatorSignature ||
			(name && !memory_read(
								 (uint8_t *)game_getAddress(header[3]) + RttiTypeDescriptorName, name, size - 1
							 ))) {
		return NULL;
	}
	return (uint8_t *)object - header[1];
}

// A game string object: u32 byte length followed by UTF-8 bytes.
static bool readString(const uint8_t *object, char *out, const size_t size) {
	uint32_t length = 0;
	if (!memory_readU32(object, 0, &length) || length == 0 || length > DatabaseNameLength ||
			length >= size) {
		return false;
	}
	if (!memory_read(object + sizeof length, out, length)) {
		return false;
	}
	out[length] = 0;
	return true;
}

// Person names are doubly indirect: person+offset -> name object -> string object.
static bool
readPersonString(const uint8_t *person, const ptrdiff_t offset, char *out, const size_t size) {
	uint8_t *nameObject = NULL;
	uint8_t *string = NULL;
	return memory_readPointer(person, offset, &nameObject) &&
				 memory_readPointer(nameObject, 0, &string) && readString(string, out, size);
}

// The people list: [fm.exe + RvaPeopleList] + PeopleListHolder -> {start, end} of an array of
// person pointers.
static bool readPeopleRange(uint8_t ***start, uint8_t ***end) {
	uint8_t *holder = NULL;
	uint8_t *list = NULL;
	if (!memory_readPointer(game_getAddress(RvaPeopleList), 0, &holder) ||
			!memory_readPointer(holder, PeopleListHolder, &list) ||
			!memory_readPointer(list, 0, (uint8_t **)start) ||
			!memory_readPointer(list, sizeof(void *), (uint8_t **)end)) {
		return false;
	}
	return *end > *start;
}

static int comparePeople(const void *a, const void *b) {
	const uint32_t left = ((const Person *)a)->uniqueId;
	const uint32_t right = ((const Person *)b)->uniqueId;
	return (left > right) - (left < right);
}
