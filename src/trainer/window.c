// SPDX-License-Identifier: GPL-3.0-or-later

#include "trainer/window.h"

#include "common/buffer.h"
#include "enums/protocol.h"
#include "enums/window.h"
#include "trainer/client.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>


static const wchar_t className[] = L"Fm24TrainerWindow";
static const wchar_t introduction[] =
	L"Load a save and keep the game idle (not processing), then click Hold training talks.\r\n\r\n"
	L"The trainer loads its DLL into fm.exe and gives every player of your club the training talk "
	L"the game is predicted to accept, as the quick chat on the training screen would.\r\n\r\n"
	L"Perfect youth intake: while it is ticked, every club a human manages gets the most youth "
	L"intake players the game allows, all of the best quality tier, with PA 170-200, the best CA "
	L"for it, the best personality and hidden attributes, the late developer mark (the head of youth "
	L"development then rates them on current ability) and a 5-star preview. Tick it before your "
	L"club's preview day (about three months before the intake): the number of players and their "
	L"tier are fixed then. It lasts until you untick it or the game exits; tick it again after "
	L"changing club.\r\n\r\n"
	L"Max match experience: while it is ticked, every player at a club a human manages has match "
	L"experience 150 (the top band) and ability cap tier 5 (no cap on CA growth), rewritten every 5 "
	L"seconds while the game is idle. A player who leaves those clubs gets 1 for both. It lasts "
	L"until you untick it or the game exits; unticking it leaves the values as they are.";

// The text runTalks hands to the window, or NULL. One job runs at a time (the button is disabled
// meanwhile), and posting WindowTalksDone orders the write before the window reads it.
static wchar_t *finishedText;
// The same for the perfect intake switch (the checkbox is disabled meanwhile).
static bool intakeRequested;
static char intakeReply[ProtocolResultLength];
// The same for the match experience switch.
static bool experienceRequested;
static char experienceReply[ProtocolResultLength];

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
			}
			return 0;
		case WindowTalksDone:
			showResult(window, finishedText);
			finishedText = NULL;
			return 0;
		case WindowIntakeDone: showIntakeResult(window); return 0;
		case WindowExperienceDone: showExperienceResult(window); return 0;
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
	const int top = WindowMargin * 2 + WindowButtonHeight;
	const int checkboxLeft = WindowMargin * 2 + WindowButtonWidth;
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
	wchar_t *text = window_convertToDisplayText(intakeReply);
	SetDlgItemTextW(window, WindowStatusLabel, text ? text : L"error: out of memory");
	free(text);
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
	wchar_t *text = window_convertToDisplayText(experienceReply);
	SetDlgItemTextW(window, WindowStatusLabel, text ? text : L"error: out of memory");
	free(text);
	if (!client_hasSucceeded(experienceReply)) {
		CheckDlgButton(
			window, WindowExperienceCheckbox, experienceRequested ? BST_UNCHECKED : BST_CHECKED
		);
	}
	EnableWindow(GetDlgItem(window, WindowExperienceCheckbox), TRUE);
}
