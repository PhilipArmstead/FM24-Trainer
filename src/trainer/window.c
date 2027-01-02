// SPDX-License-Identifier: GPL-3.0-or-later

#include "trainer/window.h"

#include "common/buffer.h"
#include "common/contract.h"
#include "common/match_search.h"
#include "common/training_schedule.h"
#include "common/vacancy.h"
#include "defines/window.h"
#include "enums/match.h"
#include "enums/protocol.h"
#include "enums/talks.h"
#include "enums/window.h"
#include "enums/youth_sons.h"
#include "trainer/client.h"
#include "trainer/embedded.h"
#include "trainer/layout.h"
#include "trainer/table.h"

#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
// After windows.h, which it needs.
#include <commctrl.h>
#include <objbase.h>
#include <shellapi.h>


static const wchar_t className[] = L"Fm24TrainerWindow";
// What runTalks hands to the window. One job runs at a time (both buttons are disabled meanwhile),
// and posting WindowTalksDone orders the write before the window reads it.
static TalkKind talksKind;
static ByteBuffer talksText;
static bool talksTextComplete;
// The same for the perfect intake switch (the checkbox is disabled meanwhile).
static bool intakeRequested;
static char intakeReply[ProtocolResultLength];
// The same for the match experience switch.
static bool experienceRequested;
static char experienceReply[ProtocolResultLength];
// The same for the sons (the button is disabled).
static uint32_t sonsWanted;
static char sonsReply[ProtocolResultLength];
// The same for the team list (one request at a time) and the copy (the button is disabled).
static bool teamsLoading;
static LRESULT teamsSelected = WindowNoTeam; // the team picked before the list was reloaded
static ByteBuffer teamsText;
static bool teamsTextComplete;
static uint32_t copyTeam;
static char copyReply[ProtocolResultLength];
// The same for the prediction (the button is disabled).
static char predictReply[ProtocolResultLength];
// The same for the shout search: one poll at a time, and the buttons are disabled meanwhile.
static char searchReply[ProtocolResultLength];
static bool searching;     // the poll timer runs
static bool polling;       // a poll is in flight
static uint32_t pollGoals; // the goals the last poll asked for
static bool pollStops;     // the poll in flight stops the search first
static bool pollSearching; // the poll in flight was asked for during the running search
static bool stopRequested; // stop once the poll in flight is back
static ByteBuffer pollText;
static bool pollTextComplete;
static ByteBuffer futuresText;           // the last list, whose details showDetails shows
static bool refilling;                   // the futures list is being refilled
static LPARAM detailed = WindowNoFuture; // the item data of the future whose details are shown
static uint32_t applyShout;
static uint32_t applyTick;
static char applyReply[ProtocolResultLength];
// The same as talksText for the vacancies (the button is disabled).
static ByteBuffer vacanciesText;
static bool vacanciesTextComplete;
// The same for the contract deals, and what they were asked for; its player stays, as the boxes are
// about him.
static ContractRequest dealsRequest;
static ByteBuffer dealsText;
static bool dealsTextComplete;

static LRESULT CALLBACK handleMessage(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
static void handleCommand(HWND window, int control, int code);
static LRESULT handleNotification(HWND window, const NMHDR *header);
static void openLog(HWND window);
static void enableTalks(HWND window, bool enabled);
static void startTalks(HWND window, TalkKind kind);
static DWORD WINAPI runTalks(LPVOID parameter);
static void showTalks(HWND window);
static void startIntake(HWND window);
static DWORD WINAPI runIntake(LPVOID parameter);
static void showIntakeResult(HWND window);
static void startExperience(HWND window);
static DWORD WINAPI runExperience(LPVOID parameter);
static void showExperienceResult(HWND window);
static void startSons(HWND window);
static DWORD WINAPI runSons(LPVOID parameter);
static void showSonsResult(HWND window);
static void startTeams(HWND window);
static DWORD WINAPI runTeams(LPVOID parameter);
static void showTeams(HWND window);
static void startCopy(HWND window);
static DWORD WINAPI runCopy(LPVOID parameter);
static void showCopyResult(HWND window);
static void startPrediction(HWND window);
static DWORD WINAPI runPrediction(LPVOID parameter);
static void showPrediction(HWND window);
static void startSearch(HWND window);
static DWORD WINAPI runSearchStart(LPVOID parameter);
static void showSearchStarted(HWND window);
static uint32_t readGoals(HWND window);
static void filterFutures(HWND window);
static void startPoll(HWND window, bool stop);
static DWORD WINAPI runPoll(LPVOID parameter);
static void showPoll(HWND window);
static void showFutures(HWND window, const char *list);
static void showDetails(HWND window);
static void nameSelectedShout(HWND window);
static bool isTalk(LPARAM data);
static void endSearching(HWND window);
static void startApply(HWND window);
static DWORD WINAPI runApply(LPVOID parameter);
static void showApplied(HWND window);
static void startVacancies(HWND window);
static DWORD WINAPI runVacancies(LPVOID parameter);
static void showVacancies(HWND window);
static void startDeals(HWND window);
static DWORD WINAPI runDeals(LPVOID parameter);
static void showDeals(HWND window);
static void showStatus(HWND window, const char *utf8);
static const char *skipOk(const char *reply);

int window_run(HINSTANCE instance, const int show) {
	const WNDCLASSW windowClass = {
		.lpfnWndProc = handleMessage,
		.hInstance = instance,
		.hCursor = LoadCursorW(NULL, IDC_ARROW),
		.lpszClassName = className,
	};
	(void)CoInitializeEx(NULL, COINIT_APARTMENTTHREADED); // what opens the log may need it
	if (!RegisterClassW(&windowClass)) {
		return 1;
	}
	HWND window = CreateWindowW(
		className,
		L"FM24 Trainer",
		WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
		CW_USEDEFAULT,
		CW_USEDEFAULT,
		WindowWidth,
		WindowHeight,
		NULL,
		NULL,
		instance,
		NULL
	);
	if (!window) {
		return 1;
	}
	ShowWindow(window, show);
	MSG message;
	while (GetMessageW(&message, NULL, 0, 0) > 0) {
		if (message.message == WM_KEYDOWN && message.wParam == VK_ESCAPE &&
				message.hwnd == GetDlgItem(window, WindowHelpBox)) {
			continue; // a multi-line edit control would close the window
		}
		if (!IsDialogMessageW(window, &message)) { // moves the focus with Tab
			TranslateMessage(&message);
			DispatchMessageW(&message);
		}
	}
	return (int)message.wParam;
}

wchar_t *window_convertToDisplayText(const char *utf8) {
	ByteBuffer crlf = {0};
	bool ok = true;
	for (const char *c = utf8; ok && *c; ++c) {
		ok = (*c != '\n' || (c > utf8 && c[-1] == '\r') || buffer_append(&crlf, "\r", 1)) &&
				 buffer_append(&crlf, c, 1);
	}
	const char *text = buffer_getString(&crlf);
	const int length = ok && crlf.length < INT_MAX
											 ? MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, -1, NULL, 0)
											 : 0;
	wchar_t *wide = length > 0 ? malloc((size_t)length * sizeof *wide) : NULL;
	if (wide &&
			MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, -1, wide, length) != length) {
		free(wide);
		wide = NULL;
	}
	buffer_free(&crlf);
	return wide;
}

