// SPDX-License-Identifier: GPL-3.0-or-later

// The trainer's window: the "Hold training talks" button, the youth intake and match experience
// checkboxes, the training schedule copy (team list and button), the "Predict match ending" button,
// the shout search (goal checkboxes, search and apply buttons, futures list), a status line and a
// results box.
#pragma once

#include <stdbool.h>
#include <wchar.h>
#include <windows.h>


// Shows the window and runs its message loop; returns the process exit code.
int window_run(HINSTANCE instance, int show);

// `utf8` as UTF-16 with CRLF line endings, as an edit control shows them; NULL if it isn't valid
// UTF-8 or memory runs out. Free it with free().
wchar_t *window_convertToDisplayText(const char *utf8);
