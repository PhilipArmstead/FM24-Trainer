// SPDX-License-Identifier: GPL-3.0-or-later

// FM24 Trainer: drives the DLL it carries inside the running fm.exe, injecting it when needed.

#include "trainer/window.h"

#include <windows.h>


// The name and signature Windows requires (declared in winbase.h).
// NOLINTNEXTLINE(readability-identifier-naming,readability-non-const-parameter)
int WINAPI wWinMain(HINSTANCE instance, HINSTANCE previous, PWSTR commandLine, const int show) {
	(void)previous;
	(void)commandLine;
	return window_run(instance, show);
}
