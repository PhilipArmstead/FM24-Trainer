// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

// The match predictor's checks and wording, here so they can be tested without the game.
#pragma once

#include "types/match.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>


// True if `bytes` look like serialised match bytes of an acceptable size.
bool matchPrediction_isRecord(const uint8_t *bytes, size_t size);

// The job's result line for a prediction, e.g. "ok: predicted ending 1-2 (you: away) ...".
void matchPrediction_formatResult(const MatchPrediction *prediction, char *out, size_t size);
