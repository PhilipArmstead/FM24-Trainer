// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/vacancy.h"
#include "test.h"
#include "trainer/table.h"

#include <string.h>


// The numbers are the ones the game's own functions gave for a save in July 2027.
TEST(vacancy_adds_the_bonus_for_applying) {
	ASSERT_INT_EQ(vacancy_addBonus(68294), 78538);
	ASSERT_INT_EQ(vacancy_addBonus(70000), 80500);
	ASSERT_INT_EQ(vacancy_addBonus(75304), 82834);
	ASSERT_INT_EQ(vacancy_addBonus(104000), 114400);
}

TEST(vacancy_compares_wages) {
	ASSERT_BOOL_EQ(vacancy_isWageTooHigh(32942, 32708), true);
	ASSERT_BOOL_EQ(vacancy_isWageTooHigh(32708, 32708), false);
	ASSERT_BOOL_EQ(vacancy_isWageTooHigh(0, 0), false); // unemployed
	ASSERT_BOOL_EQ(vacancy_isWageTooHigh(1, 0), true);
}

TEST(vacancy_explains_refusals) {
	ASSERT_INT_EQ((int)vacancy_getRefusal(2), VacancyLowScore);
	ASSERT_INT_EQ((int)vacancy_getRefusal(5), VacancyClosed);
	ASSERT_INT_EQ((int)vacancy_getRefusal(6), VacancyRelations);
	ASSERT_INT_EQ((int)vacancy_getRefusal(10), VacancyRelations);
	ASSERT_INT_EQ((int)vacancy_getRefusal(11), VacancyNewJob);
	ASSERT_INT_EQ((int)vacancy_getRefusal(4), VacancyNotAllowed);
}

TEST(vacancies_are_sorted_with_accepting_ones_first) {
	Vacancy vacancies[] = {
		{.name = "Tottenham", .outcome = VacancyClosed, .score = 114400, .toBeat = 161335},
		{.name = "Dulwich", .outcome = VacancyClosed, .score = 114400, .toBeat = 78584},
		{.name = "New", .outcome = VacancyUnlisted, .score = 1000, .toBeat = VacancyNoScore},
		{.name = "Jamaica", .outcome = VacancyAccepted, .score = 82834, .toBeat = 77944},
		{.name = "Udinese", .outcome = VacancyLowScore, .score = 114400, .toBeat = 141990},
	};
	vacancy_sort(vacancies, 5);
	const char *const expected[] = {"Jamaica", "New", "Dulwich", "Udinese", "Tottenham"};
	for (int i = 0; i < 5; ++i) {
		ASSERT_BOOL_EQ(strcmp(vacancies[i].name, expected[i]) == 0, true);
	}
}

// Formats a line as the DLL does and splits it as the trainer does.
static void checkCells(const Vacancy *vacancy, const char *const *expected) {
	char line[VacancyLineLength];
	char read[VacancyLineLength];
	const char *cells[TableVacancyColumns];
	ASSERT_BOOL_EQ(vacancy_formatLine(vacancy, line, sizeof line), true);
	ASSERT_BOOL_EQ(table_readLine(line, read, sizeof read) != NULL, true);
	const bool split = table_splitVacancy(read, cells);
	ASSERT_BOOL_EQ(split, true);
	for (int i = 0; split && i < TableVacancyColumns; ++i) {
		ASSERT_BOOL_EQ(strcmp(cells[i], expected[i]) == 0, true);
	}
}

TEST(vacancy_lines_survive_the_trip_to_the_table) {
	const Vacancy accepted = {
		.name = "Jamaica", .outcome = VacancyAccepted, .applied = true, .score = 82834, .toBeat = 977};
	checkCells(
		&accepted, (const char *[]){"Jamaica", "Yes", "82,834", "977", "Applied. Should accept you"}
	);
	const Vacancy tooDear = {
		.name = "Dulwich Hamlet",
		.outcome = VacancyWage,
		.score = 1114400,
		.toBeat = 78584,
		.wage = 32942,
		.wageLimit = 32708,
	};
	checkCells(
		&tooDear,
		(const char *[]){
			"Dulwich Hamlet",
			"No",
			"1,114,400",
			"78,584",
			"You earn more than it would pay (32,942 against 32,708)",
		}
	);
	const Vacancy early = {
		.name = "New",
		.ageLimit = 23,
		.outcome = VacancyUnlisted,
		.score = 5,
		.toBeat = VacancyNoScore,
	};
	checkCells(
		&early,
		(const char *[]){
			"New U23", "Maybe", "5", "", "Too early to say: its candidates aren't listed yet"}
	);
	char small[8];
	ASSERT_BOOL_EQ(vacancy_formatLine(&early, small, sizeof small), false);
}

void vacancyTest_register(void) {
	test_run("vacancy adds the bonus for applying", test_vacancy_adds_the_bonus_for_applying);
	test_run("vacancy compares wages", test_vacancy_compares_wages);
	test_run("vacancy explains refusals", test_vacancy_explains_refusals);
	test_run(
		"vacancies are sorted with accepting ones first",
		test_vacancies_are_sorted_with_accepting_ones_first
	);
	test_run(
		"vacancy lines survive the trip to the table", test_vacancy_lines_survive_the_trip_to_the_table
	);
}
