// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "trainer/embedded.h"

#include "common/buffer.h"
#include "common/files.h"
#include "defines/protocol.h"
#include "defines/resources.h"
#include "enums/protocol.h"
#include "trainer/paths.h"

#include <shlobj.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>


static bool getPath(const wchar_t *name, wchar_t *out, size_t size, char *error, size_t errorSize);
static bool hasSameContents(const wchar_t *path, const void *bytes, size_t size);

bool embedded_getDllPath(wchar_t *out, const size_t size, char *error, const size_t errorSize) {
	return getPath(TRAINER_DLL_NAME, out, size, error, errorSize);
}

bool embedded_getLogPath(wchar_t *out, const size_t size, char *error, const size_t errorSize) {
	return getPath(TRAINER_LOG_FILE, out, size, error, errorSize);
}

// The path of `name` in the extracted DLL's directory, which it creates.
static bool
getPath(const wchar_t *name, wchar_t *out, const size_t size, char *error, const size_t errorSize) {
	wchar_t *localAppData = NULL;
	if (FAILED(SHGetKnownFolderPath(&FOLDERID_LocalAppData, 0, NULL, &localAppData))) {
		CoTaskMemFree(localAppData);
		(void)snprintf(error, errorSize, "cannot find the local application data folder");
		return false;
	}
	wchar_t directory[ProtocolPathLength];
	const bool joined =
		paths_join(directory, ProtocolPathLength, localAppData, TRAINER_DIRECTORY_NAME);
	CoTaskMemFree(localAppData);
	if (!joined || !paths_join(out, size, directory, name)) {
		(void)snprintf(error, errorSize, "the path of the DLL's folder is too long");
		return false;
	}
	if (!CreateDirectoryW(directory, NULL) && GetLastError() != ERROR_ALREADY_EXISTS) {
		(void)snprintf(
			error, errorSize, "cannot create %%LOCALAPPDATA%%\\fm24-trainer (%lu)", GetLastError()
		);
		return false;
	}
	return true;
}

bool embedded_extract(const wchar_t *path, char *error, const size_t errorSize) {
	HRSRC resource = FindResourceW(NULL, MAKEINTRESOURCEW(IDR_TRAINER_DLL), RT_RCDATA);
	HGLOBAL loaded = resource ? LoadResource(NULL, resource) : NULL;
	const void *bytes = loaded ? LockResource(loaded) : NULL;
	const DWORD size = resource ? SizeofResource(NULL, resource) : 0;
	if (!bytes || !size) {
		(void)snprintf(error, errorSize, "this trainer has no built-in DLL (%lu)", GetLastError());
		return false;
	}
	return embedded_write(path, bytes, size, error, errorSize);
}

bool embedded_write(
	const wchar_t *path,
	const void *bytes,
	const size_t size,
	char *error,
	const size_t errorSize
) {
	if (hasSameContents(path, bytes, size)) {
		return true;
	}
	wchar_t temporary[ProtocolPathLength];
	const int written =
		swprintf(temporary, ProtocolPathLength, L"%ls.%lu.tmp", path, GetCurrentProcessId());
	if (written <= 0 || written >= ProtocolPathLength) {
		(void)snprintf(error, errorSize, "the DLL's path is too long");
		return false;
	}
	if (!files_write(temporary, bytes, size)) {
		(void)snprintf(error, errorSize, "cannot write the DLL to %%LOCALAPPDATA%%");
		(void)DeleteFileW(temporary);
		return false;
	}
	if (MoveFileExW(temporary, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
		return true;
	}
	const DWORD failure = GetLastError();
	(void)DeleteFileW(temporary);
	if (failure == ERROR_ACCESS_DENIED || failure == ERROR_SHARING_VIOLATION) {
		// Windows does not let a loaded DLL be replaced, so fm.exe holds another build of it.
		(void)snprintf(
			error,
			errorSize,
			"fm.exe has a different build of version %ls loaded; bump TRAINER_VERSION or restart the "
			"game",
			TRAINER_VERSION
		);
	} else {
		(void)snprintf(error, errorSize, "cannot replace the extracted DLL (%lu)", failure);
	}
	return false;
}

// True if the file at `path` holds exactly `bytes`.
static bool hasSameContents(const wchar_t *path, const void *bytes, const size_t size) {
	ByteBuffer existing = {0};
	const bool same = files_read(path, &existing) && existing.length == size &&
										memcmp(existing.data, bytes, size) == 0;
	buffer_free(&existing);
	return same;
}
