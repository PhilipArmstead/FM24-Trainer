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
	const MatchFuture talk = {
		.shout = TalkFirstId + 3,
		.talk = "Point finger, \"Look at me: we are better at this, yellow cards or not!\"",
		.ending = future.ending,
	};
	splitFuture(&talk, (const char *[]){talk.talk, "kick-off", "2-1", "0-1", "0-0", "1-0"});
	const MatchFuture late = {
		.shout = talk.shout, .tick = 11544, .talk = talk.talk, .ending = future.ending};
	splitFuture(&late, (const char *[]){talk.talk, "half-time", "2-1", "0-1", "0-0", "1-0"});
	const MatchFuture noTalk = {.talk = "No talk", .ending = future.ending};
	splitFuture(
		&noTalk, (const char *[]){"No talk", "", "2-1", "0-1", "0-0", "1-0 (meets the goals)"}
	);
	char malformed[] = "Demand More at 61:30: 2-1, yellow cards 0-1";
	const char *cells[TableFutureColumns];
	ASSERT_BOOL_EQ(table_splitFuture(malformed, cells), false);
}

TEST(table_finds_a_futures_details) {
	static const char list[] = "0 0 No shout: 0-0\n\t0\tShots\t1\n"
														 "64 960 Demand More at 4:00: 1-0\n\t2\tShots\t3\n\t\t9'\tGoal: A. B\n"
														 "2 960 Encourage at 4:00: 1-0\n\t4\tShots\t5\n";
	char line[MatchSearchLineLength];
	const char *cells[TableDetailColumns];
	const char *at = table_findDetails(list, 64, 960);
	at = at ? table_readLine(at, line, sizeof line) : NULL;
	ASSERT_BOOL_EQ(at && table_splitDetail(line, cells), true);
	assertCells(cells, (const char *[]){"2", "Shots", "3"}, TableDetailColumns);
	at = at ? table_readLine(at, line, sizeof line) : NULL;
	ASSERT_BOOL_EQ(at && table_splitDetail(line, cells), true);
	assertCells(cells, (const char *[]){"", "9'", "Goal: A. B"}, TableDetailColumns);
	at = at ? table_readLine(at, line, sizeof line) : NULL;
	ASSERT_BOOL_EQ(at && !table_splitDetail(line, cells), true); // the next future
	ASSERT_BOOL_EQ(table_findDetails(list, 64, 961) == NULL, true);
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

// Decides whether a poll refills the list.
TEST(table_compares_lists_without_their_state_lines) {
	const char *list = "ok: 1 of 9 tried\n\n2 60 Encourage\n";
	ASSERT_BOOL_EQ(table_hasSameList(list, "ok: 2 of 9 tried\n\n2 60 Encourage\n"), true);
	ASSERT_BOOL_EQ(table_hasSameList(list, "ok: 1 of 9 tried\n\n4 60 Calm Down\n"), false);
	ASSERT_BOOL_EQ(table_hasSameList(list, ""), false);
	ASSERT_BOOL_EQ(table_hasSameList("ok: searching", ""), true); // nothing listed yet
}

void tableTest_register(void) {
	test_run(
		"table compares lists without their state lines",
		test_table_compares_lists_without_their_state_lines
	);
	test_run("table splits futures", test_table_splits_futures);
	test_run("table finds a future's details", test_table_finds_a_futures_details);
	test_run("table splits talks", test_table_splits_talks);
	test_run("table reads lines", test_table_reads_lines);
}
