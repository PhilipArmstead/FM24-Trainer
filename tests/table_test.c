// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/match_search.h"
#include "enums/match.h"
#include "test.h"
#include "trainer/table.h"

#include <stdio.h>
#include <string.h>


static void assertCells(const char *const *actual, const char *const *expected, const int count) {
	for (int i = 0; i < count; ++i) {
		ASSERT_BOOL_EQ(strcmp(actual[i], expected[i]) == 0, true);
	}
}

// Splits the line the DLL sends for `future`.
static void splitFuture(const MatchFuture *future, const char *const *expected) {
	char line[MatchSearchLineLength];
	matchSearch_formatFuture(future, true, line, sizeof line);
	uint32_t shout = 0;
	uint32_t tick = 0;
	const char *text = NULL;
	ASSERT_BOOL_EQ(matchSearch_parseFuture(line, &shout, &tick, &text), true);
	const char *cells[TableFutureColumns];
	const bool split = table_splitFuture(line + (text - line), cells);
	ASSERT_BOOL_EQ(split, true);
	if (split) {
		assertCells(cells, expected, TableFutureColumns);
	}
}

TEST(table_splits_futures) {
	const MatchFuture future = {
		.shout = 64,
		.tick = 14760,
		.ending = {.home = {.goals = 2, .injuredOff = 1}, .away = {.goals = 1, .yellowCards = 1}},
	};
	splitFuture(&future, (const char *[]){"Demand More", "61:30", "2-1", "0-1", "0-0", "1-0"});
	const MatchFuture none = {.ending = future.ending};
	splitFuture(
		&none, (const char *[]){"No shout", "", "2-1", "0-1", "0-0", "1-0 (meets the goals)"}
	);
	char malformed[] = "Demand More at 61:30: 2-1, yellow cards 0-1";
	const char *cells[TableFutureColumns];
	ASSERT_BOOL_EQ(table_splitFuture(malformed, cells), false);
}

static void splitTalk(const char *text, const char *const *expected) {
	char line[256];
	(void)snprintf(line, sizeof line, "%s", text);
	const char *cells[TableTalkColumns];
	const bool split = table_splitTalk(line, cells);
	ASSERT_BOOL_EQ(split, true);
	if (split) {
		assertCells(cells, expected, TableTalkColumns);
	}
}

// The formats are job_talks.c's.
static void formatTalk(char *line, const size_t size, const char *name) {
	(void)snprintf(
		line,
		size,
		"%-30s %6.2f  %-9s %-15s %-10s %-13s %s",
		name,
		6.1,
		"criticise",
		"pat on shoulder",
		"questions*",
		"12/3",
		"positive (line 1755)"
	);
}

TEST(table_splits_talks) {
	char line[256];
	const char *names[] = {"Jos\xC3\xA9 Silva",
		"A Name That Is Longer Than Thirty Bytes",
		"Exactly Thirty Bytes Long Name"};
	for (size_t i = 0; i < sizeof names / sizeof names[0]; ++i) {
		formatTalk(line, sizeof line, names[i]);
		splitTalk(
			line,
			(const char *[]){
				names[i],
				"6.10",
				"criticise",
				"pat on shoulder",
				"questions*",
				"12/3",
				"positive (line 1755)",
			}
		);
	}
	(void)snprintf(line, sizeof line, "%-30s %6.2f  %-9s %s", "Bob", 7.0, "none", "(not now)");
	splitTalk(line, (const char *[]){"Bob", "7.00", "none", "", "", "", "(not now)"});
	(void)snprintf(line, sizeof line, "%-30s %6.2f  %-9s %s", "Bob", 7.0, "none", "");
	splitTalk(line, (const char *[]){"Bob", "7.00", "none", "", "", "", ""});
	(void)snprintf(line, sizeof line, "%-30s cannot read the player's inputs", "Bob");
	splitTalk(line, (const char *[]){"Bob", "", "", "", "", "", "cannot read the player's inputs"});
	char malformed[] = "Bob  6.10";
	const char *cells[TableTalkColumns];
	ASSERT_BOOL_EQ(table_splitTalk(malformed, cells), false);
}

TEST(table_reads_lines) {
	char line[8];
	const char *at = table_readLine("\r\n\r\none\r\ntoo long to fit\nend", line, sizeof line);
	ASSERT_BOOL_EQ(at != NULL && strcmp(line, "one") == 0, true);
	at = at ? table_readLine(at, line, sizeof line) : NULL;
	ASSERT_BOOL_EQ(at != NULL && line[0] == 0, true);
	at = at ? table_readLine(at, line, sizeof line) : NULL;
	ASSERT_BOOL_EQ(at != NULL && strcmp(line, "end") == 0, true);
	ASSERT_BOOL_EQ(at != NULL && table_readLine(at, line, sizeof line) == NULL, true);
}

void tableTest_register(void) {
	test_run("table splits futures", test_table_splits_futures);
	test_run("table splits talks", test_table_splits_talks);
	test_run("table reads lines", test_table_reads_lines);
}
