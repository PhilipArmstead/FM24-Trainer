// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

// Team shouts the trainer queues in the watched match's session for a chosen later tick. The shout
// goes in the session's own change list (not the viewer's), so the viewer has none of its own to
// wait for; the recorder's hook stamps the later tick into the copy the session serialises
// (knowledge base: "FM24 Live Match State and Interventions").
#pragma once

#include "types/buffer.h"
#include "types/match.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>


// Reads where the session's viewer stands; false if no watched match is in progress.
bool matchShout_readLive(MatchLive *out);

// Replaces `out` with the match bytes the session last serialised: its kick-off, until a change is
// applied. False if it holds none.
bool matchShout_copySessionBytes(ByteBuffer *out);

// Builds the human side's team shout `code` (one entry per player on the pitch at `tick` in a
// replay of the match) and queues it for `tick`, pausing the game's threads; the outcome line goes
// to `out`. Replaces a shout still waiting to be applied. Refuses unless the match is paused and
// `tick` is at least ShoutLeadTicks past the viewer.
bool matchShout_queue(uint32_t code, uint32_t tick, char *out, size_t size);

// On the game's thread, before the session serialises `match`: moves each queued shout to its tick
// (or leaves it where the session applied it if that has passed), and puts changes still to come
// first in the list.
void matchShout_stamp(uint8_t *match);

// Queues `side`'s team shout `code` in `match` (a copy, not the session's) to apply at `tick`,
// for the players on the pitch now; false if the game is out of memory.
bool matchShout_add(uint8_t *match, int side, uint32_t code, uint32_t tick);