static LRESULT CALLBACK
handleMessage(HWND window, const UINT message, const WPARAM wParam, const LPARAM lParam) {
	switch (message) {
		case WM_CREATE:
			layout_createControls(window);
			CheckDlgButton(window, WindowGoalResultCheckbox, BST_CHECKED);
			CheckDlgButton(window, WindowHaggleCheckbox, BST_CHECKED);
			return 0;
		case WM_SIZE: layout_placeControls(window); return 0;
		// NOLINTBEGIN(performance-no-int-to-ptr): how Windows passes these messages' parameters
		case WM_GETMINMAXINFO:
			((MINMAXINFO *)lParam)->ptMinTrackSize = (POINT){WindowMinWidth, WindowMinHeight};
			return 0;
		case WM_ERASEBKGND: layout_paintBackground(window, (HDC)wParam); return 1;
		case WM_DRAWITEM: layout_drawButton((const DRAWITEMSTRUCT *)lParam); return TRUE;
		case WM_CTLCOLORSTATIC: return (LRESULT)layout_colourControl((HWND)lParam, (HDC)wParam);
		case WM_SETCURSOR:
			if ((HWND)wParam == GetDlgItem(window, WindowStatusLabel) && layout_hasStatusError()) {
				SetCursor(LoadCursorW(NULL, IDC_HAND));
				return TRUE;
			}
			return DefWindowProcW(window, message, wParam, lParam);
		case WM_NOTIFY: return handleNotification(window, (const NMHDR *)lParam);
		// NOLINTEND(performance-no-int-to-ptr)
		case WM_COMMAND: handleCommand(window, LOWORD(wParam), HIWORD(wParam)); return 0;
		case WM_TIMER:
			if (wParam == WindowSearchTimer) {
				startPoll(window, false);
			}
			return 0;
		case WindowTalksDone: showTalks(window); return 0;
		case WindowIntakeDone: showIntakeResult(window); return 0;
		case WindowExperienceDone: showExperienceResult(window); return 0;
		case WindowSonsDone: showSonsResult(window); return 0;
		case WindowScheduleTeamsDone: showTeams(window); return 0;
		case WindowScheduleCopyDone: showCopyResult(window); return 0;
		case WindowPredictDone: showPrediction(window); return 0;
		case WindowSearchStarted: showSearchStarted(window); return 0;
		case WindowSearchPolled: showPoll(window); return 0;
		case WindowShoutApplied: showApplied(window); return 0;
		case WindowVacanciesDone: showVacancies(window); return 0;
		case WindowDealsDone: showDeals(window); return 0;
		case WM_DESTROY: PostQuitMessage(0); return 0;
		default: return DefWindowProcW(window, message, wParam, lParam);
	}
}

