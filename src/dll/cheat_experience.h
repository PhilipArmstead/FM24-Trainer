// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

// Max match experience: while it is on, every player at a club a human manages has match
// experience 150 (this period's and last period's points) and ability cap tier 5, rewritten every
// 5 seconds the game can be paused. Players who leave those clubs get 1 for all three and are
// forgotten. Turning it off leaves the values as they are.
#pragma once

#include <stddef.h>


// Runs the first pass now (pausing the game's threads) and starts the 5-second timer; returns the
// number of players, or 0 after writing why to `error`.
size_t cheatExperience_enable(char *error, size_t size);

// Stops the timer and forgets the players.
void cheatExperience_disable(void);
