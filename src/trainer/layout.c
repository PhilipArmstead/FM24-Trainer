// SPDX-License-Identifier: GPL-3.0-or-later

#include "trainer/layout.h"

#include "defines/window.h"
#include "enums/contract.h"

#include <limits.h>
#include <stdbool.h>
#include <stdint.h>
#include <uxtheme.h>
// After windows.h, which it needs.
#include <commctrl.h>


static const wchar_t helpText[] =
	L"Load a save and keep the game idle (not processing) before you use Club, Training or Manager. "
	L"The trainer loads its DLL into fm.exe the first time you use it. If something fails, click the "
	L"red message at the bottom of the window to open the log.\r\n\r\n"
	L"PERFECT YOUTH INTAKE\r\n"
	L"While it is ticked, every club a human manages gets the most youth intake players the game "
	L"allows, all of the best quality tier, with PA 170-200, the best CA for it, the best "
	L"personality and hidden attributes, the late developer mark (the head of youth development "
	L"then rates them on current ability) and a 5-star preview. Tick it before your club's preview "
	L"day (about three months before the intake): the number of players and their tier are fixed "
	L"then. It lasts until you untick it or the game exits; tick it again after changing club."
	L"\r\n\r\n"
	L"MAX MATCH EXPERIENCE\r\n"
	L"While it is ticked, every player at a club a human manages has match experience 150 (the top "
	L"band) and ability cap tier 5 (no cap on CA growth), rewritten every 5 seconds while the game "
	L"is idle. A player who leaves those clubs gets 1 for both. It lasts until you untick it or the "
	L"game exits; unticking it leaves the values as they are.\r\n\r\n"
	L"SONS IN THE NEXT INTAKE\r\n"
	L"Type a number from 1 to 25 and click Make my sons. It counts the players of your next youth "
	L"intake who are your sons already and makes up the difference: the best quality tier first, "
	L"then "
	L"those of your nationality. It never undoes any. Use it between your club's preview day and "
	L"intake day; the game makes them your sons on intake day, with your surname and nationality. "
	L"Save first: only reloading undoes it.\r\n\r\n"
	L"HOLD TRAINING TALKS\r\n"
	L"Gives every player of your club the training talk predicted to get a positive reply, as "
	L"the quick chat on the training screen would. Players without one are skipped.\r\n\r\n"
	L"HOLD FORM TALKS\r\n"
	L"Praises the recent form of every player predicted to accept it, and criticises those who would "
	L"accept that instead and gain morale. The game allows it once a week per player, after about "
	L"five appearances. The rating listed is the average of his last five matches.\r\n\r\n"
	L"COPY TO REST OF SEASON\r\n"
	L"Pick a team (opening the list loads the human clubs' teams). Its training week of today "
	L"replaces every later week of its season, without the week's matches: the game fits the "
	L"sessions around its own fixtures.\r\n\r\n"
	L"PREDICT ENDING\r\n"
	L"Replays the match you are watching from its record (the kick-off plus every change made so "
	L"far: shouts, substitutions, team talks, yours and the AI's), and shows how it ends if nothing "
	L"else changes: the score, cards and players injured off for each side. The trainer records a "
	L"match once its DLL is loaded, so use any button before kick-off (or the match is recorded "
	L"from its next change). A replay takes a few seconds.\r\n\r\n"
	L"SEARCH\r\n"
	L"Pause the match and click Search. In play, the trainer tries each of the eight "
	L"team shouts at every later time (16 minutes apart first, then finer, down to 15 seconds), "
	L"plays each to the end, and lists the best 200 futures meeting every ticked goal, best result "
	L"first, under a No shout row with the ending as things stand. Tick or untick a goal at any "
	L"time to filter the list without searching again; with none ticked it lists any future.\r\n"
	L"In the first half it tries only times before half-time and shows the score, cards and injuries "
	L"at half-time, as your team talk changes the rest.\r\n"
	L"On the team talk screen, before kick-off or at half-time, it tries every gesture and statement "
	L"the game offers for the whole team instead, under a No talk row: before kick-off up to "
	L"half-time, at half-time to the end. Pick a row to read the talk above the list, then give it "
	L"yourself on the game's screen, to the whole team (Room), with exactly that gesture and "
	L"statement. Statements with the same effect are listed once. Any other change you make on that "
	L"screen (tactics, players, single talks) changes the match.\r\n";