static void handleCommand(HWND window, const int control, const int code) {
	if (control == WindowScheduleTeamCombo && code == CBN_DROPDOWN) {
		startTeams(window);
	}
	if (code != BN_CLICKED) { // STN_CLICKED, the status label's, is the same
		return;
	}
	switch (control) {
		case WindowClubTab:
		case WindowTrainingTab:
		case WindowMatchTab:
		case WindowManagerTab:
		case WindowContractsTab:
		case WindowHelpTab:
			layout_showPage(window, (WindowPage)(control - WindowClubTab + WindowPageClub));
			break;
		case WindowStatusLabel: openLog(window); break;
		case WindowIntakeCheckbox: startIntake(window); break;
		case WindowExperienceCheckbox: startExperience(window); break;
		case WindowSonsButton: startSons(window); break;
		case WindowTalksButton: startTalks(window, TalkKindTraining); break;
		case WindowFormTalksButton: startTalks(window, TalkKindForm); break;
		case WindowScheduleButton: startCopy(window); break;
		case WindowPredictButton: startPrediction(window); break;
		case WindowSearchButton: startSearch(window); break;
		case WindowGoalResultCheckbox:
		case WindowGoalInjuriesCheckbox:
		case WindowGoalCardsCheckbox:
		case WindowGoalOpponentCheckbox:
		case WindowGoalRedsCheckbox: filterFutures(window); break;
		case WindowApplyButton: startApply(window); break;
		case WindowVacanciesButton: startVacancies(window); break;
		case WindowDealsButton: startDeals(window); break;
		default: break;
	}
}

static LRESULT handleNotification(HWND window, const NMHDR *header) {
	if (header->idFrom != WindowFuturesList) {
		return 0;
	}
	if (header->code == LVN_ITEMCHANGED && (((const NMLISTVIEW *)header)->uChanged & LVIF_STATE)) {
		nameSelectedShout(window);
		if (!refilling) {
			showDetails(window);
		}
	} else if (header->code == NM_CUSTOMDRAW) {
		NMLVCUSTOMDRAW *draw = (NMLVCUSTOMDRAW *)header;
		if (draw->nmcd.dwDrawStage == CDDS_PREPAINT) {
			return CDRF_NOTIFYITEMDRAW;
		}
		if (draw->nmcd.dwDrawStage == CDDS_ITEMPREPAINT && !draw->nmcd.lItemlParam) {
			draw->clrText = ColourMuted; // the No shout or No talk row
		}
	}
	return CDRF_DODEFAULT;
}

// Opens the DLL's log in the user's program for it, if the status bar shows an error.
static void openLog(HWND window) {
	if (!layout_hasStatusError()) {
		return;
	}
	wchar_t path[ProtocolPathLength];
	char reason[ProtocolResultLength];
	char line[ProtocolResultLength];
	if (!embedded_getLogPath(path, ProtocolPathLength, reason, sizeof reason)) {
		(void)snprintf(line, sizeof line, "error: %.*s", ProtocolResultLength - 8, reason);
		showStatus(window, line);
		return;
	}
	SHELLEXECUTEINFOW request = {
		.cbSize = sizeof request,
		.fMask = SEE_MASK_FLAG_NO_UI, // the status bar says what went wrong
		.hwnd = window,
		.lpFile = path,
		.nShow = SW_SHOWNORMAL,
	};
	if (!ShellExecuteExW(&request)) {
		const DWORD error = GetLastError();
		(void)snprintf(
			line,
			sizeof line,
			error == ERROR_FILE_NOT_FOUND ? "error: there is no log yet"
																		: "error: cannot open the log (Windows error %lu)",
			error
		);
		showStatus(window, line);
	}
}

static void enableTalks(HWND window, const bool enabled) {
	EnableWindow(GetDlgItem(window, WindowTalksButton), enabled);
	EnableWindow(GetDlgItem(window, WindowFormTalksButton), enabled);
}

static void startTalks(HWND window, const TalkKind kind) {
	enableTalks(window, false);
	talksKind = kind;
	layout_setStatus(
		window,
		kind == TalkKindForm ? L"Holding form talks; keep the game idle..."
												 : L"Holding training talks; keep the game idle..."
	);
	HANDLE thread = CreateThread(NULL, 0, runTalks, window, 0, NULL);
	if (!thread) {
		layout_setStatus(window, L"error: cannot start the talks");
		enableTalks(window, true);
		return;
	}
	CloseHandle(thread);
}

// Runs the job off the window's thread, so the window keeps responding, then hands over the text.
static DWORD WINAPI runTalks(LPVOID parameter) {
	ByteBuffer out = {0};
	talksTextComplete =
		talksKind == TalkKindForm ? client_holdFormTalks(&out) : client_holdTrainingTalks(&out);
	talksText = out;
	(void)PostMessageW(parameter, WindowTalksDone, 0, 0);
	return 0;
}

// Shows the result line as the status and, if the DLL wrote one, the table after it.
static void showTalks(HWND window) {
	char line[TalkLineLength];
	const char *at = table_readLine(buffer_getString(&talksText), line, sizeof line);
	showStatus(window, talksTextComplete && at ? line : "error: out of memory");
	at = talksTextComplete && at ? table_readLine(at, line, sizeof line) : NULL; // the column titles
	if (at) {
		HWND list = GetDlgItem(window, WindowTalksList);
		int row = 0;
		SendMessageW(list, WM_SETREDRAW, FALSE, 0);
		while ((at = table_readLine(at, line, sizeof line))) {
			const char *cells[TableTalkColumns];
			// The note after the table has a label of its own.
			if (line[0] != '*' && table_splitTalk(line, cells)) {
				table_setRow(list, row++, cells, TableTalkColumns, 0);
			}
		}
		table_truncate(list, row);
		SendMessageW(list, WM_SETREDRAW, TRUE, 0);
	}
	buffer_free(&talksText);
	enableTalks(window, true);
}

