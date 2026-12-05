// SPDX-License-Identifier: GPL-3.0-or-later

#include "test.h"
#include "trainer/window.h"

#include <stdlib.h>
#include <wchar.h>


TEST(window_shows_text_with_crlf_line_endings) {
	wchar_t *text = window_convertToDisplayText("ok: 1\n\nPlayer\r\nJos\xC3\xA9\n");
	ASSERT_BOOL_EQ(text != NULL && wcscmp(text, L"ok: 1\r\n\r\nPlayer\r\nJosé\r\n") == 0, true);
	free(text);
	text = window_convertToDisplayText("");
	ASSERT_BOOL_EQ(text != NULL && text[0] == 0, true);
	free(text);
	ASSERT_BOOL_EQ(window_convertToDisplayText("bad \xFF") == NULL, true);
}

void windowTest_register(void) {
	test_run(
		"window shows text with CRLF line endings", test_window_shows_text_with_crlf_line_endings
	);
}
