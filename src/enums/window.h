// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <windows.h>


enum WindowControl {
	WindowTalksButton = 1,
	WindowStatusLabel,
	WindowResultsBox,
	WindowIntakeCheckbox,
	WindowExperienceCheckbox,
	WindowScheduleTeamCombo,
	WindowScheduleButton,
	WindowPredictButton,
};

enum WindowScheduleItem {
	WindowNoTeam = -1, // the item data of "Loading..." and of no team
};

enum WindowLayout {
	WindowWidth = 1000,
	WindowHeight = 640,
	WindowMargin = 8,
	WindowButtonWidth = 180,
	WindowButtonHeight = 28,
	WindowCheckboxWidth = 170,
	WindowComboWidth = 260,
	WindowComboListHeight = 240, // the combo box with its list open
	WindowScheduleButtonWidth = 230,
	WindowPredictButtonWidth = 180,
	WindowFontHeight = -13, // Consolas at 10 pt on a 96 dpi screen
};

enum WindowMessage {
	WindowTalksDone = WM_APP + 1, // the talks have finished: their text is in window.c's finishedText
	WindowIntakeDone,        // the perfect intake switch has finished: its result is in window.c's
													 // intakeReply
	WindowExperienceDone,    // the match experience switch has finished: its result is in window.c's
													 // experienceReply
	WindowScheduleTeamsDone, // the team list has arrived: it is in window.c's teamsText
	WindowScheduleCopyDone,  // the copy has finished: its result is in window.c's copyReply
	WindowPredictDone,       // the prediction has finished: its result is in window.c's predictReply
};