static void startIntake(HWND window) {
	HWND checkbox = GetDlgItem(window, WindowIntakeCheckbox);
	intakeRequested = IsDlgButtonChecked(window, WindowIntakeCheckbox) == BST_CHECKED;
	EnableWindow(checkbox, FALSE);
	layout_setStatus(
		window,
		intakeRequested ? L"Turning the perfect youth intake on; keep the game idle..."
										: L"Turning the perfect youth intake off; keep the game idle..."
	);
	HANDLE thread = CreateThread(NULL, 0, runIntake, window, 0, NULL);
	if (!thread) {
		(void)snprintf(intakeReply, sizeof intakeReply, "error: cannot start the switch");
		showIntakeResult(window);
		return;
	}
	CloseHandle(thread);
}

static DWORD WINAPI runIntake(LPVOID parameter) {
	client_setPerfectIntake(intakeRequested, intakeReply, sizeof intakeReply);
	(void)PostMessageW(parameter, WindowIntakeDone, 0, 0);
	return 0;
}

// Shows the switch's result; a failed switch puts the checkbox back.
static void showIntakeResult(HWND window) {
	showStatus(window, intakeReply);
	if (!client_hasSucceeded(intakeReply)) {
		CheckDlgButton(window, WindowIntakeCheckbox, intakeRequested ? BST_UNCHECKED : BST_CHECKED);
	}
	EnableWindow(GetDlgItem(window, WindowIntakeCheckbox), TRUE);
}

static void startExperience(HWND window) {
	experienceRequested = IsDlgButtonChecked(window, WindowExperienceCheckbox) == BST_CHECKED;
	EnableWindow(GetDlgItem(window, WindowExperienceCheckbox), FALSE);
	layout_setStatus(
		window,
		experienceRequested ? L"Turning the max match experience on; keep the game idle..."
												: L"Turning the max match experience off..."
	);
	HANDLE thread = CreateThread(NULL, 0, runExperience, window, 0, NULL);
	if (!thread) {
		(void)snprintf(experienceReply, sizeof experienceReply, "error: cannot start the switch");
		showExperienceResult(window);
		return;
	}
	CloseHandle(thread);
}

static DWORD WINAPI runExperience(LPVOID parameter) {
	client_setMatchExperience(experienceRequested, experienceReply, sizeof experienceReply);
	(void)PostMessageW(parameter, WindowExperienceDone, 0, 0);
	return 0;
}

// Shows the switch's result; a failed switch puts the checkbox back.
static void showExperienceResult(HWND window) {
	showStatus(window, experienceReply);
	if (!client_hasSucceeded(experienceReply)) {
		CheckDlgButton(
			window, WindowExperienceCheckbox, experienceRequested ? BST_UNCHECKED : BST_CHECKED
		);
	}
	EnableWindow(GetDlgItem(window, WindowExperienceCheckbox), TRUE);
}

static void startSons(HWND window) {
	sonsWanted = GetDlgItemInt(window, WindowSonsBox, NULL, FALSE); // 0 if it isn't a number
	if (sonsWanted < YouthSonsMin || sonsWanted > YouthSonsMax) {
		layout_setStatus(window, L"Type a number of sons from 1 to 25");
		return;
	}
	EnableWindow(GetDlgItem(window, WindowSonsButton), FALSE);
	layout_setStatus(window, L"Making your sons; keep the game idle...");
	HANDLE thread = CreateThread(NULL, 0, runSons, window, 0, NULL);
	if (!thread) {
		(void)snprintf(sonsReply, sizeof sonsReply, "error: cannot start making the sons");
		showSonsResult(window);
		return;
	}
	CloseHandle(thread);
}

static DWORD WINAPI runSons(LPVOID parameter) {
	client_makeSons(sonsWanted, sonsReply, sizeof sonsReply);
	(void)PostMessageW(parameter, WindowSonsDone, 0, 0);
	return 0;
}

static void showSonsResult(HWND window) {
	showStatus(window, sonsReply);
	EnableWindow(GetDlgItem(window, WindowSonsButton), TRUE);
}

// Reloads the team list each time it opens, so a change of club shows up.
static void startTeams(HWND window) {
	if (teamsLoading) {
		return;
	}
	HWND combo = GetDlgItem(window, WindowScheduleTeamCombo);
	const LRESULT selected = SendMessageW(combo, CB_GETCURSEL, 0, 0);
	teamsSelected =
		selected == CB_ERR ? WindowNoTeam : SendMessageW(combo, CB_GETITEMDATA, (WPARAM)selected, 0);
	SendMessageW(combo, CB_RESETCONTENT, 0, 0);
	const LRESULT loading = SendMessageW(combo, CB_ADDSTRING, 0, (LPARAM)L"Loading...");
	SendMessageW(combo, CB_SETITEMDATA, (WPARAM)loading, (LPARAM)WindowNoTeam);
	teamsLoading = true;
	HANDLE thread = CreateThread(NULL, 0, runTeams, window, 0, NULL);
	if (!thread) {
		teamsLoading = false;
		SendMessageW(combo, CB_RESETCONTENT, 0, 0);
		layout_setStatus(window, L"error: cannot load the teams");
		return;
	}
	CloseHandle(thread);
}

static DWORD WINAPI runTeams(LPVOID parameter) {
	ByteBuffer out = {0};
	teamsTextComplete = client_listScheduleTeams(&out);
	teamsText = out;
	(void)PostMessageW(parameter, WindowScheduleTeamsDone, 0, 0);
	return 0;
}

