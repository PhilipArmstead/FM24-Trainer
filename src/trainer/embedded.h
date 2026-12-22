// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

// The DLL built into the trainer (resource IDR_TRAINER_DLL), and the copy of it that is injected:
// %LOCALAPPDATA%\TRAINER_DIRECTORY_NAME\TRAINER_DLL_NAME, with its log next to it.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <wchar.h>


// The extracted DLL's path; creates its directory. On failure, `error` says why.
bool embedded_getDllPath(wchar_t *out, size_t size, char *error, size_t errorSize);

// The same for the DLL's log, which may not exist yet.
bool embedded_getLogPath(wchar_t *out, size_t size, char *error, size_t errorSize);

// Writes the built-in DLL to `path` unless an identical copy is already there. On failure, `error`
// says why.
bool embedded_extract(const wchar_t *path, char *error, size_t errorSize);

// `path` holds exactly `bytes` afterwards: left alone if it already does, else replaced through a
// temporary file. A copy that fm.exe has loaded cannot be replaced. On failure, `error` says why.
bool embedded_write(
	const wchar_t *path,
	const void *bytes,
	size_t size,
	char *error,
	size_t errorSize
);
