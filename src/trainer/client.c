// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "trainer/client.h"

#include "common/buffer.h"
#include "common/contract.h"
#include "common/files.h"
#include "defines/protocol.h"
#include "enums/client.h"
#include "enums/protocol.h"
#include "trainer/inject.h"
#include "trainer/paths.h"

#include <stdio.h>
#include <string.h>
#include <windows.h>


static bool
submitWithOutput(const char *command, const wchar_t *fileTag, unsigned timeoutMs, ByteBuffer *out);
static bool isValidResult(char *result, size_t length);
static HANDLE connectToDll(const wchar_t *pipeName, unsigned timeoutMs, char *error, size_t size);
static bool transferMessage(
	HANDLE pipe,
	bool write,
	void *data,
	DWORD size,
	unsigned timeoutMs,
	DWORD *done,
	char *error,
	size_t errorSize
);

void client_submit(
	const wchar_t *pipeName,
	const char *job,
	const unsigned timeoutMs,
	char *reply,
	const size_t replySize
) {
	char error[ClientErrorLength] = "";
	const size_t length = strlen(job);
	const ULONGLONG started = GetTickCount64();
	HANDLE pipe = NULL;
	if (length > ProtocolJobLength) {
		(void)snprintf(error, sizeof error, "the job is too long");
	} else {
		pipe = connectToDll(pipeName, timeoutMs, error, sizeof error);
	}
	bool ok = pipe != NULL;
	if (ok) {
		const ULONGLONG waited = GetTickCount64() - started;
		const unsigned remaining = waited < timeoutMs ? timeoutMs - (unsigned)waited : 0;
		DWORD mode = PIPE_READMODE_MESSAGE;
		DWORD count = 0;
		ok = SetNamedPipeHandleState(pipe, &mode, NULL, NULL);
		if (!ok) {
			(void)snprintf(error, sizeof error, "cannot set up the pipe (%lu)", GetLastError());
		}
		ok = ok &&
				 transferMessage(
					 pipe, true, (void *)job, (DWORD)length, remaining, &count, error, sizeof error
				 ) &&
				 transferMessage(
					 pipe, false, reply, (DWORD)(replySize - 1), remaining, &count, error, sizeof error
				 );
		CloseHandle(pipe);
		if (ok && !isValidResult(reply, count)) {
			(void)snprintf(error, sizeof error, "cannot read a complete result; see the DLL's log");
			ok = false;
		}
	}
	if (!ok) {
		(void)snprintf(reply, replySize, "error: %s", error);
	}
}

bool client_hasSucceeded(const char *reply) {
	return strncmp(reply, "ok", 2) == 0 && (reply[2] == 0 || reply[2] == ':');
}

bool client_holdTrainingTalks(ByteBuffer *out) {
	return submitWithOutput("training_talks", L"talks", ClientTalksTimeoutMs, out);
}

bool client_holdFormTalks(ByteBuffer *out) {
	return submitWithOutput("form_talks", L"talks", ClientTalksTimeoutMs, out);
}

bool client_listScheduleTeams(ByteBuffer *out) {
	return submitWithOutput("schedule_teams", L"teams", ClientScheduleTeamsTimeoutMs, out);
}

bool client_listVacancies(ByteBuffer *out) {
	return submitWithOutput("vacancies", L"vacancies", ClientVacanciesTimeoutMs, out);
}

bool client_listContractDeals(const ContractRequest *request, ByteBuffer *out) {
	char command[ClientErrorLength];
	char numbers[ClientErrorLength / 2];
	(void)contract_formatRequest(request, numbers, sizeof numbers);
	(void)snprintf(command, sizeof command, "contract_deals\ncontract=%s", numbers);
	return submitWithOutput(command, L"contract", ClientContractTimeoutMs, out);
}

void client_copySchedule(const uint32_t team, char *reply, const size_t size) {
	char job[ClientErrorLength];
	(void)snprintf(job, sizeof job, "command=schedule_copy\nteam=%u\n", (unsigned)team);
	client_submit(TRAINER_PIPE_NAME, job, ClientScheduleCopyTimeoutMs, reply, size);
}