// The rest of it: a string literal can't be longer than 4095 characters.
static const wchar_t helpTextEnd[] =
	L"Better result: a better goal difference than with no shout or talk.\r\n"
	L"No injuries, No cards: none for your side after the shout or talk.\r\n"
	L"Opposition injury: at least one opposition player goes off injured after it.\r\n"
	L"Opposition reds: at least one opposition player is sent off after it.\r\n"
	L"Pick a row to see that match's statistics, goals, assists, cards and injuries beside the "
	L"list.\r\n"
	L"Pick a shout and click Apply (the match still paused): the trainer gives that shout at that "
	L"exact time. A change made after the search started (yours or the AI's) makes the list stale."
	L"\r\n\r\n"
	L"CHECK VACANCIES\r\n"
	L"Lists every manager's job in the Job Centre that nobody holds, at clubs and nations, and "
	L"whether it would accept you, by the game's own rules. It never applies for you. Your score "
	L"must be higher than the score to beat: a club's fifth-best listed candidate or its own "
	L"minimum, or a nation's best candidate. Maybe means the club hasn't listed its candidates "
	L"yet: check again in a few days. Yes at a club puts you on its shortlist, which it offers the "
	L"job to from the top down. The score to beat can change until the job is filled.\r\n\r\n"
	L"FIND DEALS\r\n"
	L"Open a player's offer screen in the game (a signing or a renewal), agree his squad status and "
	L"get his demands, then click Find deals. It lists the cheapest contract he would sign for each "
	L"length, with 1% to spare, and fills nothing in: type the row you like into the game's screen, "
	L"and remove every other clause, bonus, rise and signing or loyalty fee. Ignore lengths the game "
	L"doesn't offer.\r\n"
	L"Haggle over several rounds: his first demands are padded, and the padding shrinks with each "
	L"offer that isn't worse than the last. Make the offer in Offer now, wait for his answer and "
	L"click Find deals again, until it says he should sign. Keep to one length. Untick it for the "
	L"best deal he would sign at once.\r\n"
	L"Offer release clauses: these save the most wages. He counts a clause in full up to his value, "
	L"which the fee box starts with; the fee offered is the one in the box.\r\n"
	L"Each season: how often you expect to pay him each bonus. The boxes start with the game's own "
	L"estimates, by which bonuses always cost more than they save; expect fewer matches, and the "
	L"ones he asks for may be worth offering.";

#define BUTTON_STYLE (BS_OWNERDRAW | WS_TABSTOP)
#define CHECKBOX_STYLE (BS_AUTOCHECKBOX | WS_TABSTOP)
#define LABEL_STYLE (SS_LEFT | SS_NOPREFIX)
#define TABLE_STYLE (WS_TABSTOP | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS | LVS_NOSORTHEADER)
#define TITLE_PLACE {0, 20, -200, 32}
#define HINT_PLACE {0, 54, -200, 20}

