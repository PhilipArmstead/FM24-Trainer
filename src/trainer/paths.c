// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "trainer/paths.h"

#include <limits.h>
#include <stdio.h>
#include <windows.h>


bool paths_join(wchar_t *out, const size_t size, const wchar_t *directory, const wchar_t *name) {
	const int written = swprintf(out, size, L"%ls\\%ls", directory, name);
	return written > 0 && (size_t)written < size;
}

bool paths_convertToUtf8(const wchar_t *text, char *out, const size_t size) {
	return size > 0 && size <= INT_MAX &&
				 WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text, -1, out, (int)size, NULL, NULL) >
					 0;
}
