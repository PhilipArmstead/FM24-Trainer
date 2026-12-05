// SPDX-License-Identifier: GPL-3.0-or-later

// Waiting for the game to act on a posted message.
#pragma once

#include "types/poll.h"

#include <stdbool.h>


// Calls `check(context)` at once, then every `intervalMs`, until it returns true (true) or
// `timeoutMs` have passed (false).
bool poll_waitUntil(PollCheckFn check, void *context, unsigned timeoutMs, unsigned intervalMs);

// A monotonic clock in milliseconds, with sub-millisecond precision.
double poll_getMilliseconds(void);
