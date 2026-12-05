// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "trainer/inject.h"

#include "enums/inject.h"
#include "enums/protocol.h"
#include "trainer/embedded.h"

#include <stdio.h>
#include <string.h>
// clang-format off: tlhelp32.h needs windows.h first, which alphabetical include sorting breaks
#include <windows.h>
#include <tlhelp32.h>
// clang-format on


static bool loadRemotely(HANDLE process, const wchar_t *dllPath, char *error, size_t errorSize);

bool inject_loadDll(char *error, const size_t errorSize) {
	const DWORD pid = inject_findGame();
	if (!pid) {
		(void)snprintf(error, errorSize, "fm.exe is not running");
		return false;
	}
	wchar_t dllPath[ProtocolPathLength];
	if (!embedded_getDllPath(dllPath, ProtocolPathLength, error, errorSize) ||
			!embedded_extract(dllPath, error, errorSize)) {
		return false;
	}
	HANDLE process = OpenProcess(
		PROCESS_CREATE_THREAD | PROCESS_VM_OPERATION | PROCESS_VM_WRITE | PROCESS_QUERY_INFORMATION,
		FALSE,
		pid
	);
	if (!process) {
		(void)snprintf(error, errorSize, "cannot open fm.exe (%lu)", GetLastError());
		return false;
	}
	const bool ok = loadRemotely(process, dllPath, error, errorSize);
	CloseHandle(process);
	return ok;
}

unsigned long inject_findGame(void) {
	HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
	if (snapshot == INVALID_HANDLE_VALUE) {
		return 0;
	}
	PROCESSENTRY32W entry = {.dwSize = sizeof entry};
	DWORD pid = 0;
	for (BOOL more = Process32FirstW(snapshot, &entry); more && !pid;
		more = Process32NextW(snapshot, &entry)) {
		if (_wcsicmp(entry.szExeFile, L"fm.exe") == 0) {
			pid = entry.th32ProcessID;
		}
	}
	CloseHandle(snapshot);
	return pid;
}

// Runs LoadLibraryW(dllPath) in the game. kernel32 sits at the same address in every process, so
// this process's LoadLibraryW is the game's.
static bool
loadRemotely(HANDLE process, const wchar_t *dllPath, char *error, const size_t errorSize) {
	const size_t bytes = (wcslen(dllPath) + 1) * sizeof(wchar_t);
	HMODULE kernel = GetModuleHandleW(L"kernel32.dll");
	FARPROC loadLibrary = kernel ? GetProcAddress(kernel, "LoadLibraryW") : NULL;
	if (!loadLibrary) {
		(void)snprintf(error, errorSize, "cannot find LoadLibraryW (%lu)", GetLastError());
		return false;
	}
	void *remote = VirtualAllocEx(process, NULL, bytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
	SIZE_T written = 0;
	if (!remote || !WriteProcessMemory(process, remote, dllPath, bytes, &written) ||
			written != bytes) {
		(void)snprintf(error, errorSize, "cannot write the DLL path into fm.exe (%lu)", GetLastError());
		if (remote) {
			VirtualFreeEx(process, remote, 0, MEM_RELEASE);
		}
		return false;
	}
	LPTHREAD_START_ROUTINE start = NULL;
	memcpy(&start, &loadLibrary, sizeof start); // FARPROC -> thread routine, without a cast warning
	HANDLE thread = CreateRemoteThread(process, NULL, 0, start, remote, 0, NULL);
	if (!thread) {
		(void)snprintf(error, errorSize, "cannot start a thread in fm.exe (%lu)", GetLastError());
		VirtualFreeEx(process, remote, 0, MEM_RELEASE);
		return false;
	}
	const DWORD waited = WaitForSingleObject(thread, InjectLoadTimeoutMs);
	if (waited != WAIT_OBJECT_0) {
		// A debugger probably suspended fm.exe on the DLL-load event. Keep the path allocated so
		// LoadLibraryW can still read it once the game resumes.
		(void)snprintf(
			error,
			errorSize,
			"the DLL is still loading after 30 s (is a debugger holding fm.exe?); resume the game and "
			"try again"
		);
		CloseHandle(thread);
		return false;
	}
	DWORD loaded = 0;
	const bool completed = GetExitCodeThread(thread, &loaded) != 0;
	CloseHandle(thread);
	VirtualFreeEx(process, remote, 0, MEM_RELEASE);
	if (!completed || !loaded) {
		(void)snprintf(error, errorSize, "fm.exe could not load the DLL");
		return false;
	}
	return true;
}
