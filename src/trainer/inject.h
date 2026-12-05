// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

// Loading the DLL into the running fm.exe.
#pragma once

#include <stdbool.h>
#include <stddef.h>


// Extracts the built-in DLL (see embedded.h) and loads it into fm.exe with CreateRemoteThread +
// LoadLibraryW. On failure, `error` says why.
bool inject_loadDll(char *error, size_t errorSize);

// The process ID of the running fm.exe, or 0 if it isn't running.
unsigned long inject_findGame(void);
