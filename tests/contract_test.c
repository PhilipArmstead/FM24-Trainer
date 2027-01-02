// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/contract.h"
#include "common/training_schedule.h"
#include "test.h"
#include "trainer/table.h"

#include <string.h>


enum {
	TestValue = 1520000,
	TestWage = 3630,
	TestTrueWage = 3165,
};

static int32_t getWeeks(const GameDate start, const GameDate end) {
	return (trainingSchedule_getDayNumber(end) - trainingSchedule_getDayNumber(start)) / 7;
}

// A player valuing offers by the knowledge base's rules, without the game's special cases: wages at
// 1:1, 80% of the fee an agent is short, appearances (5.2 a season) at 85%, the minimum fee clause
// at 40% of the demand up to his value.
static int32_t scoreSimply(void *context, const ContractDemand demand, const ContractOffer *offer) {
	const ContractTalks *talks = context;
	const ContractOffer *wanted = &talks->demands[demand];
	const int32_t missing = wanted->agentFee - offer->agentFee;
	double score = wanted->wage * 0.05 + offer->wage - wanted->wage;
	score -= missing > 0 ? missing * 0.8 / getWeeks(talks->start, offer->end) : 0;
	for (size_t i = 0; i < wanted->clauseCount; ++i) {
		score -= wanted->clauses[i].amount * 0.085;
	}
	for (size_t i = 0; i < offer->clauseCount; ++i) {
		const ContractClause *clause = &offer->clauses[i];
		score += clause->type == ClauseAppearance ? clause->amount * 0.085
						 : clause->type == ClauseMinimumFee && clause->amount <= TestValue ? wanted->wage * 0.4
																																							 : 0;
	}
	return (int32_t)score;
}

static bool allowsMinimumFee(void *context, const ContractOffer *offer, const uint8_t type) {
	(void)context;
	(void)offer;
	return type == ClauseMinimumFee;
}

static ContractOffer createDemand(const int32_t wage) {
	return (ContractOffer){
		.wage = wage,
		.signingFee = wage * 11,
		.agentFee = wage * 3 / 2,
		.end = {181, 2030},
		.clauseCount = 1,
		.clauses = {{.amount = wage * 3 / 10, .number = -1, .type = ClauseAppearance}},
	};
}

static ContractTalks createTalks(void) {
	return (ContractTalks){
		.score = scoreSimply,
		.allows = allowsMinimumFee,
		.demands = {createDemand(TestWage), createDemand(TestWage - 100), createDemand(TestTrueWage)},
		.start = {33, 2028},
		.storedScore = ContractNoScore,
		.roundsLeft = 3,
	};
}

static ContractPlan plan(ContractTalks *talks, const bool haggle, const bool release) {
	static const ContractRequest estimates = {
		.fee = CONTRACT_USE_ESTIMATE,
		.seasons =
			{
				CONTRACT_USE_ESTIMATE,
				CONTRACT_USE_ESTIMATE,
				CONTRACT_USE_ESTIMATE,
				CONTRACT_USE_ESTIMATE,
				CONTRACT_USE_ESTIMATE,
			},
	};
	ContractPlan found = {.request = estimates};
	found.request.haggle = haggle;
	found.request.release = release;
	talks->context = talks;
	contract_plan(talks, &found);
	return found;
}

TEST(contract_estimates_what_the_request_leaves_out) {
	ContractTalks talks = createTalks();
	const ContractPlan found = plan(&talks, true, false);
	ASSERT_INT_EQ((int)found.request.seasons[BonusAppearance], 52); // 5.2
	ASSERT_INT_EQ((int)found.request.seasons[BonusGoal], 0);
	ASSERT_INT_EQ((int)found.request.fee, TestValue);
}

