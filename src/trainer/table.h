// SPDX-License-Identifier: GPL-3.0-or-later

// The window's tables: splitting the DLL's text lines into cells, and filling the list views.
#pragma once

#include "enums/window.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <windows.h>


// Copies the next line of `text` that isn't blank to `line` (empty if it doesn't fit) and returns
// where it ends, or NULL if there is none.
const char *table_readLine(const char *text, char *line, size_t size);

// Whether two poll results list the same futures: all but their first lines, the state, is equal.
bool table_hasSameList(const char *a, const char *b);

// Splits the text of a shout search line (see matchSearch_parseFuture) in place into
// TableFutureColumns cells; false if it is malformed.
bool table_splitFuture(char *text, const char **cells);

// The lines after the future's own in a search's list, its details first; NULL if it isn't there.
const char *table_findDetails(const char *list, uint32_t shout, uint32_t tick);

// Splits a detail line (see matchDetails_append) in place into TableDetailColumns cells; false if
// it is not one.
bool table_splitDetail(char *line, const char **cells);

// Splits a vacancy's line (see vacancy_formatLine) in place into TableVacancyColumns cells; false
// if it is not one.
bool table_splitVacancy(char *line, const char **cells);

// Splits a deal's line (see contract_formatDeal) in place into TableDealColumns cells; false if it
// is not one.
bool table_splitDeal(char *line, const char **cells);

// Splits a player's line of the talk table in place into TableTalkColumns cells; false if it is
// malformed.
bool table_splitTalk(char *line, const char **cells);

// Sets the row's UTF-8 cells and its data, adding the row if it is one past the last.
void table_setRow(HWND list, int row, const char *const *cells, int columns, LPARAM data);

// Removes the rows from `count` on.
void table_truncate(HWND list, int count);

// The selected row, or -1.
int table_getSelected(HWND list);

LPARAM table_getData(HWND list, int row);
