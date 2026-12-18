// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

// Test: a team shout the trainer queues in the watched match's session, to apply some ticks after
// the session's next stop. The shout goes in the session's own change list (not the viewer's), so
// the viewer has none of its own to wait for; the recorder's hook stamps the later tick into the
// copy the session serialises (knowledge base: "FM24 Live Match State and Interventions").
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>


// Builds the human side's team shout `code` (one entry per player on the pitch in the session's
// copy of the match) and queues it, pausing the game's threads; the outcome line goes to `out`.
bool matchShout_queue(uint32_t code, uint32_t delay, char *out, size_t size);

// On the game's thread, before the session serialises `match`: moves each queued shout its delay
// past the tick the session applied it at, and puts changes still to come first in the list.
void matchShout_stamp(uint8_t *match);
