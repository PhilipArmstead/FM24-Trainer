// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/buffer.h"
#include "common/match_prediction.h"
#include "dll/job.h"
#include "dll/log.h"
#include "dll/match.h"
#include "dll/match_record.h"
#include "dll/parallel.h"
#include "enums/match.h"
#include "enums/parallel.h"
#include "enums/protocol.h"

#include <windows.h>


// The mid-match check's copies, each played to the end on its own thread.
typedef struct Copies {
	uint8_t *matches[ParallelMaxThreads];
	MatchPrediction endings[ParallelMaxThreads];
} Copies;

static void checkMidMatch(ByteBuffer *record, const MatchPrediction *full, MatchCheck *check);
static void playCopy(void *context, size_t index);

void job_predictMatch(const Job *job) {
	(void)job;
	if (!matchRecord_enable()) {
		job_writeResult("error: cannot install the match recorder; see the log");
		return;
	}
	ByteBuffer record = {0};
	MatchPrediction prediction = {0};
	const ULONGLONG start = GetTickCount64();
	if (!matchRecord_copy(&record, &prediction.recordTick, &prediction.changes)) {
		job_writeResult(
			"error: no watched match recorded yet. The recorder is on: it records a match from its "
			"kick-off, or from its next change if it has already started"
		);
	} else if (!match_playToEnd(&record, &prediction)) {
		job_writeResult("error: the match record does not load; see the log");
	} else {
		MatchCheck check = {.fullMs = (unsigned)(GetTickCount64() - start)};
		checkMidMatch(&record, &prediction, &check);
		char line[ProtocolResultLength];
		char tail[ProtocolResultLength];
		matchPrediction_formatResult(&prediction, line, sizeof line);
		matchPrediction_formatCheck(&check, tail, sizeof tail);
		log_message("%s%s", line, tail);
		job_writeResult("%s%s", line, tail);
	}
	buffer_free(&record);
}

// Pauses the record's match at its latest change, copies it once per thread (one after another,
// so the game's copy only ever reads it alone) and plays the copies on together; each should end
// exactly as the full replay did.
static void checkMidMatch(ByteBuffer *record, const MatchPrediction *full, MatchCheck *check) {
	ULONGLONG start = GetTickCount64();
	uint8_t *paused = match_load(record);
	if (!paused) {
		return;
	}
	check->fromTick = full->recordTick == (uint32_t)MatchNoTick ? 0 : full->recordTick;
	match_run(paused, (int32_t)check->fromTick);
	check->pauseMs = (unsigned)(GetTickCount64() - start);
	start = GetTickCount64();
	static Copies copies; // big, and jobs run one at a time
	const unsigned threads = parallel_getThreadCount();
	check->copies = threads > 1 ? threads : 2; // at least two at once, to test running together
	for (unsigned i = 0; i < check->copies; ++i) {
		copies.matches[i] = match_copy(paused);
	}
	match_delete(paused);
	check->threads = check->copies < threads ? check->copies : threads;
	if (!parallel_run(playCopy, &copies, check->copies)) {
		check->copies = 0;
	}
	for (unsigned i = 0; i < check->copies; ++i) {
		check->agreeing += copies.matches[i] && matchPrediction_isSameEnding(&copies.endings[i], full);
	}
	for (unsigned i = 0; i < (unsigned)ParallelMaxThreads; ++i) {
		if (copies.matches[i]) {
			match_delete(copies.matches[i]);
			copies.matches[i] = NULL;
		}
	}
	check->copiesMs = (unsigned)(GetTickCount64() - start);
}

static void playCopy(void *context, const size_t index) {
	Copies *copies = context;
	if (copies->matches[index]) {
		match_run(copies->matches[index], MatchNoTick);
		match_read(copies->matches[index], &copies->endings[index]);
	}
}
