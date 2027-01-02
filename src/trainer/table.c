// SPDX-License-Identifier: GPL-3.0-or-later

#include "trainer/table.h"

#include "common/match_search.h"
#include "enums/match.h"
#include "trainer/window.h"

#include <stdlib.h>
#include <string.h>
// After windows.h, which it needs.
#include <commctrl.h>


const char *table_readLine(const char *text, char *line, const size_t size) {
	text += strspn(text, "\r\n");
	const size_t length = strcspn(text, "\r\n");
	if (!length) {
		return NULL;
	}
	const size_t copied = length < size ? length : 0;
	memcpy(line, text, copied);
	line[copied] = 0;
	return text + length;
}

bool table_hasSameList(const char *a, const char *b) {
	return strcmp(a + strcspn(a, "\r\n"), b + strcspn(b, "\r\n")) == 0;
}

bool table_splitFuture(char *text, const char **cells) {
	static const char *const separators[] = {
		": ", ", yellow cards ", ", red cards ", ", injured off "};
	cells[0] = text;
	cells[1] = "";
	// A talk's statement may hold any separator: the last ": " is the score's.
	char *at = text;
	for (char *next = strstr(at, separators[0]); next; next = strstr(next + 1, separators[0])) {
		at = next;
	}
	for (size_t i = 0; i < sizeof separators / sizeof separators[0]; ++i) {
		char *end = strstr(at, separators[i]);
		if (!end) {
			return false;
		}
		*end = 0;
		at = end + strlen(separators[i]);
		cells[i + 2] = at;
	}
	char *time = NULL;
	for (char *next = strstr(text, " at "); next; next = strstr(next + 1, " at ")) {
		time = next;
	}
	if (time) {
		*time = 0;
		cells[1] = time + strlen(" at ");
	}
	return true;
}

const char *table_findDetails(const char *list, const uint32_t shout, const uint32_t tick) {
	char line[MatchSearchLineLength];
	for (const char *at = list; (at = table_readLine(at, line, sizeof line));) {
		uint32_t rowShout = 0;
		uint32_t rowTick = 0;
		const char *text = NULL;
		if (matchSearch_parseFuture(line, &rowShout, &rowTick, &text) && rowShout == shout &&
				rowTick == tick) {
			return at;
		}
	}
	return NULL;
}

// Splits a line of `columns` cells, each after a tab.
static bool splitTabs(char *line, const char **cells, const int columns) {
	char *at = line;
	for (int i = 0; i < columns; ++i) {
		if (!at || *at != '\t') {
			return false;
		}
		*at++ = 0;
		cells[i] = at;
		at = strchr(at, '\t');
	}
	return !at;
}

bool table_splitDetail(char *line, const char **cells) {
	return splitTabs(line, cells, TableDetailColumns);
}

bool table_splitVacancy(char *line, const char **cells) {
	return splitTabs(line, cells, TableVacancyColumns);
}

bool table_splitDeal(char *line, const char **cells) {
	return splitTabs(line, cells, TableDealColumns);
}

bool table_splitTalk(char *line, const char **cells) {
	// The widths of the columns between the name and the last one, with the spaces after them.
	static const size_t widths[] = {8, 10, 16, 11, 14};
	char *nameEnd = strstr(line, "  ");
	if (!nameEnd) {
		return false;
	}
	// A longer name pushes the other columns right. The rating's padding keeps two spaces after it.
	const size_t nameLength = (size_t)(nameEnd - line);
	const size_t nameWidth = nameLength > TableNameWidth ? nameLength : TableNameWidth;
	if (strlen(line) <= nameWidth + 1) {
		return false;
	}
	for (int i = 0; i < TableTalkColumns; ++i) {
		cells[i] = "";
	}
	*nameEnd = 0;
	cells[0] = line;
	char *at = line + nameWidth + 1;
	if (*at == ' ') { // the padded rating; otherwise why the player could not be read
		for (size_t i = 0; i < sizeof widths / sizeof widths[0]; ++i) {
			if (strlen(at) < widths[i]) {
				return false;
			}
			char *cell = at + strspn(at, " ");
			at += widths[i];
			char *end = at;
			while (end > cell && end[-1] == ' ') {
				--end;
			}
			if (end < at) {
				*end = 0;
			}
			cells[i + 1] = cell < at ? cell : "";
			if (strcmp(cells[i + 1], "none") == 0 && i == 1) {
				break; // no talk: only the reason follows
			}
		}
	}
	cells[TableTalkColumns - 1] = at;
	return true;
}

void table_setRow(
	HWND list,
	const int row,
	const char *const *cells,
	const int columns,
	const LPARAM data
) {
	const LVITEMW item = {.mask = LVIF_PARAM, .iItem = row, .lParam = data};
	const bool exists = row < SendMessageW(list, LVM_GETITEMCOUNT, 0, 0);
	SendMessageW(list, exists ? LVM_SETITEMW : LVM_INSERTITEMW, 0, (LPARAM)&item);
	for (int column = 0; column < columns; ++column) {
		wchar_t *text = window_convertToDisplayText(cells[column]);
		wchar_t none[] = L"";
		const LVITEMW cell = {.iSubItem = column, .pszText = text ? text : none};
		SendMessageW(list, LVM_SETITEMTEXTW, (WPARAM)row, (LPARAM)&cell);
		free(text);
	}
}

void table_truncate(HWND list, const int count) {
	for (int row = (int)SendMessageW(list, LVM_GETITEMCOUNT, 0, 0) - 1; row >= count; --row) {
		SendMessageW(list, LVM_DELETEITEM, (WPARAM)row, 0);
	}
}

int table_getSelected(HWND list) {
	return (int)SendMessageW(list, LVM_GETNEXTITEM, (WPARAM)-1, LVNI_SELECTED);
}

LPARAM table_getData(HWND list, const int row) {
	LVITEMW item = {.mask = LVIF_PARAM, .iItem = row};
	SendMessageW(list, LVM_GETITEMW, 0, (LPARAM)&item);
	return item.lParam;
}
