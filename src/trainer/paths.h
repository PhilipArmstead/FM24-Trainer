// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

// UTF-16 path helpers.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <wchar.h>


// `directory` + "\" + `name`.
bool paths_join(wchar_t *out, size_t size, const wchar_t *directory, const wchar_t *name);

// UTF-8 for job messages; false if it doesn't fit or `text` isn't valid UTF-16.
bool paths_convertToUtf8(const wchar_t *text, char *out, size_t size);