TEST(contract_lists_a_deal_for_each_length) {
	ContractTalks talks = createTalks();
	ContractPlan found = plan(&talks, true, false);
	ASSERT_INT_EQ((int)found.count, 6);
	ASSERT_INT_EQ(found.deals[0].offer.end.day, 182); // 30 June of a leap year
	ASSERT_INT_EQ(found.deals[2].offer.end.day, 181);
	ASSERT_INT_EQ(found.deals[2].days, 879);
	talks.endLocked = true;
	found = plan(&talks, true, false);
	ASSERT_INT_EQ((int)found.count, 1);
	ASSERT_INT_EQ(found.deals[0].offer.end.year, 2030);
}

// The closing offer clears the true demand by 1% and no more than rounding, without the signing fee
// and the bonus, which cost more than they save.
TEST(contract_closes_just_above_the_true_demand) {
	ContractTalks talks = createTalks();
	const ContractPlan found = plan(&talks, true, false);
	for (size_t i = 0; i < found.count; ++i) {
		const ContractDeal *deal = &found.deals[i];
		const int32_t score = scoreSimply(&talks, DemandFinal, &deal->offer);
		ASSERT_BOOL_EQ(score >= TestTrueWage / 100 && score < TestTrueWage / 100 + 25, true);
		ASSERT_INT_EQ((int)deal->offer.clauseCount, 0);
		ASSERT_INT_EQ(deal->offer.signingFee, 0);
		ASSERT_BOOL_EQ(
			deal->cost == (int64_t)deal->offer.wage * (deal->days / 7) + deal->offer.agentFee, true
		);
	}
	ASSERT_BOOL_EQ(found.closing, false);
}

TEST(contract_offers_bonuses_expected_to_be_rare) {
	ContractTalks talks = createTalks();
	ContractPlan found = plan(&talks, true, false);
	const int64_t without = found.deals[2].cost;
	found.request.seasons[BonusAppearance] = 10; // one appearance
	contract_plan(&talks, &found);
	ASSERT_INT_EQ((int)found.deals[2].offer.clauseCount, 1);
	ASSERT_INT_EQ(found.deals[2].offer.clauses[0].amount, 949);
	ASSERT_BOOL_EQ(found.deals[2].cost < without, true);
}

TEST(contract_haggles_upwards) {
	ContractTalks talks = createTalks();
	int32_t last = 0;
	for (talks.roundsLeft = 3; talks.roundsLeft > 0; --talks.roundsLeft, ++talks.roundsUsed) {
		const ContractPlan found = plan(&talks, true, false);
		ContractOffer offer = found.deals[2].offer;
		offer.wage = found.deals[2].wageNow / ContractWeeksPerYear;
		ASSERT_BOOL_EQ(found.deals[2].wageNow > last, true);
		ASSERT_BOOL_EQ(found.deals[2].wageNow < found.deals[2].wageFinal, true);
		ASSERT_BOOL_EQ(found.warningNext, talks.roundsLeft == 1);
		// No worse than the last one against the same demand, or it would earn no cut.
		ASSERT_BOOL_EQ(scoreSimply(&talks, DemandNow, &offer) >= talks.storedScore, true);
		last = found.deals[2].wageNow;
		talks.storedScore = scoreSimply(&talks, DemandNext, &offer);
		talks.demands[DemandNow] = talks.demands[DemandNext];
	}
	// He recorded a better last offer than planned: this one has to beat it.
	talks = createTalks();
	talks.storedScore = -200;
	const ContractPlan found = plan(&talks, true, false);
	ContractOffer offer = found.deals[2].offer;
	offer.wage = found.deals[2].wageNow / ContractWeeksPerYear;
	ASSERT_BOOL_EQ(scoreSimply(&talks, DemandNow, &offer) >= -200 + TestWage / 100, true);
	ASSERT_BOOL_EQ(found.deals[2].wageFinal >= found.deals[2].wageNow, true);
}

