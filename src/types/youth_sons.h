// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "enums/youth_sons.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>


// A stored newgen, as far as choosing sons goes.
typedef struct YouthCandidate {
	uint8_t tier; // 1 is the best
	bool foreign; // another nationality than the manager's
	bool taken;   // already someone's son or brother, the manager's included
	bool son;     // the manager's son
} YouthCandidate;

typedef struct YouthSonsResult {
	YouthSonsOutcome outcome;
	size_t players; // in the intake
	size_t before;  // sons among them already
	size_t added;
} YouthSonsResult;
