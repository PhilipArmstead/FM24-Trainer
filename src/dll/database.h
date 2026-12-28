// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

// Read access to the game's database objects (people, contracts, teams); offsets are in
// enums/game.h. All reads are fault-tolerant (see memory.h).
#pragma once

#include "types/database.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>


bool database_loadPeople(PeopleIndex *index);
void database_freePeople(PeopleIndex *index);
uint8_t *database_findPerson(const PeopleIndex *index, uint32_t uniqueId);

// The first human manager's complete object (the evaluator of training talks takes it), and his
// team in `team`; NULL if there is none.
uint8_t *database_findHumanManager(uint8_t **team);

// The same manager as the person in the people list (the game's references point at it).
uint8_t *database_findHumanPerson(void);

// The player record (db::ACTUAL_PLAYER or db::ACTUAL_PLAYER_AND_NON_PLAYER) that `person` is part
// of, found through the object's RTTI, or NULL if the person is not a player.
uint8_t *database_findPlayerRecord(const uint8_t *person);

// The unique IDs of the clubs every employed human manager works for (at most `capacity`); the
// count.
size_t database_findHumanClubIds(uint32_t *ids, size_t capacity);

// The teams every employed human manager is under contract with (at most `capacity`), in the
// people list's order; the count.
size_t database_findHumanTeams(uint8_t **teams, size_t capacity);

// The club's name; returns false if it cannot be read.
bool database_getClubName(const uint8_t *club, char *out, size_t size);

// The nation's name; returns false if it cannot be read.
bool database_getNationName(const uint8_t *nation, char *out, size_t size);

// The club `person` is under contract with (contract -> team -> club), or NULL.
uint8_t *database_findPersonClub(const uint8_t *person);

// "Forename Surname"; returns false if the names cannot be read.
bool database_getPersonName(const uint8_t *person, char *out, size_t size);

// The name match screens show: the common name if the person has one, else "F. Surname"; returns
// false if it cannot be read.
bool database_getShortName(const uint8_t *person, char *out, size_t size);
