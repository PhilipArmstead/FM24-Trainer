// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once


typedef enum JobCommand {
	JobNone,          // no "command=" line: the job is rejected
	JobTrainingTalks, // hold the training talk the plan picks with each player of the manager's club
} JobCommand;
