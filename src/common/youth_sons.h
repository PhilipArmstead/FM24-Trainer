// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

// Which newgens to make the manager's sons, here so it can be tested without the game.
#pragma once

#include "types/youth_sons.h"

#include <stddef.h>


size_t youthSons_count(const YouthCandidate *candidates, size_t count);

// Marks more candidates as sons until `wanted` are, or none is left to take: the best tier first,
// then those who share the manager's nationality, then in their stored order. Returns how many it
// marked; those have `son` without `taken`.
size_t youthSons_choose(YouthCandidate *candidates, size_t count, size_t wanted);
