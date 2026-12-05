// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

// The DLL's log file (TRAINER_LOG_FILE next to the DLL), timestamped and flushed per line. Until
// log_open succeeds, messages are dropped.
#pragma once

#include <wchar.h>


void log_open(const wchar_t *directory);

void log_message(const char *format, ...) __attribute__((format(printf, 1, 2)));
