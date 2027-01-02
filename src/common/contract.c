// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/contract.h"

#include "common/training_schedule.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>


static const uint8_t bonusClauses[BonusCount] = {
	[BonusAppearance] = ClauseAppearance,
	[BonusUnusedSubstitute] = ClauseUnusedSubstitute,
	[BonusGoal] = ClauseGoal,
	[BonusCleanSheet] = ClauseCleanSheet,
	[BonusAssist] = ClauseAssist,
};

static int32_t getPowerOfTen(const int32_t amount) {
	int32_t unit = 1;
	while (amount / unit >= 1000) {
		unit *= 10;
	}
	return unit;
}

int32_t contract_roundDown(const int32_t amount) {
	const int32_t unit = getPowerOfTen(amount);
	return amount / unit * unit;
}

int32_t contract_roundUp(const int32_t amount) {
	const int32_t rounded = contract_roundDown(amount);
	return rounded == amount ? amount : rounded + getPowerOfTen(amount);
}

static int32_t
getScore(const ContractTalks *talks, const ContractDemand demand, const ContractOffer *offer) {
	return talks->score(talks->context, demand, offer);
}

static void addClause(ContractOffer *offer, const ContractClause clause) {
	if (offer->clauseCount < ContractClauseCapacity) {
		offer->clauses[offer->clauseCount++] = clause;
	}
}

// What £1 a week of the clause's amount is worth to him, as times a season (in tenths): the share
// he counts a bonus at is 0.85.
static uint32_t
measureSeason(const ContractTalks *talks, const ContractOffer *bare, const uint8_t type) {
	ContractOffer with = *bare;
	addClause(&with, (ContractClause){.amount = ContractSampleAmount, .number = -1, .type = type});
	const double gain = getScore(talks, DemandNow, &with) - getScore(talks, DemandNow, bare);
	return gain > 0
					 ? (uint32_t)(gain / 0.85 * (int)ContractTenthsPerWeek / (int)ContractSampleAmount + 0.5)
					 : 0;
}

// What a bonus costs a week, paid that many times (tenths) a season.
static double getWeeklyCost(const int32_t amount, const uint32_t season) {
	return (double)amount * season / (int)ContractTenthsPerWeek;
}

// The highest minimum fee he counts in full: his value, or 0 if he can't have the clause.
static uint32_t measureValue(const ContractTalks *talks, const ContractOffer *bare) {
	ContractOffer with = *bare;
	if (!talks->allows(talks->context, bare, ClauseMinimumFee)) {
		return 0;
	}
	addClause(&with, (ContractClause){.amount = 1, .number = -1, .type = ClauseMinimumFee});
	const int32_t full = getScore(talks, DemandNow, &with);
	if (full <= getScore(talks, DemandNow, bare)) {
		return 0;
	}
	int32_t low = 1;
	int32_t high = ContractMaxFee;
	while (high - low > 1) {
		const int32_t middle = low + (high - low) / 2;
		with.clauses[with.clauseCount - 1].amount = middle;
		*(getScore(talks, DemandNow, &with) == full ? &low : &high) = middle;
	}
	return (uint32_t)contract_roundDown(low);
}

// Fills in the estimates the request leaves out.
static void completeRequest(const ContractTalks *talks, ContractRequest *request) {
	ContractOffer bare = talks->demands[DemandNow];
	bare.clauseCount = 0;
	if (request->fee == CONTRACT_USE_ESTIMATE) {
		request->fee = measureValue(talks, &bare);
	}
	for (int i = 0; i < BonusCount; ++i) {
		if (request->seasons[i] == CONTRACT_USE_ESTIMATE) {
			request->seasons[i] = measureSeason(talks, &bare, bonusClauses[i]);
		}
	}
}

static int findBonus(const uint8_t type) {
	int bonus = 0;
	while (bonus < BonusCount && bonusClauses[bonus] != type) {
		++bonus;
	}
	return bonus;
}

