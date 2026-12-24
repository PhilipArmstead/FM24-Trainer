// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

// A future's statistics and notable events as text, here so it can be tested without the game.
#pragma once

#include "types/buffer.h"
#include "types/match.h"

#include <stdbool.h>


// Appends a line per statistic, then per event: "\t<home>\t<middle>\t<away>\n", e.g.
// "\t5\tShots\t20" and "\tInjured: P. Johnson\t28'\t". `halfTime` says the future ends there.
// Returns false if memory runs out.
bool matchDetails_append(
	const MatchDetails *details,
	const MatchPrediction *ending,
	bool halfTime,
	const MatchNames *names,
	ByteBuffer *out
);
