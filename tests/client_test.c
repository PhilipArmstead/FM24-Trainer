// SPDX-License-Identifier: GPL-3.0-or-later

#include "test.h"
#include "trainer/client.h"

#include <stdio.h>
#include <string.h>
#include <windows.h>


// A stand-in for the DLL's end of the pipe: reads one job and sends `reply`.
typedef struct FakeDll {
	HANDLE pipe;
	const char *reply;
	char job[256];
} FakeDll;

static DWORD WINAPI serveOneJob(LPVOID parameter) {
	FakeDll *dll = parameter;
	DWORD count = 0;
	if (ConnectNamedPipe(dll->pipe, NULL) || GetLastError() == ERROR_PIPE_CONNECTED) {
		if (ReadFile(dll->pipe, dll->job, sizeof dll->job - 1, &count, NULL)) {
			dll->job[count] = 0;
		}
		(void)WriteFile(dll->pipe, dll->reply, (DWORD)strlen(dll->reply), &count, NULL);
		(void)FlushFileBuffers(dll->pipe);
		(void)DisconnectNamedPipe(dll->pipe);
	}
	return 0;
}

// Submits `job` to a fake DLL that answers `reply`; `out` gets what client_submit made of it.
static void submitToFakeDll(const char *reply, const char *job, char *out, const size_t size) {
	wchar_t name[64];
	(void)swprintf(name, 64, L"\\\\.\\pipe\\FM24TrainerTest_%lu", GetCurrentProcessId());
	// Created before the client connects, so it never thinks the DLL is missing and injects.
	FakeDll dll = {
		.pipe = CreateNamedPipeW(
			name, PIPE_ACCESS_DUPLEX, PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE, 1, 512, 512, 0, NULL
		),
		.reply = reply,
	};
	HANDLE server = CreateThread(NULL, 0, serveOneJob, &dll, 0, NULL);
	client_submit(name, job, 5000, out, size);
	WaitForSingleObject(server, 5000);
	CloseHandle(server);
	CloseHandle(dll.pipe);
	ASSERT_BOOL_EQ(strcmp(dll.job, job) == 0, true);
}

TEST(client_classifies_results) {
	ASSERT_BOOL_EQ(client_hasSucceeded("ok"), true);
	ASSERT_BOOL_EQ(client_hasSucceeded("ok: 3 players"), true);
	ASSERT_BOOL_EQ(client_hasSucceeded("okay"), false);
	ASSERT_BOOL_EQ(client_hasSucceeded("error: no save"), false);
	ASSERT_BOOL_EQ(client_hasSucceeded(""), false);
}

TEST(client_round_trips_a_job) {
	char reply[512];
	submitToFakeDll("ok: 3 players\r\n", "command=training_talks\noutput=x\n", reply, sizeof reply);
	ASSERT_BOOL_EQ(strcmp(reply, "ok: 3 players") == 0, true);
}

TEST(client_rejects_incomplete_results) {
	char reply[512];
	submitToFakeDll("ok\nsecond line", "command=training_talks\n", reply, sizeof reply);
	ASSERT_BOOL_EQ(strncmp(reply, "error: ", 7) == 0, true);
}

void clientTest_register(void) {
	test_run("client classifies results", test_client_classifies_results);
	test_run("client round trips a job", test_client_round_trips_a_job);
	test_run("client rejects incomplete results", test_client_rejects_incomplete_results);
}