// The clauses he won't drop, and the match bonuses he wants that cost less than the wage they
// save.
static void addBonuses(
	const ContractTalks *talks,
	const ContractDemand target,
	const ContractRequest *request,
	ContractOffer *offer
) {
	const ContractOffer *demand = &talks->demands[target];
	for (size_t i = 0; i < demand->clauseCount; ++i) {
		ContractClause clause = demand->clauses[i];
		const int bonus = findBonus(clause.type);
		if (clause.type < ClauseTypeCount && talks->locked[clause.type]) {
			addClause(offer, clause);
		} else if (bonus < BonusCount) {
			clause.amount = contract_roundUp(clause.amount);
			ContractOffer with = *offer;
			addClause(&with, clause);
			const double gain = getScore(talks, target, &with) - getScore(talks, target, offer);
			if (getWeeklyCost(clause.amount, request->seasons[bonus]) < gain) {
				*offer = with;
			}
		}
	}
}

// The most the screen lets an agent have: 3% of the wages and the signing fee.
static int32_t getAgentCap(const ContractOffer *offer, const int32_t weeks) {
	return contract_roundDown((int32_t)(((int64_t)offer->wage * weeks + offer->signingFee) * 3 /
																			100));
}

// The agent's fee that saves the most wages for its cost. He counts a shortfall several times over
// past certain shares of the demand, so only those are worth trying.
static int32_t chooseAgentFee(
	const ContractTalks *talks,
	const ContractDemand target,
	const ContractOffer *offer,
	const int32_t weeks
) {
	ContractOffer with = *offer;
	const int32_t cap = getAgentCap(offer, weeks);
	const int32_t without = getScore(talks, target, offer);
	int32_t best = 0;
	int64_t bestSaving = 0;
	for (int quarters = 1; quarters <= 4; quarters *= 2) {
		const int32_t fee = contract_roundUp(talks->demands[target].agentFee / 4 * quarters + 4);
		with.agentFee = fee < cap ? fee : cap;
		const int64_t saving =
			(int64_t)(getScore(talks, target, &with) - without) * weeks - with.agentFee;
		if (saving > bestSaving) {
			best = with.agentFee;
			bestSaving = saving;
		}
	}
	return best;
}

static bool addReleaseClause(
	const ContractTalks *talks,
	ContractOffer *offer,
	const uint8_t type,
	const uint32_t fee
) {
	for (size_t i = 0; i < offer->clauseCount; ++i) {
		if (offer->clauses[i].type == type) {
			return false; // one he won't drop
		}
	}
	if (!talks->allows(talks->context, offer, type)) {
		return false;
	}
	addClause(offer, (ContractClause){.amount = (int32_t)fee, .number = -1, .type = type});
	return true;
}

// Adds the release clauses worth the most to him among those the game allows together.
static void addReleaseClauses(
	const ContractTalks *talks,
	const ContractDemand target,
	const uint32_t fee,
	ContractOffer *offer
) {
	// The game allows at most these two together of the clauses for any club, or some clubs.
	static const uint8_t sets[][2] = {
		{ClauseMinimumFee, ClauseMinimumFee},
		{ClauseForeign, ClauseDomestic},
		{ClauseForeign, ClauseHigherDivision},
		{ClauseMainContinental, ClauseMainContinental},
		{ClauseContinental, ClauseContinental},
	};
	static const uint8_t extras[] = {ClauseRelegation, ClauseNonPromotion};
	const ContractOffer without = *offer;
	int32_t best = getScore(talks, target, offer);
	for (size_t i = 0; i < sizeof sets / sizeof sets[0]; ++i) {
		ContractOffer with = without;
		for (int j = 0; j < 2; ++j) {
			(void)addReleaseClause(talks, &with, sets[i][j], fee);
		}
		const int32_t score = getScore(talks, target, &with);
		if (score > best) {
			best = score;
			*offer = with;
		}
	}
	for (size_t i = 0; i < sizeof extras; ++i) {
		ContractOffer with = *offer;
		if (addReleaseClause(talks, &with, extras[i], fee)) {
			const int32_t score = getScore(talks, target, &with);
			if (score > best) {
				best = score;
				*offer = with;
			}
		}
	}
}

// The lowest weekly wage with which the offer scores `needed` against the demand; 0 if none does.
static int32_t findWage(
	const ContractTalks *talks,
	const ContractDemand demand,
	ContractOffer offer,
	const int32_t needed
) {
	int32_t low = 0;
	int32_t high = ContractMaxWage;
	offer.wage = high;
	if (getScore(talks, demand, &offer) < needed) {
		return 0;
	}
	while (high - low > 1) {
		offer.wage = low + (high - low) / 2;
		*(getScore(talks, demand, &offer) >= needed ? &high : &low) = offer.wage;
	}
	return high;
}