// Fills the list from the result line and the team lines after it, picking the team picked before.
static void showTeams(HWND window) {
	HWND combo = GetDlgItem(window, WindowScheduleTeamCombo);
	SendMessageW(combo, CB_RESETCONTENT, 0, 0);
	const char *text = buffer_getString(&teamsText);
	char line[ScheduleLineLength];
	const size_t replyLength = strcspn(text, "\r\n");
	(void)snprintf(line, sizeof line, "%.*s", (int)replyLength, text);
	showStatus(window, teamsTextComplete ? line : "error: out of memory");
	const char *at = teamsTextComplete && client_hasSucceeded(line) ? text + replyLength : NULL;
	while (at && (at = table_readLine(at, line, sizeof line))) {
		uint32_t index = 0;
		const char *label = NULL;
		wchar_t *wide = NULL;
		if (trainingSchedule_parseTeamLine(line, &index, &label) &&
				(wide = window_convertToDisplayText(label))) {
			const LRESULT item = SendMessageW(combo, CB_ADDSTRING, 0, (LPARAM)wide);
			SendMessageW(combo, CB_SETITEMDATA, (WPARAM)item, (LPARAM)index);
			if ((LRESULT)index == teamsSelected) {
				SendMessageW(combo, CB_SETCURSEL, (WPARAM)item, 0);
			}
			free(wide);
		}
	}
	if (SendMessageW(combo, CB_GETCURSEL, 0, 0) == CB_ERR) {
		SendMessageW(combo, CB_SETCURSEL, 0, 0);
	}
	buffer_free(&teamsText);
	teamsLoading = false;
}

static void startCopy(HWND window) {
	HWND combo = GetDlgItem(window, WindowScheduleTeamCombo);
	const LRESULT selected = SendMessageW(combo, CB_GETCURSEL, 0, 0);
	const LRESULT team =
		selected == CB_ERR ? WindowNoTeam : SendMessageW(combo, CB_GETITEMDATA, (WPARAM)selected, 0);
	if (team == WindowNoTeam || team == CB_ERR) {
		layout_setStatus(window, L"Pick a team first: open the team list");
		return;
	}
	copyTeam = (uint32_t)team;
	EnableWindow(GetDlgItem(window, WindowScheduleButton), FALSE);
	layout_setStatus(window, L"Copying the week to the rest of the season; keep the game idle...");
	HANDLE thread = CreateThread(NULL, 0, runCopy, window, 0, NULL);
	if (!thread) {
		(void)snprintf(copyReply, sizeof copyReply, "error: cannot start the copy");
		showCopyResult(window);
		return;
	}
	CloseHandle(thread);
}

static DWORD WINAPI runCopy(LPVOID parameter) {
	client_copySchedule(copyTeam, copyReply, sizeof copyReply);
	(void)PostMessageW(parameter, WindowScheduleCopyDone, 0, 0);
	return 0;
}

static void showCopyResult(HWND window) {
	showStatus(window, copyReply);
	EnableWindow(GetDlgItem(window, WindowScheduleButton), TRUE);
}

static void startPrediction(HWND window) {
	EnableWindow(GetDlgItem(window, WindowPredictButton), FALSE);
	layout_setStatus(window, L"Replaying the match...");
	HANDLE thread = CreateThread(NULL, 0, runPrediction, window, 0, NULL);
	if (!thread) {
		(void)snprintf(predictReply, sizeof predictReply, "error: cannot start the prediction");
		showPrediction(window);
		return;
	}
	CloseHandle(thread);
}

static DWORD WINAPI runPrediction(LPVOID parameter) {
	client_predictMatch(predictReply, sizeof predictReply);
	(void)PostMessageW(parameter, WindowPredictDone, 0, 0);
	return 0;
}

// The ending is too long for the status bar, so the page shows it; an error only goes in the bar.
static void showPrediction(HWND window) {
	const bool succeeded = client_hasSucceeded(predictReply);
	showStatus(window, succeeded ? "ok: match replayed to its end" : predictReply);
	wchar_t *text = succeeded ? window_convertToDisplayText(skipOk(predictReply)) : NULL;
	SetDlgItemTextW(window, WindowPredictionLabel, text ? text : WINDOW_PREDICTION_HINT);
	free(text);
	EnableWindow(GetDlgItem(window, WindowPredictButton), TRUE);
}

// Starts a search, or stops the one running.
static void startSearch(HWND window) {
	if (searching) {
		EnableWindow(GetDlgItem(window, WindowSearchButton), FALSE);
		layout_setStatus(window, L"Stopping the search...");
		startPoll(window, true);
		return;
	}
	EnableWindow(GetDlgItem(window, WindowSearchButton), FALSE);
	layout_setStatus(window, L"Starting the search...");
	HANDLE thread = CreateThread(NULL, 0, runSearchStart, window, 0, NULL);
	if (!thread) {
		(void)snprintf(searchReply, sizeof searchReply, "error: cannot start the search");
		showSearchStarted(window);
		return;
	}
	CloseHandle(thread);
}

static DWORD WINAPI runSearchStart(LPVOID parameter) {
	client_startSearch(searchReply, sizeof searchReply);
	(void)PostMessageW(parameter, WindowSearchStarted, 0, 0);
	return 0;
}

