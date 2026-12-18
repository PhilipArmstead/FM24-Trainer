// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "dll/job.h"
#include "dll/match_record.h"
#include "dll/match_shout.h"
#include "enums/protocol.h"


void job_injectShout(const Job *job) {
	// The recorder's hook stamps the shout's tick; without it the shout would apply at once.
	if (!matchRecord_enable()) {
		job_writeResult("error: cannot install the match recorder; see the log");
		return;
	}
	char line[ProtocolResultLength];
	(void)matchShout_queue(job->shout, job->delay, line, sizeof line);
	job_writeResult("%s", line);
}
