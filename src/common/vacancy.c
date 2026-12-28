// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/vacancy.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>


int32_t vacancy_addBonus(const int32_t score) {
	return (int32_t)((double)score * (score > VacancyBonusLimit ? 1.1 : 1.15));
}

bool vacancy_isWageTooHigh(const int32_t wage, const int32_t limit) {
	return wage != 0 && (limit <= 0 || wage > limit);
}

VacancyOutcome vacancy_getRefusal(const uint8_t status) {
	if (status >= VacancyStatusRelationsFirst && status <= VacancyStatusRelationsLast) {
		return VacancyRelations;
	}
	switch (status) {
		case VacancyStatusLowScore: return VacancyLowScore;
		case VacancyStatusWage: return VacancyWage;
		case VacancyStatusClosed: return VacancyClosed;
		case VacancyStatusNewJob: return VacancyNewJob;
		default: return VacancyNotAllowed;
	}
}

static int getRank(const Vacancy *vacancy) {
	return vacancy->outcome == VacancyAccepted ? 0 : vacancy->outcome == VacancyUnlisted ? 1 : 2;
}

static double getCloseness(const Vacancy *vacancy) {
	return (double)vacancy->score / (vacancy->toBeat > 0 ? vacancy->toBeat : 1);
}

static int compareVacancies(const void *left, const void *right) {
	const Vacancy *a = left;
	const Vacancy *b = right;
	const int rank = getRank(a) - getRank(b);
	if (rank) {
		return rank;
	}
	const double closenessA = getCloseness(a);
	const double closenessB = getCloseness(b);
	const int closeness = (closenessA < closenessB) - (closenessA > closenessB);
	return closeness ? closeness : strcmp(a->name, b->name);
}

void vacancy_sort(Vacancy *vacancies, const size_t count) {
	qsort(vacancies, count, sizeof *vacancies, compareVacancies);
}

// "1,234,567".
static void formatNumber(const int32_t number, char out[static VacancyNumberLength]) {
	char digits[VacancyNumberLength];
	const int length = snprintf(digits, sizeof digits, "%d", (int)number);
	char *at = out;
	for (int i = 0; i < length; ++i) {
		*at++ = digits[i];
		const int left = length - i - 1;
		if (left && left % 3 == 0 && digits[i] != '-') {
			*at++ = ',';
		}
	}
	*at = 0;
}

static const char *getReason(const VacancyOutcome outcome) {
	switch (outcome) {
		case VacancyAccepted: return "Should accept you";
		case VacancyUnlisted: return "Too early to say: its candidates aren't listed yet";
		case VacancyLowScore: return "Your score is too low";
		case VacancyWage: return "You earn more than it would pay";
		case VacancyClosed: return "The shortlist is closed";
		case VacancyRelations: return "Bad relations or a rivalry with the club";
		case VacancyNewJob: return "Under 30 days in your current job";
		case VacancyNotAllowed: return "The game doesn't let you have it";
		case VacancyNobody: return "Nobody is good enough yet, so it appoints no one";
	}
	return "";
}

bool vacancy_formatLine(const Vacancy *vacancy, char *out, const size_t size) {
	char score[VacancyNumberLength];
	char toBeat[VacancyNumberLength] = "";
	char wages[64] = "";
	char ageGroup[8] = "";
	if (vacancy->ageLimit) {
		(void)snprintf(ageGroup, sizeof ageGroup, " U%u", (unsigned)vacancy->ageLimit);
	}
	formatNumber(vacancy->score, score);
	if (vacancy->toBeat != VacancyNoScore) {
		formatNumber(vacancy->toBeat, toBeat);
	}
	if (vacancy->outcome == VacancyWage) {
		char wage[VacancyNumberLength];
		char limit[VacancyNumberLength];
		formatNumber(vacancy->wage, wage);
		formatNumber(vacancy->wageLimit, limit);
		(void)snprintf(wages, sizeof wages, " (%s against %s)", wage, limit);
	}
	const int written = snprintf(
		out,
		size,
		"\t%s%s\t%s\t%s\t%s\t%s%s%s\n",
		vacancy->name[0] ? vacancy->name : "(unknown)",
		ageGroup,
		vacancy->outcome == VacancyAccepted   ? "Yes"
		: vacancy->outcome == VacancyUnlisted ? "Maybe"
																					: "No",
		score,
		toBeat,
		vacancy->applied ? "Applied. " : "",
		getReason(vacancy->outcome),
		wages
	);
	return written > 0 && (size_t)written < size;
}
