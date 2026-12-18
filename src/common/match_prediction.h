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

// True if two replays reached the same ending by the same path (clock and random state included).
bool matchPrediction_isSameEnding(const MatchPrediction *a, const MatchPrediction *b);

// The mid-match check's part of the line, e.g. "; mid-match check from 54:48: 7 of 7 copies agree".
void matchPrediction_formatCheck(const MatchCheck *check, char *out, size_t size);
