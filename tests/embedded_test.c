// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/buffer.h"
#include "common/files.h"
#include "test.h"
#include "trainer/embedded.h"

#include <stdio.h>
#include <string.h>
#include <windows.h>


TEST(embedded_extracts_the_dll_only_when_it_changed) {
	static const char first[] = "first build";
	static const char second[] = "second build";
	char error[256] = "";
	wchar_t path[MAX_PATH];
	const DWORD length = GetTempPathW(MAX_PATH, path);
	ASSERT_BOOL_EQ(length > 0 && length < MAX_PATH - 40, true);
	(void)swprintf(
		path + length, MAX_PATH - length, L"fm24-trainer-embedded-test-%lu.dll", GetCurrentProcessId()
	);
	ByteBuffer contents = {0};
	ASSERT_BOOL_EQ(embedded_write(path, first, sizeof first, error, sizeof error), true);
	ASSERT_BOOL_EQ(files_read(path, &contents) && contents.length == sizeof first, true);
	// A read-only file can't be replaced, like a DLL that fm.exe has loaded.
	ASSERT_BOOL_EQ(SetFileAttributesW(path, FILE_ATTRIBUTE_READONLY) != 0, true);
	ASSERT_BOOL_EQ(embedded_write(path, first, sizeof first, error, sizeof error), true);
	ASSERT_BOOL_EQ(embedded_write(path, second, sizeof second, error, sizeof error), false);
	ASSERT_BOOL_EQ(strstr(error, "bump TRAINER_VERSION") != NULL, true);
	ASSERT_BOOL_EQ(SetFileAttributesW(path, FILE_ATTRIBUTE_NORMAL) != 0, true);
	ASSERT_BOOL_EQ(embedded_write(path, second, sizeof second, error, sizeof error), true);
	ASSERT_BOOL_EQ(
		files_read(path, &contents) && contents.length == sizeof second &&
			memcmp(contents.data, second, sizeof second) == 0,
		true
	);
	buffer_free(&contents);
	(void)DeleteFileW(path);
}

TEST(embedded_test_build_has_no_dll) {
	char error[256] = "";
	ASSERT_BOOL_EQ(embedded_extract(L"unused.dll", error, sizeof error), false);
	ASSERT_BOOL_EQ(strstr(error, "no built-in DLL") != NULL, true);
}

void embeddedTest_register(void) {
	test_run(
		"embedded extracts the DLL only when it changed",
		test_embedded_extracts_the_dll_only_when_it_changed
	);
	test_run("embedded test build has no DLL", test_embedded_test_build_has_no_dll);
}
