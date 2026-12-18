// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/buffer.h"
#include "common/match_prediction.h"
#include "dll/job.h"
#include "dll/match.h"
#include "dll/match_record.h"
#include "enums/match.h"


void job_predictMatch(const Job *job) {
	(void)job;
	if (!matchRecord_enable()) {
		job_writeResult("error: cannot install the match recorder; see the log");
		return;
	}
	ByteBuffer record = {0};
	MatchPrediction prediction = {0};
	if (!matchRecord_copy(&record, &prediction.recordTick, &prediction.changes)) {
		job_writeResult(
			"error: no watched match recorded yet. The recorder is on: it records a match from its "
			"kick-off, or from its next change if it has already started"
		);
	} else if (!match_playToEnd(&record, &prediction)) {
		job_writeResult("error: the match record does not load; see the log");
	} else {
		char line[MatchPredictLineLength];
		matchPrediction_formatResult(&prediction, line, sizeof line);
		job_writeResult("%s", line);
	}
	buffer_free(&record);
}
