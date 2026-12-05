// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <stdbool.h>


// True once what poll_waitUntil waits for has happened.
typedef bool (*PollCheckFn)(void *context);
