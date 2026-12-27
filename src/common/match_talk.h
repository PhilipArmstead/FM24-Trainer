// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

// Team talks' wording, here so it can be tested without the game.
#pragma once

#include "enums/match.h"

#include <stddef.h>
#include <stdint.h>


// The gestures of the game's talk panel, none first, then in its order.
extern const uint8_t matchTalkGestures[TalkGestureCount];

// "<gesture>, "<statement>"", on one line; `statement` is `length` bytes of UTF-8.
void matchTalk_formatText(
	uint8_t gesture,
	const char *statement,
	size_t length,
	char *out,
	size_t size
);
