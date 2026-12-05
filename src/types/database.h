// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <stddef.h>
#include <stdint.h>


typedef struct Person {
	uint32_t uniqueId;
	uint8_t *address;
} Person;

// Every person in the database, sorted by unique ID.
typedef struct PeopleIndex {
	Person *people;
	size_t count;
} PeopleIndex;