// 1% of the demanded wage: what an offer must be above its mark by.
static int32_t getMargin(const ContractTalks *talks, const ContractDemand demand) {
	return talks->demands[demand].wage / 100 + 1;
}

// A weekly wage as a round one a year, no lower.
static int32_t getYearlyWage(const int32_t weekly) {
	return contract_roundUp(weekly * ContractWeeksPerYear);
}

// The lowest weekly wage with which the offer doesn't count as worse than the last one, which
// would stop the demand from falling. 0 if none does.
static int32_t findWageForCut(const ContractTalks *talks, const ContractOffer *offer) {
	return talks->storedScore == ContractNoScore
					 ? 1
					 : findWage(talks, DemandNow, *offer, talks->storedScore + getMargin(talks, DemandNow));
}

// The lowest weekly wage that closes the deal; 0 if none does.
static int32_t findClosingWage(
	const ContractTalks *talks,
	const ContractDemand target,
	const bool closing,
	const ContractOffer *offer
) {
	const int32_t wage = findWage(talks, target, *offer, getMargin(talks, target));
	const int32_t forCut = closing && !talks->stalled ? findWageForCut(talks, offer) : 1;
	return !wage || !forCut ? 0 : wage > forCut ? wage : forCut;
}

// What to offer this round, in £ a year: below the closing wage by a step for each round left, but
// no worse than the last offer, and not so low that it draws a warning early.
static int32_t getWageNow(const ContractTalks *talks, const ContractDeal *deal) {
	const int32_t step = contract_roundUp(deal->wageFinal / 100);
	const int32_t planned =
		deal->wageFinal - talks->roundsLeft * (step > ContractMinimumStep ? step : ContractMinimumStep);
	int32_t needed = findWageForCut(talks, &deal->offer);
	if (talks->roundsLeft > 1) {
		// He takes a shortfall of up to 60% of the demand, falling to none in the last round; this
		// keeps a tenth of it in hand.
		const double allowed =
			0.6 * 0.9 * (talks->roundsLeft - 1) / (talks->roundsUsed + talks->roundsLeft - 1);
		const int32_t patient = findWage(
			talks, DemandNext, deal->offer, -(int32_t)(allowed * talks->demands[DemandNext].wage)
		);
		needed = needed > patient ? needed : patient;
	}
	const int32_t lowest = getYearlyWage(needed);
	return planned > lowest ? contract_roundUp(planned) : lowest;
}

// The cheapest deal until `deal->offer.end`; false if he would sign none.
static bool planDeal(
	const ContractTalks *talks,
	const ContractDemand target,
	const ContractPlan *plan,
	ContractDeal *deal
) {
	const ContractRequest *request = &plan->request;
	ContractOffer *offer = &deal->offer;
	const int32_t weeks = deal->days / ScheduleDays;
	offer->wage = talks->demands[target].wage;
	// Of a signing fee he counts 95%, and of a yearly rise 75%: wages are always cheaper.
	addBonuses(talks, target, request, offer);
	offer->agentFee = chooseAgentFee(talks, target, offer, weeks);
	if (request->release && request->fee) {
		addReleaseClauses(talks, target, request->fee, offer);
	}
	int32_t wage = findClosingWage(talks, target, plan->closing, offer);
	offer->wage = wage;
	const int32_t cap = getAgentCap(offer, weeks);
	if (wage && offer->agentFee > cap) {
		offer->agentFee = cap;
		wage = findClosingWage(talks, target, plan->closing, offer);
	}
	if (!wage) {
		return false;
	}
	deal->wageFinal = getYearlyWage(wage);
	deal->wageNow = plan->closing ? deal->wageFinal : getWageNow(talks, deal);
	if (deal->wageNow > deal->wageFinal) {
		deal->wageFinal = deal->wageNow;
	}
	offer->wage = deal->wageFinal / ContractWeeksPerYear;
	double cost = (double)offer->wage * weeks + offer->agentFee;
	for (size_t i = 0; i < offer->clauseCount; ++i) {
		const int bonus = findBonus(offer->clauses[i].type);
		if (bonus < BonusCount) {
			cost += getWeeklyCost(offer->clauses[i].amount, request->seasons[bonus]) * weeks;
		}
	}
	deal->cost = (int64_t)cost;
	return true;
}

