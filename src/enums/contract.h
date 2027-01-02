// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once


enum ContractLimit {
	ContractClauseCapacity = 24,   // clauses in an offer or a demand
	ContractDealCapacity = 6,      // one a year: to the demand's day in this year and the next five
	ContractMinimumDays = 30,      // shorter contracts aren't listed
	ContractNameLength = 201,      // a person's name: DatabaseNameLength + 1
	ContractLineLength = 512,      // a formatted deal
	ContractMoneyLength = 24,      // "£1.35M"
	ContractSeasonLength = 16,     // "12.5"
	ContractSeasonBoxLength = 5,   // characters in an estimate's box
	ContractFeeBoxLength = 9,      // digits in the fee's box
	ContractMaxFee = 500000000,    // the game's own limit on a clause's amount
	ContractMaxWage = 20000000,    // a week: where the search for a wage gives up
	ContractNoScore = -9999999,    // what the game stores before the first offer
	ContractWeeksPerYear = 52,     // as the game turns a weekly wage into a year's
	ContractTenthsPerWeek = 520,   // what turns tenths a season into times a week
	ContractSampleAmount = 100000, // the bonus an estimate is measured with
	ContractMinimumStep = 2000,    // a year: each haggling offer is at least this much better
};

// Not given: the game's own estimate is used.
#define CONTRACT_USE_ESTIMATE UINT32_MAX

// The game's clause types the tool offers, or names.
enum ContractClauseType {
	ClauseMinimumFee = 0,
	ClauseRelegation = 1,
	ClauseNonPromotion = 2,
	ClauseForeign = 16,
	ClauseHigherDivision = 17,
	ClauseDomestic = 18,
	ClauseMainContinental = 27,
	ClauseContinental = 31,
	ClauseAppearance = 32,
	ClauseGoal = 33,
	ClauseCleanSheet = 34,
	ClauseUnusedSubstitute = 38,
	ClauseAssist = 39,
	ClauseTypeCount = 42,
};

// The bonuses paid by the match, in the order of the window's boxes.
typedef enum ContractBonus {
	BonusAppearance,
	BonusUnusedSubstitute,
	BonusGoal,
	BonusCleanSheet,
	BonusAssist,
	BonusCount,
} ContractBonus;

// The demands an offer can be scored against.
typedef enum ContractDemand {
	DemandNow,   // as it stands
	DemandNext,  // after the cut this round's offer earns: what the offer is judged by
	DemandFinal, // with no padding left: his true demand
	DemandCount,
} ContractDemand;

// Why the talks can't be planned.
typedef enum ContractOutcome {
	ContractPlanned,
	ContractNoHuman,
	ContractNoTalks,
	ContractNoDemand,
	ContractFinished,
	ContractNotPlayer,
	ContractUnreadable,
} ContractOutcome;
