// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

// Manager vacancies: their order and text, here so they can be tested without the game.
#pragma once

#include "types/vacancy.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>


// A score with the bonus the game gives those who apply.
int32_t vacancy_addBonus(int32_t score);

// Whether a wage stops a club from hiring its earner (0 is no wage).
bool vacancy_isWageTooHigh(int32_t wage, int32_t limit);

// Why an application with this ApplicantStatus was turned down.
VacancyOutcome vacancy_getRefusal(uint8_t status);

// Sorts the accepting ones first, then those without a list yet, then the rest; the closest to (or
// furthest above) their score to beat first within each.
void vacancy_sort(Vacancy *vacancies, size_t count);

// "\t<name>\t<verdict>\t<score>\t<score to beat>\t<why>\n"; false if it doesn't fit.
bool vacancy_formatLine(const Vacancy *vacancy, char *out, size_t size);