// In Tab order within each page.
static const WindowControlSpec controls[] = {
	{WindowClubTab,
		WindowPageAll,
		L"BUTTON",
		L"Club",
		BUTTON_STYLE,
		WindowFontText,
		WindowLookTab,
		{12, 16, 146, 40}},
	{WindowTrainingTab,
		WindowPageAll,
		L"BUTTON",
		L"Training",
		BUTTON_STYLE,
		WindowFontText,
		WindowLookTab,
		{12, 60, 146, 40}},
	{WindowMatchTab,
		WindowPageAll,
		L"BUTTON",
		L"Match",
		BUTTON_STYLE,
		WindowFontText,
		WindowLookTab,
		{12, 104, 146, 40}},
	{WindowManagerTab,
		WindowPageAll,
		L"BUTTON",
		L"Manager",
		BUTTON_STYLE,
		WindowFontText,
		WindowLookTab,
		{12, 148, 146, 40}},
	{WindowContractsTab,
		WindowPageAll,
		L"BUTTON",
		L"Contracts",
		BUTTON_STYLE,
		WindowFontText,
		WindowLookTab,
		{12, 192, 146, 40}},
	{WindowHelpTab,
		WindowPageAll,
		L"BUTTON",
		L"Help",
		BUTTON_STYLE,
		WindowFontText,
		WindowLookTab,
		{12, -84, 146, 40}},
	{WindowStatusLabel,
		WindowPageAll,
		L"STATIC",
		L"Ready",
		LABEL_STYLE | SS_ENDELLIPSIS | SS_NOTIFY,
		WindowFontText,
		WindowLookMutedOnWhite,
		{40, -26, -16, 20}},

	{WindowLabel,
		WindowPageClub,
		L"STATIC",
		L"Club",
		LABEL_STYLE,
		WindowFontTitle,
		WindowLookPlain,
		TITLE_PLACE},
	{WindowLabel,
		WindowPageClub,
		L"STATIC",
		L"What you tick stays on until you untick it or the game exits.",
		LABEL_STYLE,
		WindowFontText,
		WindowLookMuted,
		HINT_PLACE},
	{WindowIntakeCheckbox,
		WindowPageClub,
		L"BUTTON",
		L"Perfect youth intake",
		CHECKBOX_STYLE | BS_RIGHTBUTTON,
		WindowFontStrong,
		WindowLookOnWhite,
		{18, 104, -18, 24}},
	{WindowLabel,
		WindowPageClub,
		L"STATIC",
		L"Best number, quality and personality of intake players. Tick it before preview day, about "
		L"three months before the intake.",
		LABEL_STYLE,
		WindowFontText,
		WindowLookMutedOnWhite,
		{18, 130, -80, 40}},
	{WindowExperienceCheckbox,
		WindowPageClub,
		L"BUTTON",
		L"Max match experience",
		CHECKBOX_STYLE | BS_RIGHTBUTTON,
		WindowFontStrong,
		WindowLookOnWhite,
		{18, 216, -18, 24}},
	{WindowLabel,
		WindowPageClub,
		L"STATIC",
		L"Keeps every player's match experience at the top band, with no cap on ability growth.",
		LABEL_STYLE,
		WindowFontText,
		WindowLookMutedOnWhite,
		{18, 242, -80, 20}},
	{WindowLabel,
		WindowPageClub,
		L"STATIC",
		L"Makes players of your next intake your sons, best tier first, up to this many in all. Use it "
		L"between preview day and intake day. Save first: it can't be undone.",
		LABEL_STYLE,
		WindowFontText,
		WindowLookMutedOnWhite,
		{18, 334, -260, 40}},
	{WindowLabel,
		WindowPageClub,
		L"STATIC",
		L"Sons in the next intake (1-25)",
		LABEL_STYLE,
		WindowFontStrong,
		WindowLookOnWhite,
		{18, 308, -260, 24}},
	{WindowSonsBox,
		WindowPageClub,
		L"EDIT",
		L"1",
		WS_TABSTOP | ES_NUMBER | ES_CENTER,
		WindowFontText,
		WindowLookFramed,
		{-220, 336, 48, 20}},
	{WindowSonsButton,
		WindowPageClub,
		L"BUTTON",
		L"Make my sons",
		BUTTON_STYLE,
		WindowFontText,
		WindowLookPlain,
		{-158, 329, 140, 34}},

	{WindowLabel,
		WindowPageTraining,
		L"STATIC",
		L"Training",
		LABEL_STYLE,
		WindowFontTitle,
		WindowLookPlain,
		{0, 20, -380, 32}},
	{WindowLabel,
		WindowPageTraining,
		L"STATIC",
		L"Keep the game idle while these run.",
		LABEL_STYLE,
		WindowFontText,
		WindowLookMuted,
		{0, 54, -380, 20}},
	{WindowFormTalksButton,
		WindowPageTraining,
		L"BUTTON",
		L"Hold form talks",
		BUTTON_STYLE,
		WindowFontText,
		WindowLookPlain,
		{-350, 28, 170, 34}},
	{WindowTalksButton,
		WindowPageTraining,
		L"BUTTON",
		L"Hold training talks",
		BUTTON_STYLE,
		WindowFontStrong,
		WindowLookPrimary,
		{-170, 28, 170, 34}},
	{WindowTalksList,
		WindowPageTraining,
		WC_LISTVIEWW,
		L"Talks",
		TABLE_STYLE,
		WindowFontText,
		WindowLookFramed,
		{0, 92, 0, -118}},
	{WindowLabel,
		WindowPageTraining,
		L"STATIC",
		L"* accepts but questions it: morale and relationship don't change.",
		LABEL_STYLE,
		WindowFontText,
		WindowLookMuted,
		{0, -108, 0, 20}},
	{WindowLabel,
		WindowPageTraining,
		L"STATIC",
		L"Repeat this week's schedule",
		LABEL_STYLE,
		WindowFontStrong,
		WindowLookOnWhite,
		{16, -58, -412, 20}},
	{WindowLabel,
		WindowPageTraining,
		L"STATIC",
		L"Replaces every later week this season.",
		LABEL_STYLE,
		WindowFontText,
		WindowLookMutedOnWhite,
		{16, -36, -412, 20}},
	{WindowScheduleTeamCombo,
		WindowPageTraining,
		L"COMBOBOX",
		L"",
		CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP,
		WindowFontText,
		WindowLookOnWhite,
		{-402, -50, 200, 28}},
	{WindowScheduleButton,
		WindowPageTraining,
		L"BUTTON",
		L"Copy to rest of season",
		BUTTON_STYLE,
		WindowFontText,
		WindowLookPlain,
		{-192, -53, 176, 34}},

	{WindowLabel,
		WindowPageMatch,
		L"STATIC",
		L"Match",
		LABEL_STYLE,
		WindowFontTitle,
		WindowLookPlain,
		TITLE_PLACE},
	{WindowLabel,
		WindowPageMatch,
		L"STATIC",
		L"Pause the match before searching. Before kick-off and at half-time, Search tries team talks.",
		LABEL_STYLE,
		WindowFontText,
		WindowLookMuted,
		HINT_PLACE},
	{WindowPredictButton,
		WindowPageMatch,
		L"BUTTON",
		L"Predict ending",
		BUTTON_STYLE,
		WindowFontText,
		WindowLookPlain,
		{-146, 28, 146, 34}},
	{WindowGoalResultCheckbox,
		WindowPageMatch,
		L"BUTTON",
		L"Better result",
		CHECKBOX_STYLE,
		WindowFontText,
		WindowLookOnWhite,
		{16, 108, 112, 24}},
	{WindowGoalInjuriesCheckbox,
		WindowPageMatch,
		L"BUTTON",
		L"No injuries",
		CHECKBOX_STYLE,
		WindowFontText,
		WindowLookOnWhite,
		{136, 108, 104, 24}},
	{WindowGoalCardsCheckbox,
		WindowPageMatch,
		L"BUTTON",
		L"No cards",
		CHECKBOX_STYLE,
		WindowFontText,
		WindowLookOnWhite,
		{248, 108, 90, 24}},
	{WindowGoalOpponentCheckbox,
		WindowPageMatch,
		L"BUTTON",
		L"Opposition injury",
		CHECKBOX_STYLE,
		WindowFontText,
		WindowLookOnWhite,
		{346, 108, 144, 24}},
	{WindowGoalRedsCheckbox,
		WindowPageMatch,
		L"BUTTON",
		L"Opposition reds",
		CHECKBOX_STYLE,
		WindowFontText,
		WindowLookOnWhite,
		{498, 108, 136, 24}},
	{WindowSearchButton,
		WindowPageMatch,
		L"BUTTON",
		L"Search",
		BUTTON_STYLE,
		WindowFontText,
		WindowLookPlain,
		{-146, 103, 130, 34}},
	{WindowPredictionLabel,
		WindowPageMatch,
		L"STATIC",
		WINDOW_PREDICTION_HINT,
		LABEL_STYLE,
		WindowFontText,
		WindowLookMuted,
		{0, 158, 0, 40}},
	{WindowFuturesList,
		WindowPageMatch,
		WC_LISTVIEWW,
		L"Futures",
		TABLE_STYLE,
		WindowFontText,
		WindowLookFramed,
		{0, 206, -416, -50}},
	{WindowDetailsList,
		WindowPageMatch,
		WC_LISTVIEWW,
		L"Selected future",
		TABLE_STYLE,
		WindowFontText,
		WindowLookFramed,
		{-400, 206, 400, 0}},
	{WindowApplyButton,
		WindowPageMatch,
		L"BUTTON",
		L"Apply shout",
		BUTTON_STYLE,
		WindowFontStrong,
		WindowLookPrimary,
		{-676, -34, 260, 34}},

	{WindowLabel,
		WindowPageManager,
		L"STATIC",
		L"Manager",
		LABEL_STYLE,
		WindowFontTitle,
		WindowLookPlain,
		TITLE_PLACE},
	{WindowLabel,
		WindowPageManager,
		L"STATIC",
		L"Which vacant manager's jobs would accept you. Keep the game idle while this runs.",
		LABEL_STYLE,
		WindowFontText,
		WindowLookMuted,
		HINT_PLACE},
	{WindowVacanciesButton,
		WindowPageManager,
		L"BUTTON",
		L"Check vacancies",
		BUTTON_STYLE,
		WindowFontStrong,
		WindowLookPrimary,
		{-170, 28, 170, 34}},
	{WindowVacanciesList,
		WindowPageManager,
		WC_LISTVIEWW,
		L"Vacancies",
		TABLE_STYLE,
		WindowFontText,
		WindowLookFramed,
		{0, 92, 0, -30}},
	{WindowLabel,
		WindowPageManager,
		L"STATIC",
		L"The score to beat can change until the job is filled.",
		LABEL_STYLE,
		WindowFontText,
		WindowLookMuted,
		{0, -20, 0, 20}},

	{WindowLabel,
		WindowPageContracts,
		L"STATIC",
		L"Contracts",
		LABEL_STYLE,
		WindowFontTitle,
		WindowLookPlain,
		TITLE_PLACE},
	{WindowLabel,
		WindowPageContracts,
		L"STATIC",
		L"The cheapest contract a player would sign, by the game's own rules. You type the offer in "
		L"yourself.",
		LABEL_STYLE,
		WindowFontText,
		WindowLookMuted,
		HINT_PLACE},
	{WindowDealsButton,
		WindowPageContracts,
		L"BUTTON",
		L"Find deals",
		BUTTON_STYLE,
		WindowFontStrong,
		WindowLookPrimary,
		{-170, 28, 170, 34}},
	{WindowHaggleCheckbox,
		WindowPageContracts,
		L"BUTTON",
		L"Haggle over several rounds",
		CHECKBOX_STYLE,
		WindowFontText,
		WindowLookOnWhite,
		{16, 104, 210, 24}},
	{WindowReleaseCheckbox,
		WindowPageContracts,
		L"BUTTON",
		L"Offer release clauses",
		CHECKBOX_STYLE,
		WindowFontText,
		WindowLookOnWhite,
		{240, 104, 170, 24}},
	{WindowLabel,
		WindowPageContracts,
		L"STATIC",
		L"Lowest release fee you'd accept (£)",
		LABEL_STYLE,
		WindowFontText,
		WindowLookOnWhite,
		{430, 107, 230, 20}},
	{WindowFeeBox,
		WindowPageContracts,
		L"EDIT",
		L"",
		WS_TABSTOP | WS_DISABLED | ES_CENTER | ES_NUMBER,
		WindowFontText,
		WindowLookFramed,
		{666, 107, 90, 20}},
	{WindowLabel,
		WindowPageContracts,
		L"STATIC",
		L"Each season:",
		LABEL_STYLE,
		WindowFontText,
		WindowLookMutedOnWhite,
		{16, 143, 86, 20}},
	{WindowLabel,
		WindowPageContracts,
		L"STATIC",
		L"Appearances",
		LABEL_STYLE,
		WindowFontText,
		WindowLookOnWhite,
		{110, 143, 84, 20}},
	{WindowAppearancesBox,
		WindowPageContracts,
		L"EDIT",
		L"",
		WS_TABSTOP | WS_DISABLED | ES_CENTER,
		WindowFontText,
		WindowLookFramed,
		{198, 143, 48, 20}},
	{WindowLabel,
		WindowPageContracts,
		L"STATIC",
		L"Unused on bench",
		LABEL_STYLE,
		WindowFontText,
		WindowLookOnWhite,
		{270, 143, 112, 20}},
	{WindowUnusedBox,
		WindowPageContracts,
		L"EDIT",
		L"",
		WS_TABSTOP | WS_DISABLED | ES_CENTER,
		WindowFontText,
		WindowLookFramed,
		{386, 143, 48, 20}},
	{WindowLabel,
		WindowPageContracts,
		L"STATIC",
		L"Goals",
		LABEL_STYLE,
		WindowFontText,
		WindowLookOnWhite,
		{458, 143, 40, 20}},
	{WindowGoalsBox,
		WindowPageContracts,
		L"EDIT",
		L"",
		WS_TABSTOP | WS_DISABLED | ES_CENTER,
		WindowFontText,
		WindowLookFramed,
		{502, 143, 48, 20}},
	{WindowLabel,
		WindowPageContracts,
		L"STATIC",
		L"Clean sheets",
		LABEL_STYLE,
		WindowFontText,
		WindowLookOnWhite,
		{574, 143, 82, 20}},
	{WindowCleanSheetsBox,
		WindowPageContracts,
		L"EDIT",
		L"",
		WS_TABSTOP | WS_DISABLED | ES_CENTER,
		WindowFontText,
		WindowLookFramed,
		{660, 143, 48, 20}},
	{WindowLabel,
		WindowPageContracts,
		L"STATIC",
		L"Assists",
		LABEL_STYLE,
		WindowFontText,
		WindowLookOnWhite,
		{732, 143, 48, 20}},
	{WindowAssistsBox,
		WindowPageContracts,
		L"EDIT",
		L"",
		WS_TABSTOP | WS_DISABLED | ES_CENTER,
		WindowFontText,
		WindowLookFramed,
		{784, 143, 48, 20}},
	{WindowDealsLabel,
		WindowPageContracts,
		L"STATIC",
		WINDOW_DEALS_HINT,
		LABEL_STYLE,
		WindowFontText,
		WindowLookPlain,
		{0, 190, 0, 40}},
	{WindowDealsList,
		WindowPageContracts,
		WC_LISTVIEWW,
		L"Deals",
		TABLE_STYLE,
		WindowFontText,
		WindowLookFramed,
		{0, 238, 0, -30}},
	{WindowLabel,
		WindowPageContracts,
		L"STATIC",
		L"Wages are a year, in £. Remove every other clause, bonus and rise from the offer.",
		LABEL_STYLE,
		WindowFontText,
		WindowLookMuted,
		{0, -20, 0, 20}},

	{WindowLabel,
		WindowPageHelp,
		L"STATIC",
		L"Help",
		LABEL_STYLE,
		WindowFontTitle,
		WindowLookPlain,
		TITLE_PLACE},
	{WindowLabel,
		WindowPageHelp,
		L"STATIC",
		L"What each control does.",
		LABEL_STYLE,
		WindowFontText,
		WindowLookMuted,
		HINT_PLACE},
	{WindowHelpBox,
		WindowPageHelp,
		L"EDIT",
		helpText,
		WS_VSCROLL | WS_TABSTOP | ES_MULTILINE | ES_READONLY,
		WindowFontText,
		WindowLookFramed,
		{0, 92, 0, 0}},
};

