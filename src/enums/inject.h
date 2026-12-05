// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once


enum InjectLimit {
	InjectLoadTimeoutMs = 30000, // a debugger may hold fm.exe on the DLL-load event meanwhile
};