static void showSearchStarted(HWND window) {
	showStatus(window, searchReply);
	if (client_hasSucceeded(searchReply)) {
		table_truncate(GetDlgItem(window, WindowFuturesList), 0);
		buffer_free(&futuresText);
		nameSelectedShout(window);
		showDetails(window);
		searching = SetTimer(window, WindowSearchTimer, WindowSearchPollMs, NULL) != 0;
		SetDlgItemTextW(window, WindowSearchButton, searching ? L"Stop search" : L"Search");
	}
	EnableWindow(GetDlgItem(window, WindowSearchButton), TRUE);
}

// The ticked goals (MatchGoal bits).
static uint32_t readGoals(HWND window) {
	static const struct {
		int control;
		uint32_t goal;
	} goals[] = {
		{WindowGoalResultCheckbox, GoalBetterResult},
		{WindowGoalInjuriesCheckbox, GoalNoInjuries},
		{WindowGoalCardsCheckbox, GoalNoCards},
		{WindowGoalOpponentCheckbox, GoalOpponentInjury},
		{WindowGoalRedsCheckbox, GoalOpponentReds},
	};
	uint32_t ticked = 0;
	for (size_t i = 0; i < sizeof goals / sizeof goals[0]; ++i) {
		if (IsDlgButtonChecked(window, goals[i].control) == BST_CHECKED) {
			ticked |= goals[i].goal;
		}
	}
	return ticked;
}

// Lists the futures meeting the goals now ticked, if there has been a search.
static void filterFutures(HWND window) {
	if (searching || futuresText.length) {
		startPoll(window, false); // one in flight asks again when it is back
	}
}

// Asks for the search's state (stopping it first if `stop`); one request at a time.
static void startPoll(HWND window, const bool stop) {
	if (polling) {
		stopRequested = stopRequested || stop;
		return;
	}
	polling = true;
	pollStops = stop;
	pollGoals = readGoals(window);
	pollSearching = searching;
	HANDLE thread = CreateThread(NULL, 0, runPoll, window, 0, NULL);
	if (!thread) {
		polling = false;
		layout_setStatus(window, L"error: cannot ask for the search's state");
		return;
	}
	CloseHandle(thread);
}

static DWORD WINAPI runPoll(LPVOID parameter) {
	if (pollStops) {
		char reply[ProtocolResultLength];
		client_stopSearch(reply, sizeof reply);
	}
	ByteBuffer out = {0};
	pollTextComplete = client_pollSearch(pollGoals, &out);
	pollText = out;
	(void)PostMessageW(parameter, WindowSearchPolled, 0, 0);
	return 0;
}

// Shows the state line and the list; a search no longer running ends the polling.
static void showPoll(HWND window) {
	polling = false;
	if (searching && !pollSearching) { // about the search before this one
		buffer_free(&pollText);
		startPoll(window, stopRequested);
		stopRequested = false;
		return;
	}
	const char *text = buffer_getString(&pollText);
	char line[ProtocolResultLength];
	const size_t replyLength = strcspn(text, "\r\n");
	(void)snprintf(line, sizeof line, "%.*s", (int)replyLength, text);
	showStatus(window, pollTextComplete ? line : "error: out of memory");
	if (pollTextComplete && client_hasSucceeded(line)) {
		const bool changed = !table_hasSameList(text, buffer_getString(&futuresText));
		buffer_free(&futuresText);
		futuresText = pollText;
		pollText = (ByteBuffer){0};
		if (changed) {
			showFutures(window, buffer_getString(&futuresText) + replyLength);
		}
	}
	buffer_free(&pollText);
	if (searching && strncmp(line, "ok: searching", strlen("ok: searching")) != 0) {
		endSearching(window);
	} else if (stopRequested) {
		stopRequested = false;
		startPoll(window, true);
	}
	if (!polling && readGoals(window) != pollGoals) {
		startPoll(window, false);
	}
}

// Refills the list from its lines, keeping the selected future selected.
static void showFutures(HWND window, const char *list) {
	HWND futures = GetDlgItem(window, WindowFuturesList);
	const int selected = table_getSelected(futures);
	const LPARAM kept = selected < 0 ? 0 : table_getData(futures, selected);
	const LVITEMW unselected = {.stateMask = LVIS_SELECTED | LVIS_FOCUSED};
	const LVITEMW reselected = {
		.stateMask = LVIS_SELECTED | LVIS_FOCUSED,
		.state = LVIS_SELECTED | LVIS_FOCUSED,
	};
	refilling = true;
	SendMessageW(futures, WM_SETREDRAW, FALSE, 0);
	SendMessageW(futures, LVM_SETITEMSTATE, (WPARAM)-1, (LPARAM)&unselected);
	int row = 0;
	char line[MatchSearchLineLength];
	for (const char *at = list; (at = table_readLine(at, line, sizeof line));) {
		uint32_t shout = 0;
		uint32_t tick = 0;
		const char *text = NULL;
		const char *cells[TableFutureColumns];
		if (matchSearch_parseFuture(line, &shout, &tick, &text) &&
				table_splitFuture(line + (text - line), cells)) {
			const LPARAM data = (LPARAM)((shout << WindowFutureShoutShift) | tick);
			table_setRow(futures, row, cells, TableFutureColumns, data);
			if (selected >= 0 && data == kept) {
				SendMessageW(futures, LVM_SETITEMSTATE, (WPARAM)row, (LPARAM)&reselected);
			}
			++row;
		}
	}
	table_truncate(futures, row);
	SendMessageW(futures, WM_SETREDRAW, TRUE, 0);
	refilling = false;
	showDetails(window);
}