static const WindowPanel panels[] = {
	{WindowPageClub, {0, 92, 0, 98}},
	{WindowPageClub, {0, 204, 0, 78}},
	{WindowPageClub, {0, 296, 0, 98}},
	{WindowPageTraining, {0, -72, 0, 72}},
	{WindowPageMatch, {0, 92, 0, 56}},
	{WindowPageContracts, {0, 92, 0, 84}},
};

static const WindowColumn talkColumns[TableTalkColumns] = {
	{L"Player", 20},
	{L"Rating", 8},
	{L"Talk", 10},
	{L"Gesture", 15},
	{L"Reply", 11},
	{L"Accept/resist", 14},
	{L"Held", 0},
};
static const WindowColumn futureColumns[TableFutureColumns] = {
	{L"Shout or talk", 30},
	{L"Time", 12},
	{L"Score", 9},
	{L"Yellows", 12},
	{L"Reds", 9},
	{L"Injured off", 0},
};

static const WindowColumn detailColumns[TableDetailColumns] = {
	{L"Home", 34},
	{L"", 32},
	{L"Away", 0},
};

static const WindowColumn vacancyColumns[TableVacancyColumns] = {
	{L"Team", 24},
	{L"Accepts you", 11},
	{L"Your score", 11},
	{L"Score to beat", 12},
	{L"Why", 0},
};

