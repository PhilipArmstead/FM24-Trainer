// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once


enum VacancyLimit {
	VacancyCapacity = 128,     // manager vacancies listed
	VacancyNameLength = 201,   // a club's or nation's name: DatabaseNameLength + 1
	VacancyLineLength = 512,   // a formatted line
	VacancyNumberLength = 16,  // a grouped 32-bit number
	VacancyListedToBeat = 5,   // a club wants applicants to beat this place on its list
	VacancyNoScore = -1,       // no score to beat is known
	VacancyBonusLimit = 70000, // applying adds 15% to a score up to this, 10% to a higher one
};

// What would happen to an application. The first two sort first.
typedef enum VacancyOutcome {
	VacancyAccepted,
	VacancyUnlisted,   // good enough so far, but the club has not listed its candidates yet
	VacancyLowScore,   // someone better is listed
	VacancyWage,       // the manager earns more than the club would pay
	VacancyClosed,     // the shortlist is drawn up
	VacancyRelations,  // the club or its fans would not have him
	VacancyNewJob,     // under 30 days in his job
	VacancyNotAllowed, // the game would not let him apply, or not consider him
	VacancyNobody,     // no candidate is good enough: nobody is appointed for now
} VacancyOutcome;

// Why the game turned an applicant down (his record's ApplicantStatus).
enum VacancyStatus {
	VacancyStatusApplied = 1,
	VacancyStatusLowScore = 2,
	VacancyStatusWage = 3,
	VacancyStatusClosed = 5,
	VacancyStatusRelationsFirst = 6,
	VacancyStatusRelationsLast = 10,
	VacancyStatusNewJob = 11,
};
