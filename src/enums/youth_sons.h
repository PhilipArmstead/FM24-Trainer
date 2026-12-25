// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once


enum YouthSons {
	YouthSonsMin = 1,
	YouthSonsMax = 25,       // the most players an intake has
	YouthSonsCapacity = 64,  // stored newgens handled; more means they were misread
	YouthSonsTreeDepth = 64, // map nodes followed; more means it was misread
};

typedef enum YouthSonsOutcome {
	YouthSonsOk,
	YouthSonsNoIntake,   // the club has no stored newgens: it is not between preview and intake day
	YouthSonsUnreadable, // the game's memory is not laid out as expected; nothing was changed
} YouthSonsOutcome;