static const WindowColumn dealColumns[TableDealColumns] = {
	{L"Length", 7},
	{L"Until", 10},
	{L"Offer now", 8},
	{L"Closing wage", 10},
	{L"Agent fee", 8},
	{L"Total cost", 8},
	{L"Bonuses", 14},
	{L"Release clauses", 0},
};

// Kept for the process's life, as are the controls (in the order of `controls`).
static HFONT fonts[WindowFontCount];
static HWND handles[sizeof controls / sizeof controls[0]];
static WindowPage currentPage = WindowPageClub;
static bool statusFailed;

static const WindowColumn *getColumns(const int id, int *count) {
	switch (id) {
		case WindowTalksList: *count = TableTalkColumns; return talkColumns;
		case WindowDetailsList: *count = TableDetailColumns; return detailColumns;
		case WindowVacanciesList: *count = TableVacancyColumns; return vacancyColumns;
		case WindowDealsList: *count = TableDealColumns; return dealColumns;
		default: *count = TableFutureColumns; return futureColumns;
	}
}

static void setUpTable(HWND list, const int id) {
	SendMessageW(
		list,
		LVM_SETEXTENDEDLISTVIEWSTYLE,
		0,
		LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_LABELTIP
	);
	(void)SetWindowTheme(list, L"Explorer", NULL);
	// A list view's rows are as tall as its icons: an empty image list spaces them out.
	SendMessageW(
		list,
		LVM_SETIMAGELIST,
		LVSIL_SMALL,
		(LPARAM)ImageList_Create(
			1, id == WindowDetailsList ? WindowDetailRowHeight : WindowRowHeight, ILC_COLOR32, 0, 1
		)
	);
	int count = 0;
	const WindowColumn *columns = getColumns(id, &count);
	for (int i = 0; i < count; ++i) {
		// The details face each other across the middle, as on the game's match screen.
		const int alignment = id != WindowDetailsList ? LVCFMT_LEFT
													: i == 1                ? LVCFMT_CENTER
													: i == 2                ? LVCFMT_RIGHT
																									: LVCFMT_LEFT;
		const LVCOLUMNW column = {
			.mask = LVCF_TEXT | LVCF_FMT, .fmt = alignment, .pszText = (wchar_t *)columns[i].title};
		SendMessageW(list, LVM_INSERTCOLUMNW, (WPARAM)i, (LPARAM)&column);
	}
}

