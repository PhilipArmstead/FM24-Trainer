// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <windows.h>


enum WindowControl {
	WindowLabel = 99, // every label nothing changes
	// From 100, clear of IDOK and IDCANCEL, which IsDialogMessage sends for Enter and Esc.
	WindowClubTab = 100, // the tabs are in the order of their pages
	WindowTrainingTab,
	WindowMatchTab,
	WindowManagerTab,
	WindowContractsTab,
	WindowHelpTab,
	WindowStatusLabel,
	WindowIntakeCheckbox,
	WindowExperienceCheckbox,
	WindowSonsBox,
	WindowSonsButton,
	WindowTalksButton,
	WindowFormTalksButton,
	WindowTalksList,
	WindowScheduleTeamCombo,
	WindowScheduleButton,
	WindowPredictButton,
	WindowPredictionLabel,
	WindowGoalResultCheckbox,
	WindowGoalInjuriesCheckbox,
	WindowGoalCardsCheckbox,
	WindowGoalOpponentCheckbox,
	WindowGoalRedsCheckbox,
	WindowSearchButton,
	WindowApplyButton,
	WindowFuturesList,
	WindowDetailsList,
	WindowVacanciesButton,
	WindowVacanciesList,
	WindowDealsButton,
	WindowHaggleCheckbox,
	WindowReleaseCheckbox,
	WindowFeeBox,
	WindowAppearancesBox, // the boxes from here on are in ContractBonus order
	WindowUnusedBox,
	WindowGoalsBox,
	WindowCleanSheetsBox,
	WindowAssistsBox,
	WindowDealsLabel,
	WindowDealsList,
	WindowHelpBox,
};

typedef enum WindowPage {
	WindowPageAll, // shown on every page
	WindowPageClub,
	WindowPageTraining,
	WindowPageMatch,
	WindowPageManager,
	WindowPageContracts,
	WindowPageHelp,
} WindowPage;

typedef enum WindowFont {
	WindowFontText,
	WindowFontStrong,
	WindowFontTitle,
	WindowFontCount,
} WindowFont;

typedef enum WindowLook {
	WindowLookPlain,
	WindowLookMuted,
	WindowLookOnWhite,
	WindowLookFramed, // white, with a line drawn around it
	WindowLookMutedOnWhite,
	WindowLookTab,
	WindowLookPrimary, // the page's main button
} WindowLook;

enum WindowColour {
	ColourWhite = RGB(255, 255, 255),
	ColourBackground = RGB(244, 245, 247),
	ColourLine = RGB(220, 223, 229),
	ColourText = RGB(27, 30, 36),
	ColourMuted = RGB(91, 99, 112),
	ColourDisabled = RGB(150, 156, 166),
	ColourAccent = RGB(31, 95, 208),
	ColourAccentPressed = RGB(23, 74, 166),
	ColourSelected = RGB(227, 236, 252),
	ColourError = RGB(179, 38, 30),
};

enum WindowTable {
	TableFutureColumns = 6,
	TableTalkColumns = 7,
	TableDetailColumns = 3,
	TableVacancyColumns = 5,
	TableDealColumns = 8,
	TableNameWidth = 30, // the talk table's name column (job_talks.c)
};

enum WindowTimer {
	WindowSearchTimer = 1, // polls the shout search while it runs
	WindowSearchPollMs = 500,
};

// A shout list item's data: the shout code above the tick.
enum WindowFutureItem {
	WindowFutureShoutShift = 16,
	WindowFutureTickMask = 0xFFFF, // ticks stay below ShoutMaxTick
	WindowNoFuture = -1,
};

enum WindowScheduleItem {
	WindowNoTeam = -1, // the item data of "Loading..." and of no team
};

enum WindowLayout {
	WindowWidth = 1300,
	WindowHeight = 720,
	WindowMinWidth = 1200,
	WindowMinHeight = 520,
	WindowSidebarWidth = 170,
	WindowStatusHeight = 32,
	WindowMargin = 24,
	WindowBottomMargin = 20,
	WindowCornerSize = 10,
	WindowDotSize = 8,
	WindowTabIndent = 14,
	WindowRowHeight = 32,
	WindowDetailRowHeight = 22,
	WindowHelpMargin = 12,
	WindowTextHeight = -14, // pixels, as CreateFontW takes a character height
	WindowTitleHeight = -22,
	WindowButtonTextLength = 64,
	WindowTalkTextLength = 448, // a talk (TalkTextLength) and who to say it to
};

enum WindowMessage {
	WindowTalksDone = WM_APP + 1, // the talks have finished: their text is in window.c's talksText
	WindowIntakeDone,     // the perfect intake switch has finished: its result is in window.c's
												// intakeReply
	WindowExperienceDone, // the match experience switch has finished: its result is in window.c's
												// experienceReply
	WindowSonsDone,       // the sons have been made (or not): the result is in window.c's sonsReply
	WindowScheduleTeamsDone, // the team list has arrived: it is in window.c's teamsText
	WindowScheduleCopyDone,  // the copy has finished: its result is in window.c's copyReply
	WindowPredictDone,       // the prediction has finished: its result is in window.c's predictReply
	WindowSearchStarted, // the search has started (or not): its result is in window.c's searchReply
	WindowSearchPolled,  // the search's state has arrived: it is in window.c's pollText
	WindowShoutApplied,  // the shout has been queued (or not): its result is in window.c's applyReply
	WindowVacanciesDone, // the vacancies have arrived: they are in window.c's vacanciesText
	WindowDealsDone,     // the contract deals have arrived: they are in window.c's dealsText
};