TEST(contract_closes_when_haggling_is_over) {
	ContractTalks talks = createTalks();
	ContractPlan found = plan(&talks, false, false); // the best deal now
	ASSERT_BOOL_EQ(found.closing, true);
	ASSERT_INT_EQ(found.deals[2].wageNow, found.deals[2].wageFinal);
	ASSERT_BOOL_EQ(scoreSimply(&talks, DemandNext, &found.deals[2].offer) >= 35, true);
	talks.warned = true;
	found = plan(&talks, true, false);
	ASSERT_BOOL_EQ(found.closing, true);
	talks.warned = false;
	talks.demands[DemandNext] = talks.demands[DemandFinal]; // no padding left
	found = plan(&talks, true, false);
	ASSERT_BOOL_EQ(found.closing, true);
}

TEST(contract_offers_release_clauses_he_values) {
	ContractTalks talks = createTalks();
	const int64_t without = plan(&talks, true, false).deals[2].cost;
	ContractPlan found = plan(&talks, true, true);
	ASSERT_INT_EQ((int)found.deals[2].offer.clauseCount, 1);
	ASSERT_INT_EQ(found.deals[2].offer.clauses[0].amount, TestValue);
	ASSERT_BOOL_EQ(found.deals[2].cost < without, true);
	found.request.fee = TestValue * 2; // he counts nothing at this fee, and it is never lowered
	contract_plan(&talks, &found);
	ASSERT_INT_EQ((int)found.deals[2].offer.clauseCount, 0);
}

TEST(contract_keeps_the_clauses_he_wont_drop) {
	ContractTalks talks = createTalks();
	talks.locked[ClauseAppearance] = true;
	const ContractPlan found = plan(&talks, true, false);
	ASSERT_INT_EQ((int)found.deals[2].offer.clauseCount, 1);
	ASSERT_INT_EQ(found.deals[2].offer.clauses[0].amount, TestTrueWage * 3 / 10);
}

static void checkMoney(const int64_t amount, const char *expected) {
	char money[ContractMoneyLength];
	contract_formatMoney(amount, money);
	ASSERT_BOOL_EQ(strcmp(money, expected) == 0, true);
}

TEST(contract_rounds_and_formats_money) {
	ASSERT_INT_EQ(contract_roundUp(150957), 151000);
	ASSERT_INT_EQ(contract_roundUp(151000), 151000);
	ASSERT_INT_EQ(contract_roundUp(999001), 1000000);
	ASSERT_INT_EQ(contract_roundDown(1523999), 1520000);
	ASSERT_INT_EQ(contract_roundUp(949), 949);
	checkMoney(
		0,
		"\xC2\xA3"
		"0"
	);
	checkMoney(
		950,
		"\xC2\xA3"
		"950"
	);
	checkMoney(
		1290,
		"\xC2\xA3"
		"1.29K"
	);
	checkMoney(
		20000,
		"\xC2\xA3"
		"20K"
	);
	checkMoney(
		94100,
		"\xC2\xA3"
		"94.1K"
	);
	checkMoney(
		151000,
		"\xC2\xA3"
		"151K"
	);
	checkMoney(
		999900,
		"\xC2\xA3"
		"1M"
	);
	checkMoney(
		1520000,
		"\xC2\xA3"
		"1.52M"
	);
}

TEST(contract_reads_seasons) {
	char text[ContractSeasonLength];
	ASSERT_INT_EQ((int)contract_parseSeason("12.5"), 125);
	ASSERT_INT_EQ((int)contract_parseSeason("0"), 0);
	ASSERT_BOOL_EQ(contract_parseSeason("") == CONTRACT_USE_ESTIMATE, true);
	ASSERT_BOOL_EQ(contract_parseSeason("-1") == CONTRACT_USE_ESTIMATE, true);
	ASSERT_BOOL_EQ(contract_parseSeason("5 games") == CONTRACT_USE_ESTIMATE, true);
	contract_formatSeason(125, text);
	ASSERT_BOOL_EQ(strcmp(text, "12.5") == 0, true);
	contract_formatSeason(120, text);
	ASSERT_BOOL_EQ(strcmp(text, "12") == 0, true);
}

