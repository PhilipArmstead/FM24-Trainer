// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

// Makes players of the human manager's next youth intake their sons. From preview day to intake day
// the game stores each of them as a newgen template; this fills in the "father" of some, as the
// game's own 1 in 10,000 roll does, and the game makes them sons itself on intake day. A son takes
// the manager's surname and nationalities. It patches no code, and only reloading undoes it.
// Knowledge base: "FM24 Youth Intake — Reverse Engineering Notes".
#pragma once

#include "types/youth_sons.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>


// Tops the intake up to `wanted` sons (pausing the game's threads). Returns false, with why in
// `error`, if nothing could be done.
bool cheatSons_make(size_t wanted, YouthSonsResult *result, char *error, size_t size);

// The work itself, on the regeneration manager, the club and its manager's person.
void cheatSons_apply(
	const uint8_t *regeneration,
	const uint8_t *club,
	const uint8_t *father,
	size_t wanted,
	YouthSonsResult *result
);
