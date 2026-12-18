// SPDX-License-Identifier: GPL-3.0-or-later

#include "trainer/window.h"

#include "common/buffer.h"
#include "common/training_schedule.h"
#include "enums/protocol.h"
#include "enums/window.h"
#include "trainer/client.h"

#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>


static const wchar_t className[] = L"Fm24TrainerWindow";
static const wchar_t introduction[] =
	L"Load a save and keep the game idle (not processing), then click Hold training talks.\r\n\r\n"
	L"The trainer loads its DLL into fm.exe and gives every player of your club the training talk\r\n"
	L"the game is predicted to accept, as the quick chat on the training screen would.\r\n\r\n"
	L"Perfect youth intake: while it is ticked, every club a human manages gets the most youth\r\n"
	L"intake players the game allows, all of the best quality tier, with PA 170-200, the best CA\r\n"
	L"for it, the best personality and hidden attributes, the late developer mark (the head of "
	L"youth\r\n"
	L"development then rates them on current ability) and a 5-star preview. Tick it before your\r\n"
	L"club's preview day (about three months before the intake): the number of players and their\r\n"
	L"tier are fixed then. It lasts until you untick it or the game exits; tick it again after\r\n"
	L"changing club.\r\n\r\n"
	L"Max match experience: while it is ticked, every player at a club a human manages has match\r\n"
	L"experience 150 (the top band) and ability cap tier 5 (no cap on CA growth), rewritten every "
	L"5\r\n"
	L"seconds while the game is idle. A player who leaves those clubs gets 1 for both. It lasts\r\n"
	L"until you untick it or the game exits; unticking it leaves the values as they are.\r\n\r\n"
	L"Copy week to rest of season: pick a team (opening the list loads the human clubs' teams),\r\n"
	L"then click the button. The team's training week of today is copied onto every later week up\r\n"
	L"to the end of its season, as the training calendar's paste would: the week's match sessions\r\n"
	L"are left out and the game fits each week around its own fixtures. Every later week's "
	L"schedule\r\n"
	L"is replaced.\r\n\r\n"
	L"Predict match ending: replays the match you are watching from its kick-off and every change\r\n"
	L"made so far (shouts, substitutions, team talks, yours and the AI's), and shows how it ends "
	L"if\r\n"
	L"nothing else changes: the score, cards and players injured off for each side. The trainer\r\n"
	L"records a match once its DLL is loaded, so click any button before kick-off (or the match "
	L"is\r\n"
	L"recorded from its next change). A replay takes a few seconds.";

// The text runTalks hands to the window, or NULL. One job runs at a time (the button is disabled
// meanwhile), and posting WindowTalksDone orders the write before the window reads it.
static wchar_t *finishedText;
// The same for the perfect intake switch (the checkbox is disabled meanwhile).
static bool intakeRequested;
static char intakeReply[ProtocolResultLength];
// The same for the match experience switch.
static bool experienceRequested;
static char experienceReply[ProtocolResultLength];
// The same for the team list (one request at a time) and the copy (the button is disabled).
static bool teamsLoading;
static LRESULT teamsSelected = WindowNoTeam; // the team picked before the list was reloaded
static ByteBuffer teamsText;
static bool teamsTextComplete;
static uint32_t copyTeam;
static char copyReply[ProtocolResultLength];
// The same for the prediction (the button is disabled).
static char predictReply[ProtocolResultLength];

