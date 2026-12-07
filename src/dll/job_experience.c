// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "dll/cheat_experience.h"
#include "dll/job.h"

#include <stddef.h>


void job_setMatchExperience(const Job *job) {
	if (job->enabled == JobSwitchOff) {
		cheatExperience_disable();
		job_writeResult("ok: max match experience off");
		return;
	}
	char error[ProtocolResultLength - 16] = "";
	const size_t players = cheatExperience_enable(error, sizeof error);
	if (players) {
		job_writeResult(
			"ok: max match experience on for %zu player%s", players, players == 1 ? "" : "s"
		);
	} else {
		job_writeResult("error: %s", error);
	}
}