void client_makeSons(const uint32_t sons, char *reply, const size_t size) {
	char job[ClientErrorLength];
	(void)snprintf(job, sizeof job, "command=make_sons\nsons=%u\n", (unsigned)sons);
	client_submit(TRAINER_PIPE_NAME, job, ClientSonsTimeoutMs, reply, size);
}

void client_predictMatch(char *reply, const size_t size) {
	client_submit(TRAINER_PIPE_NAME, "command=predict_match\n", ClientPredictTimeoutMs, reply, size);
}

void client_startSearch(char *reply, const size_t size) {
	client_submit(TRAINER_PIPE_NAME, "command=search_start\n", ClientSearchTimeoutMs, reply, size);
}

bool client_pollSearch(const uint32_t goals, ByteBuffer *out) {
	char command[ClientErrorLength];
	(void)snprintf(command, sizeof command, "search_poll\ngoals=%u", (unsigned)goals);
	return submitWithOutput(command, L"search", ClientSearchPollTimeoutMs, out);
}

void client_stopSearch(char *reply, const size_t size) {
	client_submit(TRAINER_PIPE_NAME, "command=search_stop\n", ClientSearchStopTimeoutMs, reply, size);
}

void client_applyShout(const uint32_t shout, const uint32_t tick, char *reply, const size_t size) {
	char job[ClientErrorLength];
	(void)snprintf(
		job, sizeof job, "command=inject_shout\nshout=%u\ntick=%u\n", (unsigned)shout, (unsigned)tick
	);
	client_submit(TRAINER_PIPE_NAME, job, ClientShoutTimeoutMs, reply, size);
}

// Submits the command (and any keys, a line each) with "output=" a new temporary file; `out` gets
// the result line and, if the DLL wrote the file, a blank line and its contents. Returns false only
// if memory runs out.
static bool submitWithOutput(
	const char *command,
	const wchar_t *fileTag,
	const unsigned timeoutMs,
	ByteBuffer *out
) {
	char reply[ProtocolResultLength] = "";
	wchar_t output[ProtocolPathLength];
	char outputUtf8[ProtocolPathLength * 3];
	char job[ProtocolJobLength];
	const DWORD temporary = GetTempPathW(ProtocolPathLength, output);
	const int written = temporary && temporary < ProtocolPathLength
												? swprintf(
														output + temporary,
														ProtocolPathLength - temporary,
														L"fm24-trainer-%ls-%lu-%llu.txt",
														fileTag,
														GetCurrentProcessId(),
														GetTickCount64()
													)
												: -1;
	if (written <= 0 || !paths_convertToUtf8(output, outputUtf8, sizeof outputUtf8)) {
		(void)snprintf(reply, sizeof reply, "error: the temporary folder's path is too long");
	} else {
		(void)snprintf(job, sizeof job, "command=%s\noutput=%s\n", command, outputUtf8);
		client_submit(TRAINER_PIPE_NAME, job, timeoutMs, reply, sizeof reply);
	}
	ByteBuffer table = {0};
	const bool hasTable = written > 0 && files_read(output, &table) && table.length;
	if (written > 0) {
		(void)DeleteFileW(output);
	}
	const bool ok =
		buffer_append(out, reply, strlen(reply)) &&
		(!hasTable || (buffer_append(out, "\n\n", 2) && buffer_append(out, table.data, table.length)));
	buffer_free(&table);
	return ok;
}

void client_setPerfectIntake(const bool enabled, char *reply, const size_t size) {
	client_submit(
		TRAINER_PIPE_NAME,
		enabled ? "command=perfect_intake\nenabled=1\n" : "command=perfect_intake\nenabled=0\n",
		ClientIntakeTimeoutMs,
		reply,
		size
	);
}

void client_setMatchExperience(const bool enabled, char *reply, const size_t size) {
	client_submit(
		TRAINER_PIPE_NAME,
		enabled ? "command=match_experience\nenabled=1\n" : "command=match_experience\nenabled=0\n",
		ClientExperienceTimeoutMs,
		reply,
		size
	);
}