static HFONT createFont(const int height, const int weight) {
	return CreateFontW(
		height,
		0,
		0,
		0,
		weight,
		FALSE,
		FALSE,
		FALSE,
		DEFAULT_CHARSET,
		OUT_DEFAULT_PRECIS,
		CLIP_DEFAULT_PRECIS,
		CLEARTYPE_QUALITY,
		VARIABLE_PITCH | FF_SWISS,
		L"Segoe UI"
	);
}

void layout_createControls(HWND window) {
	const INITCOMMONCONTROLSEX classes = {sizeof classes, ICC_LISTVIEW_CLASSES};
	InitCommonControlsEx(&classes);
	fonts[WindowFontText] = createFont(WindowTextHeight, FW_NORMAL);
	fonts[WindowFontStrong] = createFont(WindowTextHeight, FW_SEMIBOLD);
	fonts[WindowFontTitle] = createFont(WindowTitleHeight, FW_SEMIBOLD);
	for (size_t i = 0; i < sizeof controls / sizeof controls[0]; ++i) {
		const WindowControlSpec *spec = &controls[i];
		handles[i] = CreateWindowExW(
			0,
			spec->type,
			spec->text,
			WS_CHILD | spec->style,
			0,
			0,
			0,
			0,
			window,
			(HMENU)(INT_PTR)spec->id, // NOLINT(performance-no-int-to-ptr): how Windows takes its ID
			GetModuleHandleW(NULL),
			NULL
		);
		SendMessageW(handles[i], WM_SETFONT, (WPARAM)fonts[spec->font], TRUE);
	}
	setUpTable(GetDlgItem(window, WindowTalksList), WindowTalksList);
	setUpTable(GetDlgItem(window, WindowFuturesList), WindowFuturesList);
	setUpTable(GetDlgItem(window, WindowDetailsList), WindowDetailsList);
	setUpTable(GetDlgItem(window, WindowVacanciesList), WindowVacanciesList);
	setUpTable(GetDlgItem(window, WindowDealsList), WindowDealsList);
	SendDlgItemMessageW(window, WindowFeeBox, EM_LIMITTEXT, ContractFeeBoxLength, 0);
	for (int i = 0; i < BonusCount; ++i) {
		SendDlgItemMessageW(window, WindowAppearancesBox + i, EM_LIMITTEXT, ContractSeasonBoxLength, 0);
	}
	SendDlgItemMessageW(window, WindowSonsBox, EM_LIMITTEXT, 2, 0); // digits
	SendDlgItemMessageW(
		window,
		WindowHelpBox,
		EM_SETMARGINS,
		EC_LEFTMARGIN | EC_RIGHTMARGIN,
		MAKELPARAM(WindowHelpMargin, WindowHelpMargin)
	);
	SendDlgItemMessageW(window, WindowHelpBox, EM_SETSEL, INT_MAX, INT_MAX); // the end
	SendDlgItemMessageW(window, WindowHelpBox, EM_REPLACESEL, FALSE, (LPARAM)helpTextEnd);
	SendDlgItemMessageW(window, WindowHelpBox, EM_SETSEL, 0, 0);
	SendDlgItemMessageW(window, WindowHelpBox, EM_SCROLLCARET, 0, 0);
	layout_showPage(window, WindowPageClub);
}

