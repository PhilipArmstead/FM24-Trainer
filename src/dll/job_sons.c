// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "dll/cheat_sons.h"
#include "dll/job.h"

#include <stddef.h>


void job_makeSons(const Job *job) {
	char error[ProtocolResultLength - 16] = "";
	YouthSonsResult result = {0};
	if (!cheatSons_make(job->sons, &result, error, sizeof error)) {
		job_writeResult("error: %s", error);
		return;
	}
	const size_t sons = result.before + result.added;
	job_writeResult(
		"ok: %zu of the %zu intake players %s your son%s: %zu already, %zu added%s",
		sons,
		result.players,
		sons == 1 ? "is" : "are",
		sons == 1 ? "" : "s",
		result.before,
		result.added,
		sons < job->sons ? "; no other can be" : ""
	);
}
