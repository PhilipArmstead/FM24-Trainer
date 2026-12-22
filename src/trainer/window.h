// SPDX-License-Identifier: GPL-3.0-or-later

// The trainer's window: what its controls do. trainer/layout.h has how they look.
#pragma once

#include <stdbool.h>
#include <wchar.h>
#include <windows.h>


// Shows the window and runs its message loop; returns the process exit code.
int window_run(HINSTANCE instance, int show);

// `utf8` as UTF-16 with CRLF line endings, as an edit control shows them; NULL if it isn't valid
// UTF-8 or memory runs out. Free it with free().
wchar_t *window_convertToDisplayText(const char *utf8);