// The same day of another year: from March on it is counted from the year's end, as leap days come
// before it.
static GameDate getSameDay(const GameDate date, const uint16_t year) {
	const GameDate newYear = {(uint16_t)((date.day & ~GameDateDayMask) | 1), year};
	const GameDate itsNewYear = {newYear.day, date.year};
	const GameDate next = {newYear.day, (uint16_t)(year + 1)};
	const GameDate itsNext = {newYear.day, (uint16_t)(date.year + 1)};
	const int32_t day = date.day & GameDateDayMask;
	if (day <= 59) {
		return trainingSchedule_addDays(newYear, day - 1);
	}
	const int32_t itsLength =
		trainingSchedule_getDayNumber(itsNext) - trainingSchedule_getDayNumber(itsNewYear);
	return trainingSchedule_addDays(next, day - 1 - itsLength);
}

void contract_plan(const ContractTalks *talks, ContractPlan *plan) {
	const ContractOffer *demand = &talks->demands[DemandNow];
	plan->closing = !plan->request.haggle || talks->warned || talks->stalled ||
									talks->roundsLeft <= 0 ||
									talks->demands[DemandNext].wage <= talks->demands[DemandFinal].wage;
	plan->warningNext = !plan->closing && talks->roundsLeft == 1;
	plan->roundsLeft = talks->roundsLeft;
	plan->demandNext = talks->demands[DemandNext].wage * ContractWeeksPerYear;
	plan->demandTrue = talks->demands[DemandFinal].wage * ContractWeeksPerYear;
	plan->count = 0;
	completeRequest(talks, &plan->request);
	for (int year = 0; year < ContractDealCapacity; ++year) {
		ContractDeal deal = {
			.offer.end = getSameDay(demand->end, (uint16_t)(talks->start.year + year))};
		deal.days =
			trainingSchedule_getDayNumber(deal.offer.end) - trainingSchedule_getDayNumber(talks->start);
		if (deal.days >= ContractMinimumDays &&
				(!talks->endLocked || deal.offer.end.year == demand->end.year) &&
				planDeal(talks, plan->closing ? DemandNext : DemandFinal, plan, &deal)) {
			plan->deals[plan->count++] = deal;
		}
	}
}

void contract_formatMoney(const int64_t amount, char out[static ContractMoneyLength]) {
	const bool millions = amount >= 999500;
	const double shown = (double)amount / (millions ? 1000000 : amount >= 1000 ? 1000 : 1);
	const int decimals = amount < 1000 ? 0 : shown < 9.995 ? 2 : shown < 99.95 ? 1 : 0;
	char number[ContractMoneyLength - 4];
	(void)snprintf(number, sizeof number, "%.*f", decimals, shown);
	if (decimals) { // "1.50" is "1.5", "2.00" is "2"
		char *end = number + strlen(number);
		while (end[-1] == '0') {
			*--end = 0;
		}
		if (end[-1] == '.') {
			end[-1] = 0;
		}
	}
	(void)snprintf(
		out,
		ContractMoneyLength,
		"\xC2\xA3%s%s",
		number,
		millions         ? "M"
		: amount >= 1000 ? "K"
										 : ""
	);
}

uint32_t contract_parseSeason(const char *text) {
	char *end = NULL;
	const double number = strtod(text, &end);
	return text[0] >= '0' && text[0] <= '9' && !*end && number < 1000 ? (uint32_t)(number * 10 + 0.5)
																																		: CONTRACT_USE_ESTIMATE;
}

void contract_formatSeason(const uint32_t tenths, char out[static ContractSeasonLength]) {
	const unsigned whole = tenths / 10;
	const unsigned tenth = tenths % 10;
	(void)(tenth ? snprintf(out, ContractSeasonLength, "%u.%u", whole, tenth)
							 : snprintf(out, ContractSeasonLength, "%u", whole));
}

