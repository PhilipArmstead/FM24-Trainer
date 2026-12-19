// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/buffer.h"
#include "common/files.h"
#include "dll/job.h"
#include "dll/match_record.h"
#include "dll/match_search.h"
#include "enums/protocol.h"


void job_startSearch(const Job *job) {
	if (!matchRecord_enable()) {
		job_writeResult("error: cannot install the match recorder; see the log");
		return;
	}
	char line[ProtocolResultLength];
	(void)matchSearch_start(job->goals, line, sizeof line);
	job_writeResult("%s", line);
}

void job_pollSearch(const Job *job) {
	char line[ProtocolResultLength];
	ByteBuffer list = {0};
	matchSearch_poll(line, sizeof line, &list);
	if (list.length && !files_write(job->output, list.data, list.length)) {
		job_writeResult("error: cannot write the search's list");
	} else {
		job_writeResult("%s", line);
	}
	buffer_free(&list);
}

void job_stopSearch(const Job *job) {
	(void)job;
	char line[ProtocolResultLength];
	matchSearch_stop(line, sizeof line);
	job_writeResult("%s", line);
}
