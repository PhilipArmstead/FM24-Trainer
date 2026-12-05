// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <windows.h>


enum WindowControl {
	WindowTalksButton = 1,
	WindowStatusLabel,
	WindowResultsBox,
};

enum WindowLayout {
	WindowWidth = 1000,
	WindowHeight = 640,
	WindowMargin = 8,
	WindowButtonWidth = 180,
	WindowButtonHeight = 28,
	WindowFontHeight = -13, // Consolas at 10 pt on a 96 dpi screen
};

enum WindowMessage {
	WindowTalksDone = WM_APP + 1, // the talks have finished: their text is in window.c's finishedText
};