// Terminates a reply of `length` bytes; false unless it is one non-empty line.
static bool isValidResult(char *result, const size_t length) {
	result[length] = 0;
	bool ok = length > 0 && !memchr(result, 0, length);
	const size_t lineLength = strcspn(result, "\r\n");
	if (lineLength < length) {
		const size_t ending = result[lineLength] == '\r' && result[lineLength + 1] == '\n' ? 2 : 1;
		ok = ok && lineLength + ending == length;
		result[lineLength] = 0;
	}
	return ok;
}

// Connects to the DLL's pipe, injecting the DLL first if this version is not loaded yet, and
// waiting while another trainer's job holds the pipe. NULL on failure.
static HANDLE
connectToDll(const wchar_t *pipeName, const unsigned timeoutMs, char *error, const size_t size) {
	const ULONGLONG started = GetTickCount64();
	ULONGLONG injected = 0;
	for (;;) {
		HANDLE pipe = CreateFileW(
			pipeName, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, NULL
		);
		if (pipe != INVALID_HANDLE_VALUE) {
			return pipe;
		}
		const DWORD failure = GetLastError();
		const ULONGLONG now = GetTickCount64();
		if (failure == ERROR_PIPE_BUSY) {
			if (now - started >= timeoutMs) {
				(void)snprintf(error, size, "timed out waiting for another job to finish");
				return NULL;
			}
			const ULONGLONG left = timeoutMs - (now - started);
			(void)WaitNamedPipeW(pipeName, left < MAXDWORD - 1 ? (DWORD)left + 1 : MAXDWORD - 1);
		} else if (failure != ERROR_FILE_NOT_FOUND) {
			(void)snprintf(error, size, "cannot connect to the DLL (%lu)", failure);
			return NULL;
		} else if (!injected) {
			if (!inject_loadDll(error, size)) {
				return NULL;
			}
			injected = GetTickCount64();
		} else if (now - injected >= ClientReadyTimeoutMs) {
			// The DLL creates its pipe once its build check has passed.
			(void)snprintf(
				error, size, "the DLL did not start in fm.exe (wrong game build?); see its log"
			);
			return NULL;
		} else {
			Sleep(ClientReadyPollMs);
		}
	}
}

// Writes or reads one message on the overlapped pipe, waiting at most `timeoutMs`. A timeout
// cancels only the transfer: the DLL keeps running the job.
static bool transferMessage(
	HANDLE pipe,
	const bool write,
	void *data,
	const DWORD size,
	const unsigned timeoutMs,
	DWORD *done,
	char *error,
	const size_t errorSize
) {
	OVERLAPPED overlapped = {.hEvent = CreateEventW(NULL, TRUE, FALSE, NULL)};
	if (!overlapped.hEvent) {
		(void)snprintf(error, errorSize, "cannot create an event (%lu)", GetLastError());
		return false;
	}
	*done = 0;
	const BOOL started = write ? WriteFile(pipe, data, size, NULL, &overlapped)
														 : ReadFile(pipe, data, size, NULL, &overlapped);
	bool ok = started || GetLastError() == ERROR_IO_PENDING;
	if (ok && !started && WaitForSingleObject(overlapped.hEvent, timeoutMs) != WAIT_OBJECT_0) {
		CancelIo(pipe);
		(void)GetOverlappedResult(pipe, &overlapped, done, TRUE);
		(void)snprintf(error, errorSize, "timed out; the DLL may still be running the job");
		CloseHandle(overlapped.hEvent);
		return false;
	}
	ok = ok && GetOverlappedResult(pipe, &overlapped, done, FALSE);
	if (!ok) {
		const DWORD failure = GetLastError();
		if (failure == ERROR_MORE_DATA) {
			(void)snprintf(error, errorSize, "the DLL's result is too long");
		} else {
			(void)snprintf(
				error,
				errorSize,
				"cannot %s the DLL (%lu); see its log",
				write ? "write to" : "read from",
				failure
			);
		}
	} else if (write && *done != size) {
		(void)snprintf(error, errorSize, "cannot send the whole job to the DLL");
		ok = false;
	}
	CloseHandle(overlapped.hEvent);
	return ok;
}
