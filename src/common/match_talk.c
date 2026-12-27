// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/match_talk.h"

#include <stdio.h>


const uint8_t matchTalkGestures[TalkGestureCount] = {0, 8, 1, 2, 3, 9, 25, 5, 6};

static const char *nameGesture(const uint8_t gesture) {
	switch (gesture) {
		case 0: return "No gesture";
		case 1: return "Thrash arms";
		case 2: return "Point finger";
		case 3: return "Hands together";
		case 5: return "Pump fists";
		case 6: return "Outstretched arms";
		case 8: return "Throw water bottle";
		case 9: return "Hands in pockets";
		case 25: return "Hands on hips";
		default: return "?";
	}
}

void matchTalk_formatText(
	const uint8_t gesture,
	const char *statement,
	const size_t length,
	char *out,
	const size_t size
) {
	(void)snprintf(out, size, "%s, \"%.*s\"", nameGesture(gesture), (int)length, statement);
	for (char *at = out; *at; ++at) {
		if ((unsigned char)*at < ' ') {
			*at = ' ';
		}
	}
}