RECT layout_getRect(const WindowPlace *place, const WindowPage page, const RECT *client) {
	RECT area = *client;
	if (page != WindowPageAll) {
		area.left += WindowSidebarWidth + WindowMargin;
		area.right -= WindowMargin;
		area.bottom -= WindowStatusHeight + WindowBottomMargin;
	}
	RECT rect;
	rect.left = (place->x < 0 ? area.right : area.left) + place->x;
	rect.top = (place->y < 0 ? area.bottom : area.top) + place->y;
	rect.right = (place->width > 0 ? rect.left : area.right) + place->width;
	rect.bottom = (place->height > 0 ? rect.top : area.bottom) + place->height;
	return rect;
}

static void placeColumns(HWND list, const int id) {
	RECT area;
	GetWindowRect(list, &area);
	// Room for the scroll bar, which comes and goes with the rows.
	const int tableWidth = area.right - area.left - GetSystemMetrics(SM_CXVSCROLL);
	int count = 0;
	const WindowColumn *columns = getColumns(id, &count);
	int left = tableWidth;
	for (int i = 0; i < count; ++i) {
		const int width = i == count - 1 ? left : tableWidth * columns[i].percent / 100;
		SendMessageW(list, LVM_SETCOLUMNWIDTH, (WPARAM)i, MAKELPARAM(width, 0));
		left -= width;
	}
}