bool contract_formatRequest(const ContractRequest *request, char *out, const size_t size) {
	const uint32_t *seasons = request->seasons;
	const int written = snprintf(
		out,
		size,
		"%u,%u,%u,%u,%u,%u,%u,%u,%u",
		(unsigned)request->haggle,
		(unsigned)request->release,
		(unsigned)request->player,
		(unsigned)request->fee,
		(unsigned)seasons[BonusAppearance],
		(unsigned)seasons[BonusUnusedSubstitute],
		(unsigned)seasons[BonusGoal],
		(unsigned)seasons[BonusCleanSheet],
		(unsigned)seasons[BonusAssist]
	);
	return written > 0 && (size_t)written < size;
}

bool contract_parseRequest(const char *text, ContractRequest *request) {
	uint32_t *const numbers[] = {
		&request->haggle,
		&request->release,
		&request->player,
		&request->fee,
		&request->seasons[BonusAppearance],
		&request->seasons[BonusUnusedSubstitute],
		&request->seasons[BonusGoal],
		&request->seasons[BonusCleanSheet],
		&request->seasons[BonusAssist],
	};
	const size_t count = sizeof numbers / sizeof numbers[0];
	for (size_t i = 0; i < count; ++i) {
		char *end = NULL;
		errno = 0;
		const unsigned long number = strtoul(text, &end, 10);
		if (text[0] < '0' || text[0] > '9' || errno || *end != (i + 1 < count ? ',' : 0)) {
			return false;
		}
		*numbers[i] = (uint32_t)number;
		text = end + 1;
	}
	return request->haggle <= 1 && request->release <= 1 &&
				 (request->fee <= ContractMaxFee || request->fee == CONTRACT_USE_ESTIMATE);
}

static const char *getBonusName(const uint8_t type) {
	switch (type) {
		case ClauseAppearance: return "Appearance";
		case ClauseGoal: return "Goal";
		case ClauseCleanSheet: return "Clean sheet";
		case ClauseUnusedSubstitute: return "Unused substitute";
		case ClauseAssist: return "Assist";
		default: return NULL;
	}
}

static const char *getReleaseName(const uint8_t type) {
	switch (type) {
		case ClauseMinimumFee: return "Minimum fee";
		case ClauseRelegation: return "Relegation";
		case ClauseNonPromotion: return "Non-promotion";
		case ClauseForeign: return "Foreign";
		case ClauseHigherDivision: return "Higher division";
		case ClauseDomestic: return "Domestic";
		case ClauseMainContinental: return "Main continental";
		case ClauseContinental: return "Continental";
		default: return NULL;
	}
}

// Appends "<name> <amount>" to a list.
static void
appendTerm(char out[static ContractLineLength], const char *name, const int32_t amount) {
	char money[ContractMoneyLength];
	const size_t length = strlen(out);
	contract_formatMoney(amount, money);
	(void)snprintf(
		out + length, ContractLineLength - length, "%s%s %s", length ? ", " : "", name, money
	);
}

bool contract_formatDeal(const ContractDeal *deal, char *out, const size_t size) {
	char now[ContractMoneyLength];
	char final[ContractMoneyLength];
	char agent[ContractMoneyLength];
	char cost[ContractMoneyLength];
	char until[32] = "";
	char bonuses[ContractLineLength] = "";
	char releases[ContractLineLength] = "";
	const int months = (int)(deal->days / 30.44 + 0.5);
	contract_formatMoney(deal->wageNow, now);
	contract_formatMoney(deal->wageFinal, final);
	contract_formatMoney(deal->offer.agentFee, agent);
	contract_formatMoney(deal->cost, cost);
	(void)trainingSchedule_formatDate(deal->offer.end, until, sizeof until);
	for (size_t i = 0; i < deal->offer.clauseCount; ++i) {
		const ContractClause *clause = &deal->offer.clauses[i];
		const char *release = getReleaseName(clause->type);
		const char *bonus = getBonusName(clause->type);
		if (release) {
			appendTerm(releases, release, clause->amount);
		} else if (bonus) {
			appendTerm(bonuses, bonus, clause->amount);
		} else {
			const size_t length = strlen(bonuses);
			(void)snprintf(
				bonuses + length, sizeof bonuses - length, "%sthe clause he won't drop", length ? ", " : ""
			);
		}
	}
	const int written = snprintf(
		out,
		size,
		"\t%dy %dm\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n",
		months / 12,
		months % 12,
		until,
		now,
		final,
		agent,
		cost,
		bonuses[0] ? bonuses : "None",
		releases[0] ? releases : "None"
	);
	return written > 0 && (size_t)written < size;
}
