// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/match_prediction.h"
#include "dll/freeze.h"
#include "dll/game.h"
#include "dll/job.h"
#include "dll/match.h"
#include "dll/match_pause.h"
#include "dll/match_record.h"
#include "enums/match.h"
#include "enums/protocol.h"


void job_predictMatch(const Job *job) {
	(void)job;
	char line[ProtocolResultLength];
	if (!matchRecord_enable(line, sizeof line)) {
		job_writeResult("error: %s", line);
		return;
	}
	game_initThread();
	uint8_t *match = NULL;
	MatchPrediction prediction = {0};
	uint64_t generation = 0;
	switch (matchPause_copy(&match, &prediction, &generation)) {
		case MatchPauseOk: break;
		case MatchPauseNoRecord:
			job_writeResult(
				"error: no watched match recorded yet. The recorder is on: it records a match from its "
				"kick-off, or from its next change if it has already started"
			);
			return;
		case MatchPauseNotLoaded:
			job_writeResult("error: the match record does not load; see the log");
			return;
		case MatchPauseTimedOut:
			job_writeResult("error: the replay up to the latest change took too long");
			return;
	}
	freeze_hold(); // the replay never blocks in the kernel, so a freeze could not pause this thread
	match_run(match, MatchNoTick);
	match_read(match, &prediction);
	match_delete(match);
	freeze_release();
	matchPrediction_formatResult(&prediction, line, sizeof line);
	job_writeResult("%s", line);
}
