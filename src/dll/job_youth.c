// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "dll/cheat_youth.h"
#include "dll/job.h"

#include <stddef.h>


void job_setPerfectIntake(const Job *job) {
	char error[ProtocolResultLength - 16] = "";
	if (job->enabled == JobSwitchOff) {
		if (cheatYouth_disable(error, sizeof error)) {
			job_writeResult("ok: perfect youth intake off");
		} else {
			job_writeResult("error: %s", error);
		}
		return;
	}
	const size_t clubs = cheatYouth_enable(error, sizeof error);
	if (clubs) {
		job_writeResult("ok: perfect youth intake on for %zu club%s", clubs, clubs == 1 ? "" : "s");
	} else {
		job_writeResult("error: %s", error);
	}
}
