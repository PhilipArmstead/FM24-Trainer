// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

// The trainer's DLL, inside fm.exe. On load it checks the game build, then a worker thread serves
// jobs on the trainer pipe, one at a time (see defines/protocol.h and job.h). Jobs must only be
// submitted while the game is idle.

#include "defines/protocol.h"
#include "dll/game.h"
#include "dll/job.h"
#include "dll/log.h"
#include "dll/match_record.h"
#include "enums/protocol.h"

#include <string.h>
#include <wchar.h>
#include <windows.h>


static wchar_t directory[ProtocolPathLength]; // where the DLL and its log live

// NOLINTNEXTLINE(readability-identifier-naming): the name Windows looks for
BOOL WINAPI DllMain(HINSTANCE module, DWORD reason, LPVOID reserved);

static void runJob(char *text);
static void serveJob(HANDLE pipe);
static DWORD WINAPI runWorker(LPVOID parameter);
static void setDirectory(HINSTANCE module);

// Runs under the loader lock: anything more than starting the worker can deadlock.
// NOLINTNEXTLINE(readability-identifier-naming)
BOOL WINAPI DllMain(HINSTANCE module, const DWORD reason, LPVOID reserved) {
	(void)reserved;
	if (reason != DLL_PROCESS_ATTACH) {
		return TRUE;
	}
	DisableThreadLibraryCalls(module);
	HANDLE thread = CreateThread(NULL, 0, runWorker, module, 0, NULL);
	if (!thread) {
		OutputDebugStringW(L"fm24-trainer: cannot start the job thread");
		return FALSE;
	}
	CloseHandle(thread);
	return TRUE;
}

static void runJob(char *text) {
	Job job;
	if (!job_parse(text, &job)) {
		job_writeResult("error: cannot read the job; see the log");
		return;
	}
	switch (job.command) {
		case JobNone: break; // job_parse rejects it
		case JobTrainingTalks: job_holdTrainingTalks(&job); break;
		case JobFormTalks: job_holdFormTalks(&job); break;
		case JobPerfectIntake: job_setPerfectIntake(&job); break;
		case JobMatchExperience: job_setMatchExperience(&job); break;
		case JobScheduleTeams: job_listScheduleTeams(&job); break;
		case JobScheduleCopy: job_copySchedule(&job); break;
		case JobPredictMatch: job_predictMatch(&job); break;
		case JobInjectShout: job_injectShout(&job); break;
		case JobSearchStart: job_startSearch(&job); break;
		case JobSearchPoll: job_pollSearch(&job); break;
		case JobSearchStop: job_stopSearch(&job); break;
		case JobMakeSons: job_makeSons(&job); break;
		case JobVacancies: job_listVacancies(&job); break;
		case JobContractDeals: job_planContract(&job); break;
	}
}

// Reads one job message from a connected trainer, runs it and replies with its result line.
static void serveJob(HANDLE pipe) {
	static char text[ProtocolJobLength + 1];
	DWORD length = 0;
	if (!ReadFile(pipe, text, ProtocolJobLength, &length, NULL)) {
		const DWORD error = GetLastError();
		log_message("cannot read the job (Windows error %lu)", error);
		if (error != ERROR_MORE_DATA) {
			return;
		}
		job_writeResult("error: the job is too long");
	} else if (memchr(text, 0, length)) {
		log_message("the job contains a NUL byte");
		job_writeResult("error: cannot read the job; see the log");
	} else {
		text[length] = 0;
		runJob(text);
	}
	const char *result = job_takeResult();
	if (!result[0]) {
		result = "error: the job reported no result; see the log";
	}
	DWORD written = 0;
	const DWORD size = (DWORD)strlen(result);
	if (!WriteFile(pipe, result, size, &written, NULL) || written != size) {
		log_message("cannot send the job result (Windows error %lu): %s", GetLastError(), result);
	}
}

static DWORD WINAPI runWorker(LPVOID parameter) {
	setDirectory(parameter);
	log_open(directory);
	if (!game_init()) {
		return 1;
	}
	// The recorder only sees changes applied after it is in, so it goes in as soon as possible; if it
	// can't, predict_match tries again.
	char error[ProtocolResultLength];
	(void)matchRecord_enable(error, sizeof error);
	// One instance: trainers queue for it. FILE_FLAG_FIRST_PIPE_INSTANCE keeps a second copy of
	// this version (loaded from another folder) from serving the same pipe.
	HANDLE pipe = CreateNamedPipeW(
		TRAINER_PIPE_NAME,
		PIPE_ACCESS_DUPLEX | FILE_FLAG_FIRST_PIPE_INSTANCE,
		PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS,
		1,
		ProtocolResultLength,
		ProtocolJobLength,
		0,
		NULL
	);
	if (pipe == INVALID_HANDLE_VALUE) {
		log_message(
			"cannot create the job pipe (Windows error %lu); is this version already loaded from "
			"another folder?",
			GetLastError()
		);
		return 1;
	}
	log_message("ready; waiting for jobs");
	while (ConnectNamedPipe(pipe, NULL) || GetLastError() == ERROR_PIPE_CONNECTED) {
		serveJob(pipe);
		(void)FlushFileBuffers(pipe); // until the trainer has read the result (or has gone)
		if (!DisconnectNamedPipe(pipe)) {
			break;
		}
	}
	log_message("job loop stopped (Windows error %lu)", GetLastError());
	CloseHandle(pipe);
	return 1;
}

static void setDirectory(HINSTANCE module) {
	const DWORD length = GetModuleFileNameW(module, directory, ProtocolPathLength);
	if (length == 0 || length >= ProtocolPathLength) {
		directory[0] = 0;
		return;
	}
	wchar_t *slash = wcsrchr(directory, L'\\');
	if (slash) {
		*slash = 0;
	}
}