TEST(contract_requests_survive_the_trip) {
	const ContractRequest request = {
		1, 0, 2000270322, CONTRACT_USE_ESTIMATE, {52, 0, 2, CONTRACT_USE_ESTIMATE, 1}};
	ContractRequest read;
	char text[ContractLineLength];
	ASSERT_BOOL_EQ(contract_formatRequest(&request, text, sizeof text), true);
	ASSERT_BOOL_EQ(contract_parseRequest(text, &read), true);
	ASSERT_BOOL_EQ(memcmp(&request, &read, sizeof read) == 0, true);
	ASSERT_BOOL_EQ(contract_parseRequest("1,0,5,1000,1,2,3,4", &read), false);        // one short
	ASSERT_BOOL_EQ(contract_parseRequest("1,0,5,1000,1,2,3,4,5,6", &read), false);    // one over
	ASSERT_BOOL_EQ(contract_parseRequest("2,0,5,1000,1,2,3,4,5", &read), false);      // not a switch
	ASSERT_BOOL_EQ(contract_parseRequest("1,0,5,600000000,1,2,3,4,5", &read), false); // too much
	ASSERT_BOOL_EQ(contract_parseRequest("1,0,5,-1,1,2,3,4,5", &read), false);
}

TEST(contract_lines_survive_the_trip_to_the_table) {
	const ContractDeal deal = {
		.offer =
			{
				.agentFee = 2380,
				.end = {181, 2030},
				.clauseCount = 3,
				.clauses =
					{
						{.amount = 949, .number = -1, .type = ClauseAppearance},
						{.amount = TestValue, .number = -1, .type = ClauseForeign},
						{.amount = TestValue, .number = -1, .type = ClauseDomestic},
					},
			},
		.days = 879,
		.wageNow = 184000,
		.wageFinal = 186000,
		.cost = 449429,
	};
	static const char *const expected[TableDealColumns] = {
		"2y 5m",
		"30 Jun 2030",
		"\xC2\xA3"
		"184K",
		"\xC2\xA3"
		"186K",
		"\xC2\xA3"
		"2.38K",
		"\xC2\xA3"
		"449K",
		"Appearance \xC2\xA3"
		"949",
		"Foreign \xC2\xA3"
		"1.52M, Domestic \xC2\xA3"
		"1.52M",
	};
	char line[ContractLineLength];
	char read[ContractLineLength];
	const char *cells[TableDealColumns];
	ASSERT_BOOL_EQ(contract_formatDeal(&deal, line, sizeof line), true);
	ASSERT_BOOL_EQ(table_readLine(line, read, sizeof read) != NULL, true);
	const bool split = table_splitDeal(read, cells);
	ASSERT_BOOL_EQ(split, true);
	for (int i = 0; split && i < TableDealColumns; ++i) {
		ASSERT_BOOL_EQ(strcmp(cells[i], expected[i]) == 0, true);
	}
	char small[8];
	ASSERT_BOOL_EQ(contract_formatDeal(&deal, small, sizeof small), false);
}

void contractTest_register(void) {
	test_run(
		"contract estimates what the request leaves out",
		test_contract_estimates_what_the_request_leaves_out
	);
	test_run("contract lists a deal for each length", test_contract_lists_a_deal_for_each_length);
	test_run(
		"contract closes just above the true demand", test_contract_closes_just_above_the_true_demand
	);
	test_run(
		"contract offers bonuses expected to be rare", test_contract_offers_bonuses_expected_to_be_rare
	);
	test_run("contract haggles upwards", test_contract_haggles_upwards);
	test_run("contract closes when haggling is over", test_contract_closes_when_haggling_is_over);
	test_run(
		"contract offers release clauses he values", test_contract_offers_release_clauses_he_values
	);
	test_run(
		"contract keeps the clauses he won't drop", test_contract_keeps_the_clauses_he_wont_drop
	);
	test_run("contract rounds and formats money", test_contract_rounds_and_formats_money);
	test_run("contract reads seasons", test_contract_reads_seasons);
	test_run("contract requests survive the trip", test_contract_requests_survive_the_trip);
	test_run(
		"contract lines survive the trip to the table",
		test_contract_lines_survive_the_trip_to_the_table
	);
}