void layout_placeControls(HWND window) {
	RECT client;
	GetClientRect(window, &client);
	for (size_t i = 0; i < sizeof controls / sizeof controls[0]; ++i) {
		const RECT rect = layout_getRect(&controls[i].place, controls[i].page, &client);
		MoveWindow(
			handles[i], rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top, TRUE
		);
	}
	placeColumns(GetDlgItem(window, WindowTalksList), WindowTalksList);
	placeColumns(GetDlgItem(window, WindowFuturesList), WindowFuturesList);
	placeColumns(GetDlgItem(window, WindowDetailsList), WindowDetailsList);
	placeColumns(GetDlgItem(window, WindowVacanciesList), WindowVacanciesList);
	placeColumns(GetDlgItem(window, WindowDealsList), WindowDealsList);
	// The children too: a narrower label does not wrap its text again by itself.
	RedrawWindow(window, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
}

void layout_showPage(HWND window, const WindowPage page) {
	currentPage = page;
	for (size_t i = 0; i < sizeof controls / sizeof controls[0]; ++i) {
		const bool shown = controls[i].page == WindowPageAll || controls[i].page == page;
		ShowWindow(handles[i], shown ? SW_SHOWNA : SW_HIDE);
	}
	RedrawWindow(window, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
}

void layout_setStatus(HWND window, const wchar_t *text) {
	statusFailed = wcsncmp(text, L"error", 5) == 0;
	SetDlgItemTextW(window, WindowStatusLabel, text);
	InvalidateRect(window, NULL, TRUE); // the dot beside it; the controls are clipped out
}

bool layout_hasStatusError(void) {
	return statusFailed;
}

static void fillRect(HDC dc, const RECT *rect, const COLORREF colour) {
	SetDCBrushColor(dc, colour);
	FillRect(dc, rect, GetStockObject(DC_BRUSH));
}

static void drawRoundedBox(HDC dc, const RECT *rect, const COLORREF fill, const COLORREF border) {
	SelectObject(dc, GetStockObject(DC_BRUSH));
	SelectObject(dc, GetStockObject(DC_PEN));
	SetDCBrushColor(dc, fill);
	SetDCPenColor(dc, border);
	RoundRect(
		dc, rect->left, rect->top, rect->right, rect->bottom, WindowCornerSize, WindowCornerSize
	);
}

void layout_paintBackground(HWND window, HDC dc) {
	RECT client;
	GetClientRect(window, &client);
	fillRect(dc, &client, ColourBackground);
	const RECT sidebar = {0, 0, WindowSidebarWidth, client.bottom};
	fillRect(dc, &sidebar, ColourWhite);
	const RECT status = {0, client.bottom - WindowStatusHeight, client.right, client.bottom};
	fillRect(dc, &status, ColourWhite);
	const RECT statusLine = {0, status.top, client.right, status.top + 1};
	fillRect(dc, &statusLine, ColourLine);
	const RECT sidebarLine = {WindowSidebarWidth - 1, 0, WindowSidebarWidth, status.top};
	fillRect(dc, &sidebarLine, ColourLine);
	for (size_t i = 0; i < sizeof panels / sizeof panels[0]; ++i) {
		if (panels[i].page == currentPage) {
			const RECT rect = layout_getRect(&panels[i].place, currentPage, &client);
			drawRoundedBox(dc, &rect, ColourWhite, ColourLine);
		}
	}
	for (size_t i = 0; i < sizeof controls / sizeof controls[0]; ++i) {
		if (controls[i].page == currentPage && controls[i].look == WindowLookFramed) {
			RECT rect = layout_getRect(&controls[i].place, currentPage, &client);
			InflateRect(&rect, 1, 1);
			fillRect(dc, &rect, ColourLine);
		}
	}
	const COLORREF dot = statusFailed ? ColourError : ColourAccent;
	const int top = status.top + (WindowStatusHeight - WindowDotSize) / 2;
	const RECT dotBox = {WindowMargin, top, WindowMargin + WindowDotSize, top + WindowDotSize};
	SelectObject(dc, GetStockObject(DC_BRUSH));
	SelectObject(dc, GetStockObject(DC_PEN));
	SetDCBrushColor(dc, dot);
	SetDCPenColor(dc, dot);
	Ellipse(dc, dotBox.left, dotBox.top, dotBox.right, dotBox.bottom);
}

static const WindowControlSpec *findControl(HWND control) {
	size_t i = 0;
	while (i < sizeof controls / sizeof controls[0] && handles[i] != control) {
		++i;
	}
	return i < sizeof controls / sizeof controls[0] ? &controls[i] : NULL;
}

void layout_drawButton(const DRAWITEMSTRUCT *item) {
	const WindowControlSpec *spec = findControl(item->hwndItem);
	if (!spec) {
		return;
	}
	const bool tab = spec->look == WindowLookTab;
	const bool current = tab && spec->id - WindowClubTab == (int)currentPage - WindowPageClub;
	const bool pressed = item->itemState & ODS_SELECTED;
	const bool disabled = item->itemState & ODS_DISABLED;
	COLORREF fill = pressed ? ColourSelected : ColourWhite;
	COLORREF border = ColourLine;
	COLORREF text = disabled ? ColourDisabled : ColourText;
	if (tab) {
		fill = current || pressed ? ColourSelected : ColourWhite;
		border = fill;
		text = current ? ColourText : ColourMuted;
	} else if (spec->look == WindowLookPrimary && !disabled) {
		fill = pressed ? ColourAccentPressed : ColourAccent;
		border = fill;
		text = ColourWhite;
	}
	RECT rect = item->rcItem;
	// The corners show what is behind the button: the sidebar and the panels are white.
	fillRect(
		item->hDC,
		&rect,
		tab || spec->id == WindowSearchButton || spec->id == WindowScheduleButton ||
				spec->id == WindowSonsButton
			? ColourWhite
			: ColourBackground
	);
	drawRoundedBox(item->hDC, &rect, fill, border);
	wchar_t label[WindowButtonTextLength];
	const int length = GetWindowTextW(item->hwndItem, label, WindowButtonTextLength);
	SelectObject(item->hDC, fonts[current ? WindowFontStrong : spec->font]);
	SetBkMode(item->hDC, TRANSPARENT);
	SetTextColor(item->hDC, text);
	RECT textRect = rect;
	textRect.left += tab ? WindowTabIndent : 0;
	DrawTextW(
		item->hDC,
		label,
		length,
		&textRect,
		(tab ? DT_LEFT : DT_CENTER) | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX
	);
	if ((item->itemState & ODS_FOCUS) && !(item->itemState & ODS_NOFOCUSRECT)) {
		InflateRect(&rect, -3, -3);
		SetTextColor(item->hDC, ColourText);
		DrawFocusRect(item->hDC, &rect);
	}
}

HBRUSH layout_colourControl(HWND control, HDC dc) {
	const WindowControlSpec *spec = findControl(control);
	const WindowLook look = spec ? spec->look : WindowLookPlain;
	const bool muted = look == WindowLookMuted || look == WindowLookMutedOnWhite;
	const bool failed = spec && spec->id == WindowStatusLabel && statusFailed;
	const COLORREF background =
		look == WindowLookOnWhite || look == WindowLookFramed || look == WindowLookMutedOnWhite
			? ColourWhite
			: ColourBackground;
	SetTextColor(dc, failed ? ColourError : muted ? ColourMuted : ColourText);
	SetBkColor(dc, background);
	SetDCBrushColor(dc, background);
	return GetStockObject(DC_BRUSH);
}

const WindowControlSpec *layout_getControls(size_t *count) {
	*count = sizeof controls / sizeof controls[0];
	return controls;
}
