// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/training_schedule.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>


static int32_t getDaysBeforeYear(int32_t year);
static bool isLeapYear(int32_t year);

int32_t trainingSchedule_getDayNumber(const GameDate date) {
	return getDaysBeforeYear(date.year) + (date.day & GameDateDayMask) - 1;
}

GameDate trainingSchedule_addDays(const GameDate date, const int32_t days) {
	const int32_t number = trainingSchedule_getDayNumber(date) + days;
	int32_t year = GameDateEpochYear + number / 366; // never past the right year
	while (getDaysBeforeYear(year + 1) <= number) {
		++year;
	}
	const int32_t day = number - getDaysBeforeYear(year) + 1;
	return (GameDate){(uint16_t)((date.day & ~GameDateDayMask) | day), (uint16_t)year};
}

bool trainingSchedule_isInWeek(const GameDate weekStart, const GameDate date) {
	const int32_t offset =
		trainingSchedule_getDayNumber(date) - trainingSchedule_getDayNumber(weekStart);
	return offset >= 0 && offset < ScheduleDays;
}

size_t trainingSchedule_listWeeks(
	const GameDate weekStart,
	const GameDate seasonEnd,
	GameDate *weeks,
	const size_t capacity
) {
	const int32_t end = trainingSchedule_getDayNumber(seasonEnd);
	size_t count = 0;
	for (int32_t days = ScheduleDays; count < capacity; days += ScheduleDays) {
		const GameDate week = trainingSchedule_addDays(weekStart, days);
		if (trainingSchedule_getDayNumber(week) >= end) {
			break;
		}
		weeks[count++] = week;
	}
	return count;
}

void trainingSchedule_copyDays(uint8_t *week, const uint8_t *source) {
	memcpy(week, source, ScheduleWeekDaysSize);
	for (size_t day = 0; day < ScheduleDays; ++day) {
		for (size_t slot = 0; slot < ScheduleModulesPerDay; ++slot) {
			uint8_t *at = week + day * ScheduleDaySize + ScheduleDayFirstModule + slot * sizeof(uint16_t);
			uint16_t module = 0;
			memcpy(&module, at, sizeof module);
			if (module == ScheduleModuleMatch) {
				module = ScheduleModuleNone;
				memcpy(at, &module, sizeof module);
			}
		}
	}
}

bool trainingSchedule_formatDate(const GameDate date, char *out, const size_t size) {
	static const char *const months[] = {
		"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
	int monthDays[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
	monthDays[1] += isLeapYear(date.year);
	int day = date.day & GameDateDayMask;
	size_t month = 0;
	while (month < 11 && day > monthDays[month]) {
		day -= monthDays[month++];
	}
	const int written = snprintf(out, size, "%d %s %u", day, months[month], (unsigned)date.year);
	return written > 0 && (size_t)written < size;
}

bool trainingSchedule_formatTeamLabel(
	char *out,
	const size_t size,
	const char *club,
	const bool managerTeam,
	const unsigned ageLimit,
	const unsigned other
) {
	const int written = managerTeam ? snprintf(out, size, "%s", club)
											: ageLimit < ScheduleNoAgeLimit
												? snprintf(out, size, "%s U%u", club, ageLimit)
												: snprintf(out, size, "%s (%u)", club, other);
	return written > 0 && (size_t)written < size;
}

bool trainingSchedule_formatTeamLine(
	char *out,
	const size_t size,
	const uint32_t index,
	const char *label
) {
	const int written = snprintf(out, size, "%u\t%s\n", (unsigned)index, label);
	return written > 0 && (size_t)written < size;
}

bool trainingSchedule_parseTeamLine(const char *line, uint32_t *index, const char **label) {
	if (line[0] < '0' || line[0] > '9') {
		return false;
	}
	char *tab = NULL;
	errno = 0;
	const unsigned long value = strtoul(line, &tab, 10);
	if (errno || value > UINT32_MAX || *tab != '\t' || !tab[1]) {
		return false;
	}
	*index = (uint32_t)value;
	*label = tab + 1;
	return true;
}

// Days from 1 Jan 1600 to 1 Jan of `year` (1600 or later).
static int32_t getDaysBeforeYear(const int32_t year) {
	const int32_t leapYears = (year - 1597) / 4 - (year - 1501) / 100 + (year - 1201) / 400;
	return 365 * (year - GameDateEpochYear) + leapYears;
}

static bool isLeapYear(const int32_t year) {
	return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
}
