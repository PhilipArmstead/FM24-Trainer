// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

// The shout search: from the match paused at its latest change, each of the eight team shouts at
// each later time (coarse to fine), played to the end on parallel threads. Every future is
// kept, so a poll can list those meeting any goals. A search from the first half tries only times
// before half-time and plays only to half-time, as the team talk there changes the rest. While the
// team talk before kick-off or at half-time is due, it tries every whole-team talk the game offers
// instead, played to half-time or to the end. A change
// applied after the search starts makes them stale. Job thread only.
#pragma once

#include "types/buffer.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>


// Starts a search while the match is paused; the outcome line goes to `out`.
bool matchSearch_start(char *out, size_t size);

// The search's state as a line ("ok: searching ...", "ok: done ...", "ok: stale ...", "ok: stopped
// ...", "ok: too late ...", "ok: no search yet") in `out`, and its list (lines of
// matchSearch_formatFuture, the no-shout or no-talk row first, then the best futures meeting
// `goals` (MatchGoal bits), each followed by its lines of matchDetails_append) in `list`, replacing
// its contents.
void matchSearch_poll(uint32_t goals, char *out, size_t size, ByteBuffer *list);

// Stops the search and waits for its threads; the outcome line goes to `out`.
void matchSearch_stop(char *out, size_t size);