// Shows the selected future's statistics and events, or nothing if none is selected. A future's
// don't change while its search lasts, so they stay as they are (and scrolled) between polls.
static void showDetails(HWND window) {
	HWND futures = GetDlgItem(window, WindowFuturesList);
	const int selected = table_getSelected(futures);
	const LPARAM data = selected < 0 ? WindowNoFuture : table_getData(futures, selected);
	if (data == detailed) {
		return;
	}
	detailed = data;
	HWND details = GetDlgItem(window, WindowDetailsList);
	const char *at = data == WindowNoFuture ? NULL
																					: table_findDetails(
																							buffer_getString(&futuresText),
																							(uint32_t)((uint64_t)data >> WindowFutureShoutShift),
																							(uint32_t)((uint64_t)data & WindowFutureTickMask)
																						);
	SendMessageW(details, WM_SETREDRAW, FALSE, 0);
	int row = 0;
	char line[MatchSearchLineLength];
	const char *cells[TableDetailColumns];
	while (at && (at = table_readLine(at, line, sizeof line)) && table_splitDetail(line, cells)) {
		table_setRow(details, row++, cells, TableDetailColumns, 0);
	}
	table_truncate(details, row);
	SendMessageW(details, WM_SETREDRAW, TRUE, 0);
}

// Names the selected future's shout and time on the apply button. A talk is for the user to give in
// the game, so it is spelled out above the list instead.
static void nameSelectedShout(HWND window) {
	HWND futures = GetDlgItem(window, WindowFuturesList);
	const int selected = table_getSelected(futures);
	const LPARAM data = selected < 0 ? 0 : table_getData(futures, selected);
	wchar_t label[WindowButtonTextLength] = L"Apply shout";
	if (data) {
		wchar_t what[TalkTextLength] = L"";
		wchar_t time[WindowButtonTextLength / 4] = L"";
		ListView_GetItemText(futures, selected, 0, what, TalkTextLength);
		ListView_GetItemText(futures, selected, 1, time, WindowButtonTextLength / 4);
		if (isTalk(data)) {
			wchar_t talk[WindowTalkTextLength];
			(void)swprintf(talk, WindowTalkTextLength, L"Say to the whole team at %ls: %ls", time, what);
			SetDlgItemTextW(window, WindowPredictionLabel, talk);
			(void)swprintf(label, WindowButtonTextLength, L"Give this talk in the game");
		} else {
			(void)swprintf(label, WindowButtonTextLength, L"Apply %ls at %ls", what, time);
		}
	}
	SetDlgItemTextW(window, WindowApplyButton, label);
}

// Whether a futures list item's data is a team talk's.
static bool isTalk(const LPARAM data) {
	return (uint32_t)((uint64_t)data >> WindowFutureShoutShift) >= TalkFirstId;
}

static void endSearching(HWND window) {
	if (searching) {
		KillTimer(window, WindowSearchTimer);
		searching = false;
	}
	stopRequested = false;
	SetDlgItemTextW(window, WindowSearchButton, L"Search");
	EnableWindow(GetDlgItem(window, WindowSearchButton), TRUE);
}

// Queues the selected future's shout for its time (stopping any search first).
static void startApply(HWND window) {
	HWND futures = GetDlgItem(window, WindowFuturesList);
	const int selected = table_getSelected(futures);
	const LPARAM data = selected < 0 ? 0 : table_getData(futures, selected);
	if (isTalk(data)) {
		layout_setStatus(window, L"Give this talk yourself, on the game's team talk screen");
		return;
	}
	applyShout = (uint32_t)((uint64_t)data >> WindowFutureShoutShift);
	applyTick = (uint32_t)((uint64_t)data & WindowFutureTickMask);
	if (!applyShout) {
		layout_setStatus(window, L"Pick a future with a shout first");
		return;
	}
	EnableWindow(GetDlgItem(window, WindowApplyButton), FALSE);
	layout_setStatus(window, L"Applying the shout...");
	HANDLE thread = CreateThread(NULL, 0, runApply, window, 0, NULL);
	if (!thread) {
		(void)snprintf(applyReply, sizeof applyReply, "error: cannot apply the shout");
		showApplied(window);
		return;
	}
	CloseHandle(thread);
}

static DWORD WINAPI runApply(LPVOID parameter) {
	char reply[ProtocolResultLength];
	client_stopSearch(reply, sizeof reply); // a freeze could not pause the search's replays
	client_applyShout(applyShout, applyTick, applyReply, sizeof applyReply);
	(void)PostMessageW(parameter, WindowShoutApplied, 0, 0);
	return 0;
}

static void showApplied(HWND window) {
	showStatus(window, applyReply);
	EnableWindow(GetDlgItem(window, WindowApplyButton), TRUE);
}

static void startVacancies(HWND window) {
	EnableWindow(GetDlgItem(window, WindowVacanciesButton), FALSE);
	layout_setStatus(window, L"Checking the vacancies; keep the game idle...");
	HANDLE thread = CreateThread(NULL, 0, runVacancies, window, 0, NULL);
	if (!thread) {
		layout_setStatus(window, L"error: cannot start the check");
		EnableWindow(GetDlgItem(window, WindowVacanciesButton), TRUE);
		return;
	}
	CloseHandle(thread);
}

static DWORD WINAPI runVacancies(LPVOID parameter) {
	ByteBuffer out = {0};
	vacanciesTextComplete = client_listVacancies(&out);
	vacanciesText = out;
	(void)PostMessageW(parameter, WindowVacanciesDone, 0, 0);
	return 0;
}

