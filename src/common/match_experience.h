// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

// The bookkeeping of the max match experience cheat, here so it can be tested without the game.
#pragma once

#include <stddef.h>
#include <stdint.h>


// The unique IDs in `tracked` that are not in `current` (both sorted ascending), written to
// `leavers` (room for `trackedCount`) in order; the count.
size_t matchExperience_findLeavers(
	const uint32_t *tracked,
	size_t trackedCount,
	const uint32_t *current,
	size_t currentCount,
	uint32_t *leavers
);
