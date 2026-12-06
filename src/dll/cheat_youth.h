// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

// The perfect youth intake: while it is on, every club a human manages gets the most templates the
// game allows, every one of them the best quality tier, PA 170-200 with the best CA for it, the
// best personality and hidden attributes, the late developer mark, every attribute's best
// archetype multiplier, and a
// 5-star preview graded A. Other clubs' intakes are unchanged. The count and the types are fixed on
// preview day, so it must be on by then. It stays on until it is turned off or the game exits.
#pragma once

#include <stdbool.h>
#include <stddef.h>


// Patches the game (pausing its threads) for the clubs human managers hold now; returns the number
// of clubs, or 0 after logging why and writing it to `error`.
size_t cheatYouth_enable(char *error, size_t size);

// Puts the game's code back; false after logging why and writing it to `error`.
bool cheatYouth_disable(char *error, size_t size);