// Shows the result line as the status and, unless it is an error, the vacancies after it.
static void showVacancies(HWND window) {
	char line[VacancyLineLength];
	const char *at = table_readLine(buffer_getString(&vacanciesText), line, sizeof line);
	const bool complete = vacanciesTextComplete && at;
	showStatus(window, complete ? line : "error: out of memory");
	if (complete && client_hasSucceeded(line)) {
		HWND list = GetDlgItem(window, WindowVacanciesList);
		int row = 0;
		SendMessageW(list, WM_SETREDRAW, FALSE, 0);
		while ((at = table_readLine(at, line, sizeof line))) {
			const char *cells[TableVacancyColumns];
			if (table_splitVacancy(line, cells)) {
				table_setRow(list, row++, cells, TableVacancyColumns, 0);
			}
		}
		table_truncate(list, row);
		SendMessageW(list, WM_SETREDRAW, TRUE, 0);
	}
	buffer_free(&vacanciesText);
	EnableWindow(GetDlgItem(window, WindowVacanciesButton), TRUE);
}

static void startDeals(HWND window) {
	BOOL isNumber = FALSE;
	const UINT fee = GetDlgItemInt(window, WindowFeeBox, &isNumber, FALSE);
	dealsRequest.haggle = IsDlgButtonChecked(window, WindowHaggleCheckbox) == BST_CHECKED;
	dealsRequest.release = IsDlgButtonChecked(window, WindowReleaseCheckbox) == BST_CHECKED;
	dealsRequest.fee = isNumber && fee <= ContractMaxFee ? fee : CONTRACT_USE_ESTIMATE;
	for (int i = 0; i < BonusCount; ++i) {
		char text[ContractSeasonLength] = "";
		(void)GetDlgItemTextA(window, WindowAppearancesBox + i, text, sizeof text);
		dealsRequest.seasons[i] = contract_parseSeason(text);
	}
	EnableWindow(GetDlgItem(window, WindowDealsButton), FALSE);
	layout_setStatus(window, L"Finding the cheapest deals; keep the game idle...");
	HANDLE thread = CreateThread(NULL, 0, runDeals, window, 0, NULL);
	if (!thread) {
		layout_setStatus(window, L"error: cannot start the search");
		EnableWindow(GetDlgItem(window, WindowDealsButton), TRUE);
		return;
	}
	CloseHandle(thread);
}

static DWORD WINAPI runDeals(LPVOID parameter) {
	ByteBuffer out = {0};
	dealsTextComplete = client_listContractDeals(&dealsRequest, &out);
	dealsText = out;
	(void)PostMessageW(parameter, WindowDealsDone, 0, 0);
	return 0;
}

// Fills the boxes with what the deals were found with.
static void showDealsRequest(HWND window, const ContractRequest *request) {
	dealsRequest.player = request->player;
	SetDlgItemInt(window, WindowFeeBox, request->fee, FALSE);
	EnableWindow(GetDlgItem(window, WindowFeeBox), TRUE);
	for (int i = 0; i < BonusCount; ++i) {
		char text[ContractSeasonLength];
		contract_formatSeason(request->seasons[i], text);
		SetDlgItemTextA(window, WindowAppearancesBox + i, text);
		EnableWindow(GetDlgItem(window, WindowAppearancesBox + i), TRUE);
	}
}

// What to do is too long for the status bar, so the page shows it. After an error the old deals go:
// they may be another player's, or of an earlier round.
static void showDeals(HWND window) {
	char line[ProtocolResultLength];
	ContractRequest request = {0};
	const char *at = table_readLine(buffer_getString(&dealsText), line, sizeof line);
	const bool complete = dealsTextComplete && at;
	const bool succeeded = complete && client_hasSucceeded(line);
	showStatus(window, succeeded ? "ok: deals found" : complete ? line : "error: out of memory");
	wchar_t *advice = succeeded ? window_convertToDisplayText(skipOk(line)) : NULL;
	SetDlgItemTextW(window, WindowDealsLabel, advice ? advice : WINDOW_DEALS_HINT);
	free(advice);
	HWND list = GetDlgItem(window, WindowDealsList);
	int row = 0;
	SendMessageW(list, WM_SETREDRAW, FALSE, 0);
	at = succeeded ? table_readLine(at, line, sizeof line) : NULL;
	if (at && contract_parseRequest(line, &request)) {
		showDealsRequest(window, &request);
	}
	while (at && (at = table_readLine(at, line, sizeof line))) {
		const char *cells[TableDealColumns];
		if (table_splitDeal(line, cells)) {
			table_setRow(list, row++, cells, TableDealColumns, 0);
		}
	}
	table_truncate(list, row);
	SendMessageW(list, WM_SETREDRAW, TRUE, 0);
	buffer_free(&dealsText);
	EnableWindow(GetDlgItem(window, WindowDealsButton), TRUE);
}

// Shows a UTF-8 result line as the status.
static void showStatus(HWND window, const char *utf8) {
	wchar_t *text = window_convertToDisplayText(skipOk(utf8));
	layout_setStatus(window, text ? text : L"error: out of memory");
	free(text);
}

// A result line without its "ok: ", which only the trainer needs.
static const char *skipOk(const char *reply) {
	return strncmp(reply, "ok: ", 4) == 0 ? reply + 4 : reply;
}