static LRESULT CALLBACK handleMessage(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
static void createControls(HWND window);
static void layOutControls(HWND window);
static void startTalks(HWND window);
static DWORD WINAPI runTalks(LPVOID parameter);
static void showResult(HWND window, wchar_t *text);
static void startIntake(HWND window);
static DWORD WINAPI runIntake(LPVOID parameter);
static void showIntakeResult(HWND window);
static void startExperience(HWND window);
static DWORD WINAPI runExperience(LPVOID parameter);
static void showExperienceResult(HWND window);
static void startTeams(HWND window);
static DWORD WINAPI runTeams(LPVOID parameter);
static void showTeams(HWND window);
static void startCopy(HWND window);
static DWORD WINAPI runCopy(LPVOID parameter);
static void showCopyResult(HWND window);
static void startPrediction(HWND window);
static DWORD WINAPI runPrediction(LPVOID parameter);
static void showPrediction(HWND window);
static void showStatus(HWND window, const char *utf8);

int window_run(HINSTANCE instance, const int show) {
	const WNDCLASSW windowClass = {
		.lpfnWndProc = handleMessage,
		.hInstance = instance,
		.hCursor = LoadCursorW(NULL, IDC_ARROW),
		.hbrBackground = GetSysColorBrush(COLOR_BTNFACE),
		.lpszClassName = className,
	};
	if (!RegisterClassW(&windowClass)) {
		return 1;
	}
	HWND window = CreateWindowW(
		className,
		L"FM24 Trainer",
		WS_OVERLAPPEDWINDOW,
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
		TranslateMessage(&message);
		DispatchMessageW(&message);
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
		case WM_CREATE: createControls(window); return 0;
		case WM_SIZE: layOutControls(window); return 0;
		case WM_COMMAND:
			if (LOWORD(wParam) == WindowTalksButton && HIWORD(wParam) == BN_CLICKED) {
				startTalks(window);
			} else if (LOWORD(wParam) == WindowIntakeCheckbox && HIWORD(wParam) == BN_CLICKED) {
				startIntake(window);
			} else if (LOWORD(wParam) == WindowExperienceCheckbox && HIWORD(wParam) == BN_CLICKED) {
				startExperience(window);
			} else if (LOWORD(wParam) == WindowScheduleTeamCombo && HIWORD(wParam) == CBN_DROPDOWN) {
				startTeams(window);
			} else if (LOWORD(wParam) == WindowScheduleButton && HIWORD(wParam) == BN_CLICKED) {
				startCopy(window);
			} else if (LOWORD(wParam) == WindowPredictButton && HIWORD(wParam) == BN_CLICKED) {
				startPrediction(window);
			}
			return 0;
		case WindowTalksDone:
			showResult(window, finishedText);
			finishedText = NULL;
			return 0;
		case WindowIntakeDone: showIntakeResult(window); return 0;
		case WindowExperienceDone: showExperienceResult(window); return 0;
		case WindowScheduleTeamsDone: showTeams(window); return 0;
		case WindowScheduleCopyDone: showCopyResult(window); return 0;
		case WindowPredictDone: showPrediction(window); return 0;
		case WM_DESTROY: PostQuitMessage(0); return 0;
		default: return DefWindowProcW(window, message, wParam, lParam);
	}
}

static HWND createControl(
	HWND parent,
	const wchar_t *type,
	const wchar_t *text,
	const DWORD style,
	const int id
) {
	HWND control = CreateWindowExW(
		0,
		type,
		text,
		WS_CHILD | WS_VISIBLE | style,
		0,
		0,
		0,
		0,
		parent,
		(HMENU)(INT_PTR)id, // NOLINT(performance-no-int-to-ptr): how Windows takes a child's ID
		GetModuleHandleW(NULL),
		NULL
	);
	SendMessageW(control, WM_SETFONT, (WPARAM)GetStockObject(DEFAULT_GUI_FONT), TRUE);
	return control;
}

static void createControls(HWND window) {
	createControl(window, L"BUTTON", L"Hold training talks", BS_PUSHBUTTON, WindowTalksButton);
	createControl(window, L"BUTTON", L"Perfect youth intake", BS_AUTOCHECKBOX, WindowIntakeCheckbox);
	createControl(
		window, L"BUTTON", L"Max match experience", BS_AUTOCHECKBOX, WindowExperienceCheckbox
	);
	createControl(window, L"STATIC", L"", SS_LEFTNOWORDWRAP, WindowStatusLabel);
	createControl(
		window, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, WindowScheduleTeamCombo
	);
	createControl(
		window, L"BUTTON", L"Copy week to rest of season", BS_PUSHBUTTON, WindowScheduleButton
	);
	createControl(window, L"BUTTON", L"Predict match ending", BS_PUSHBUTTON, WindowPredictButton);
	HWND results = createControl(
		window,
		L"EDIT",
		introduction,
		WS_BORDER | WS_VSCROLL | WS_HSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL |
			ES_AUTOHSCROLL,
		WindowResultsBox
	);
	// The table lines up in columns, so it needs a fixed-width font. Kept for the process's life.
	HFONT font = CreateFontW(
		WindowFontHeight,
		0,
		0,
		0,
		FW_NORMAL,
		FALSE,
		FALSE,
		FALSE,
		DEFAULT_CHARSET,
		OUT_DEFAULT_PRECIS,
		CLIP_DEFAULT_PRECIS,
		CLEARTYPE_QUALITY,
		FIXED_PITCH | FF_MODERN,
		L"Consolas"
	);
	if (font) {
		SendMessageW(results, WM_SETFONT, (WPARAM)font, TRUE);
	}
}

static void layOutControls(HWND window) {
	RECT area;
	GetClientRect(window, &area);
	const int scheduleTop = WindowMargin * 2 + WindowButtonHeight;
	const int top = WindowMargin * 3 + WindowButtonHeight * 2;
	const int checkboxLeft = WindowMargin * 2 + WindowButtonWidth;
	MoveWindow(
		GetDlgItem(window, WindowScheduleTeamCombo),
		WindowMargin,
		scheduleTop + WindowButtonHeight / 8,
		WindowComboWidth,
		WindowComboListHeight,
		TRUE
	);
	MoveWindow(
		GetDlgItem(window, WindowScheduleButton),
		WindowMargin * 2 + WindowComboWidth,
		scheduleTop,
		WindowScheduleButtonWidth,
		WindowButtonHeight,
		TRUE
	);
	MoveWindow(
		GetDlgItem(window, WindowPredictButton),
		WindowMargin * 3 + WindowComboWidth + WindowScheduleButtonWidth,
		scheduleTop,
		WindowPredictButtonWidth,
		WindowButtonHeight,
		TRUE
	);
	const int experienceLeft = checkboxLeft + WindowCheckboxWidth + WindowMargin;
	const int statusLeft = experienceLeft + WindowCheckboxWidth + WindowMargin;
	MoveWindow(
		GetDlgItem(window, WindowTalksButton),
		WindowMargin,
		WindowMargin,
		WindowButtonWidth,
		WindowButtonHeight,
		TRUE
	);
	MoveWindow(
		GetDlgItem(window, WindowIntakeCheckbox),
		checkboxLeft,
		WindowMargin,
		WindowCheckboxWidth,
		WindowButtonHeight,
		TRUE
	);
	MoveWindow(
		GetDlgItem(window, WindowExperienceCheckbox),
		experienceLeft,
		WindowMargin,
		WindowCheckboxWidth,
		WindowButtonHeight,
		TRUE
	);
	MoveWindow(
		GetDlgItem(window, WindowStatusLabel),
		statusLeft,
		WindowMargin + WindowButtonHeight / 4,
		area.right - statusLeft - WindowMargin,
		WindowButtonHeight,
		TRUE
	);
	MoveWindow(
		GetDlgItem(window, WindowResultsBox),
		WindowMargin,
		top,
		area.right - WindowMargin * 2,
		area.bottom - top - WindowMargin,
		TRUE
	);
}

static void startTalks(HWND window) {
	EnableWindow(GetDlgItem(window, WindowTalksButton), FALSE);
	SetDlgItemTextW(window, WindowStatusLabel, L"Holding training talks; keep the game idle...");
	HANDLE thread = CreateThread(NULL, 0, runTalks, window, 0, NULL);
	if (!thread) {
		SetDlgItemTextW(window, WindowStatusLabel, L"error: cannot start the talks");
		EnableWindow(GetDlgItem(window, WindowTalksButton), TRUE);
		return;
	}
	CloseHandle(thread);
}

// Runs the job off the window's thread, so the window keeps responding, then hands over the text.
static DWORD WINAPI runTalks(LPVOID parameter) {
	HWND window = parameter;
	ByteBuffer out = {0};
	wchar_t *text =
		client_holdTrainingTalks(&out) ? window_convertToDisplayText(buffer_getString(&out)) : NULL;
	buffer_free(&out);
	finishedText = text;
	(void)PostMessageW(window, WindowTalksDone, 0, 0);
	return 0;
}

// Shows the result line as the status and the rest (the table) in the box; takes `text`.
static void showResult(HWND window, wchar_t *text) {
	if (!text) {
		SetDlgItemTextW(window, WindowStatusLabel, L"error: out of memory");
	} else {
		wchar_t *rest = wcsstr(text, L"\r\n");
		if (rest) {
			*rest = 0;
			rest += 2;
			rest += wcsncmp(rest, L"\r\n", 2) == 0 ? 2 : 0;
			SetDlgItemTextW(window, WindowResultsBox, rest);
		}
		SetDlgItemTextW(window, WindowStatusLabel, text);
		free(text);
	}
	EnableWindow(GetDlgItem(window, WindowTalksButton), TRUE);
}

static void startIntake(HWND window) {
	HWND checkbox = GetDlgItem(window, WindowIntakeCheckbox);
	intakeRequested = IsDlgButtonChecked(window, WindowIntakeCheckbox) == BST_CHECKED;
	EnableWindow(checkbox, FALSE);
	SetDlgItemTextW(
		window,
		WindowStatusLabel,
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
	SetDlgItemTextW(
		window,
		WindowStatusLabel,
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
		SetDlgItemTextW(window, WindowStatusLabel, L"error: cannot load the teams");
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
	for (const char *at = text + replyLength;
		teamsTextComplete && client_hasSucceeded(line) && *at;) {
		at += strspn(at, "\r\n");
		const size_t length = strcspn(at, "\r\n");
		char team[ScheduleLineLength];
		uint32_t index = 0;
		const char *label = NULL;
		wchar_t *wide = NULL;
		if (length && length < sizeof team) {
			memcpy(team, at, length);
			team[length] = 0;
			if (trainingSchedule_parseTeamLine(team, &index, &label) &&
					(wide = window_convertToDisplayText(label))) {
				const LRESULT item = SendMessageW(combo, CB_ADDSTRING, 0, (LPARAM)wide);
				SendMessageW(combo, CB_SETITEMDATA, (WPARAM)item, (LPARAM)index);
				if ((LRESULT)index == teamsSelected) {
					SendMessageW(combo, CB_SETCURSEL, (WPARAM)item, 0);
				}
				free(wide);
			}
		}
		at += length;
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
		SetDlgItemTextW(window, WindowStatusLabel, L"Pick a team first: open the team list");
		return;
	}
	copyTeam = (uint32_t)team;
	EnableWindow(GetDlgItem(window, WindowScheduleButton), FALSE);
	SetDlgItemTextW(
		window, WindowStatusLabel, L"Copying the week to the rest of the season; keep the game idle..."
	);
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
	SetDlgItemTextW(window, WindowStatusLabel, L"Replaying the match...");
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

// The line is longer than the status label, so the box shows it too.
static void showPrediction(HWND window) {
	showStatus(window, predictReply);
	wchar_t *text = window_convertToDisplayText(predictReply);
	if (text) {
		SetDlgItemTextW(window, WindowResultsBox, text);
		free(text);
	}
	EnableWindow(GetDlgItem(window, WindowPredictButton), TRUE);
}

// Shows a UTF-8 result line as the status.
static void showStatus(HWND window, const char *utf8) {
	wchar_t *text = window_convertToDisplayText(utf8);
	SetDlgItemTextW(window, WindowStatusLabel, text ? text : L"error: out of memory");
	free(text);
}
