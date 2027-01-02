// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

// Job "contract_deals": the cheapest contracts the player the human is in talks with would sign,
// by the game's own demands and valuation (knowledge base: "FM24 Contract Negotiations"). It only
// reads the talks: the demands are built for, and the offers are, contracts of its own.

#include "common/buffer.h"
#include "common/contract.h"
#include "common/files.h"
#include "dll/database.h"
#include "dll/freeze.h"
#include "dll/game.h"
#include "dll/job.h"
#include "dll/log.h"
#include "dll/memory.h"

#include <string.h>


// A FULL_CONTRACT of the game's.
typedef struct GameContract {
	_Alignas(16) uint8_t bytes[ContractObjectSize];
} GameContract;

// What the planner's callbacks need.
typedef struct ContractScorer {
	GameContract demands[DemandCount];
	GameContract offer;
	int32_t seasonDate; // the next promotion's or relegation's
} ContractScorer;

typedef struct ContractJob {
	const ContractRequest *request;
	ContractPlan plan;
} ContractJob;

static VoidFn getMethod(const uint8_t *object, const ptrdiff_t slot) {
	uint8_t *vtable = NULL;
	uint8_t *method = NULL;
	return memory_readPointer(object, 0, &vtable) && memory_readPointer(vtable, slot, &method)
					 ? game_getFunctionAt(method)
					 : NULL;
}

static int32_t getI32(const uint8_t *object, const ptrdiff_t offset) {
	int32_t value = 0;
	memcpy(&value, object + offset, sizeof value);
	return value;
}

static void setI32(uint8_t *object, const ptrdiff_t offset, const int32_t value) {
	memcpy(object + offset, &value, sizeof value);
}

// Makes the game's contract hold the offer's terms; the others stay as the talks have them.
static void writeOffer(GameContract *contract, const ContractOffer *offer) {
	uint8_t *bytes = contract->bytes;
	setI32(bytes, ContractWage, offer->wage);
	setI32(bytes, ContractSigningFee, offer->signingFee);
	setI32(bytes, ContractAgentFee, offer->agentFee);
	memcpy(bytes + ContractEnd, &offer->end, sizeof offer->end);
	// Empties the clauses and keeps their memory for the new ones.
	memcpy(bytes + ContractClauses + sizeof(void *), bytes + ContractClauses, sizeof(void *));
	const ClauseAddFn add = (ClauseAddFn)game_getFunction(RvaClauseAdd);
	for (size_t i = 0; i < offer->clauseCount; ++i) {
		const ContractClause *clause = &offer->clauses[i];
		(void)add(bytes, clause->type, clause->amount, clause->number);
	}
}

static void readOffer(const GameContract *contract, ContractOffer *offer) {
	const uint8_t *bytes = contract->bytes;
	const ContractClause *range[2] = {NULL, NULL};
	offer->wage = getI32(bytes, ContractWage);
	offer->signingFee = getI32(bytes, ContractSigningFee);
	offer->agentFee = getI32(bytes, ContractAgentFee);
	memcpy(&offer->end, bytes + ContractEnd, sizeof offer->end);
	memcpy(range, bytes + ContractClauses, sizeof range);
	for (const ContractClause *clause = range[0];
		clause < range[1] && offer->clauseCount < ContractClauseCapacity;
		++clause) {
		offer->clauses[offer->clauseCount++] = *clause;
	}
}

static int32_t scoreOffer(void *context, const ContractDemand demand, const ContractOffer *offer) {
	ContractScorer *scorer = context;
	writeOffer(&scorer->offer, offer);
	return ((OfferScoreFn)game_getFunction(RvaOfferScore))(
		scorer->demands[demand].bytes, scorer->offer.bytes, NULL, NULL, NULL, 1, NULL
	);
}

static bool allowsClause(void *context, const ContractOffer *offer, const uint8_t type) {
	ContractScorer *scorer = context;
	writeOffer(&scorer->offer, offer);
	return ((ClauseAllowedFn)game_getFunction(RvaClauseAllowed))(
		scorer->offer.bytes, type, game_getAddress(RvaNullDate), &scorer->seasonDate
	);
}

// The human's talks opened last, or NULL.
static uint8_t *findTalks(ContractOutcome *outcome) {
	uint8_t *holder = NULL;
	uint8_t **humans[2] = {NULL, NULL};
	uint8_t **sessions[2] = {NULL, NULL};
	uint8_t *human = NULL;
	*outcome = ContractNoHuman;
	if (!memory_readPointer(game_getAddress(RvaHumanManagers), 0, &holder) ||
			!memory_read(holder + HumanManagersList, humans, sizeof humans) || humans[1] <= humans[0] ||
			!memory_readPointer(humans[0], 0, &human)) {
		return NULL;
	}
	*outcome = ContractNoTalks;
	if (!memory_read(human + HumanSessions, sessions, sizeof sessions)) {
		return NULL;
	}
	for (uint8_t **entry = sessions[1]; entry > sessions[0];) {
		uint8_t *session = NULL;
		uint8_t *vtable = NULL;
		if (memory_readPointer(--entry, 0, &session) && memory_readPointer(session, 0, &vtable) &&
				game_getRva(vtable) == RvaContractSessionVtable) {
			return session;
		}
	}
	return NULL;
}

// What the talks are at, from the game's record of them.
static ContractOutcome checkState(const uint8_t *state) {
	switch (state[TalksPhase]) {
		case TalksPhaseOpening:
		case TalksPhaseContinues:
		case TalksPhaseWarned:
		case TalksPhaseWorse: return ContractPlanned;
		case TalksPhaseEnded:
		case TalksPhaseAgreed:
		case TalksPhaseAgreedGladly: return ContractFinished;
		default: return ContractNoDemand;
	}
}

// Builds the demands, as they stand, after this round and with no padding, from copies of the
// talks' state.
static bool buildDemands(
	uint8_t *session,
	const uint8_t *state,
	uint8_t *player,
	uint8_t *club,
	const bool stalled,
	ContractScorer *scorer,
	ContractTalks *talks
) {
	const DemandBuildFn build = (DemandBuildFn)game_getFunction(RvaDemandBuild);
	_Alignas(16) uint8_t copy[TalksStateSize];
	memcpy(copy, state, sizeof copy);
	for (int i = 0; i < DemandCount; ++i) {
		uint8_t unused[8] = {0};
		if (i == DemandNext && !stalled) {
			++copy[TalksRounds];
			((PaddingCutFn)game_getFunction(RvaPaddingCut))(copy);
		} else if (i == DemandFinal) {
			copy[TalksPadding] = 0;
		}
		(void)build(scorer->demands[i].bytes, unused, copy, session, player, club);
		readOffer(&scorer->demands[i], &talks->demands[i]);
	}
	return talks->demands[DemandNow].wage > 0;
}

static void readLocks(const uint8_t *state, ContractTalks *talks) {
	uint64_t clauses = 0;
	uint16_t terms = 0;
	memcpy(&clauses, state + TalksLockedClauses, sizeof clauses);
	memcpy(&terms, state + TalksLockedTerms, sizeof terms);
	talks->endLocked = terms & TalksLockedEnd;
	const ClauseLockFn getLock = (ClauseLockFn)game_getFunction(RvaClauseLock);
	for (int type = 0; type < ClauseTypeCount; ++type) {
		talks->locked[type] = clauses & getLock((uint8_t)type);
	}
}

static ContractOutcome planTalks(uint8_t *session, ContractScorer *scorer, ContractJob *job) {
	_Alignas(16) uint8_t state[TalksStateSize];
	uint8_t flags = 0;
	uint8_t locks[2] = {0};
	uint8_t *person = NULL;
	uint8_t *team = NULL;
	uint8_t *club = NULL;
	ContractPlan *plan = &job->plan;
	ContractTalks talks = {.score = scoreOffer, .allows = allowsClause, .context = scorer};
	if (!memory_readPointer(session, SessionPerson, &person) ||
			!memory_read(session + SessionState, state, sizeof state) ||
			!memory_read(session + SessionFlags, &flags, sizeof flags) ||
			!memory_read(session + SessionFixed, locks, sizeof locks) ||
			!memory_read(session + SessionScore, &talks.storedScore, sizeof talks.storedScore) ||
			!memory_read(person + PersonUniqueId, &plan->request.player, sizeof plan->request.player)) {
		return ContractUnreadable;
	}
	if (!database_getPersonName(person, plan->name, sizeof plan->name)) {
		plan->name[0] = 0;
	}
	const ContractOutcome outcome = checkState(state);
	if (outcome != ContractPlanned) {
		return outcome;
	}
	const PersonPlayerFn getPlayer = (PersonPlayerFn)getMethod(person, PersonVfPlayer);
	uint8_t *player = getPlayer ? getPlayer(person) : NULL;
	if (!player) {
		return ContractNotPlayer;
	}
	if (!memory_readPointer(state, TalksTeam, &team) || !memory_readPointer(team, TeamClub, &club)) {
		return ContractUnreadable;
	}
	// The same conditions under which the game leaves the padding alone.
	talks.stalled = locks[0] || locks[1] || (flags & SessionNoCut);
	talks.warned = state[TalksPhase] == TalksPhaseWarned;
	talks.roundsUsed = state[TalksRounds];
	talks.roundsLeft = (uint8_t)((RoundsLeftFn)game_getFunction(RvaRoundsLeft))(state);
	readLocks(state, &talks);
	((OfferFillFn)game_getFunction(RvaOfferFill))(state, scorer->offer.bytes, person);
	memcpy(&talks.start, scorer->offer.bytes + ContractStart, sizeof talks.start);
	(void)((SeasonDateFn)game_getFunction(RvaContractSeasonDate))(
		scorer->offer.bytes, &scorer->seasonDate
	);
	if (!buildDemands(session, state, player, club, talks.stalled, scorer, &talks)) {
		return ContractNoDemand;
	}
	if (job->request->player == plan->request.player) {
		plan->request = *job->request;
	}
	contract_plan(&talks, plan);
	return ContractPlanned;
}

// Plans the talks; frozen (no heap or log calls of ours).
static void planContract(void *context) {
	static ContractScorer scorer; // too big for the stack; one job runs at a time
	ContractJob *job = context;
	game_initThread();
	uint8_t *session = findTalks(&job->plan.outcome);
	if (!session) {
		return;
	}
	const ContractFn create = (ContractFn)game_getFunction(RvaContractCtor);
	const ContractFn destroy = (ContractFn)game_getFunction(RvaContractDtor);
	memset(&scorer, 0, sizeof scorer);
	for (int i = 0; i < DemandCount; ++i) {
		create(scorer.demands[i].bytes);
	}
	create(scorer.offer.bytes);
	job->plan.outcome = planTalks(session, &scorer, job);
	destroy(scorer.offer.bytes);
	for (int i = 0; i < DemandCount; ++i) {
		destroy(scorer.demands[i].bytes);
	}
}

static const char *getProblem(const ContractOutcome outcome) {
	switch (outcome) {
		case ContractPlanned: return "he wouldn't sign for any wage; change the release fee or length";
		case ContractNoHuman: return "cannot find a human manager; is a save loaded?";
		case ContractNoTalks: return "no contract talks found; open the offer screen first";
		case ContractNoDemand: return "he hasn't made his demands yet; agree his squad status first";
		case ContractFinished: return "the last talks are over; open new ones first";
		case ContractNotPlayer: return "only players' contracts are supported, not staff's";
		case ContractUnreadable: break;
	}
	return "cannot read the contract talks";
}

static void writeResult(const ContractPlan *plan) {
	char next[ContractMoneyLength];
	char final[ContractMoneyLength];
	contract_formatMoney(plan->demandNext, next);
	contract_formatMoney(plan->demandTrue, final);
	const char *name = plan->name[0] ? plan->name : "The player";
	if (plan->closing) {
		job_writeResult(
			"ok: %s: offer one of these and he should sign. Check every line on the game's screen "
			"first%s.",
			name,
			plan->roundsLeft > 0 ? "" : ": a short offer now could end the talks"
		);
		return;
	}
	job_writeResult(
		"ok: %s: offer the wage in Offer now with the rest of its row. He should ask for about %s a "
		"year next%s. Then click Find deals again. Without his padding he wants about %s; rounds to "
		"go before the closing offer: %d.",
		name,
		next,
		plan->warningNext ? " and warn you, which is expected" : "",
		final,
		(int)plan->roundsLeft
	);
}

static void reportPlan(const Job *job, const ContractPlan *plan) {
	ByteBuffer text = {0};
	char line[ContractLineLength];
	bool ok = contract_formatRequest(&plan->request, line, sizeof line) &&
						buffer_append(&text, line, strlen(line)) && buffer_append(&text, "\n", 1);
	log_message(
		"contract_deals: %s: request %s; next demand %d, true demand %d, rounds left %d, closing %d",
		plan->name,
		line,
		(int)plan->demandNext,
		(int)plan->demandTrue,
		(int)plan->roundsLeft,
		plan->closing
	);
	for (size_t i = 0; ok && i < plan->count; ++i) {
		ok = contract_formatDeal(&plan->deals[i], line, sizeof line) &&
				 buffer_append(&text, line, strlen(line));
		log_message("contract_deals:%.*s", (int)strcspn(line, "\n"), line);
	}
	if (!ok) {
		job_writeResult("error: out of memory listing the deals");
	} else if (!files_write(job->output, text.data, text.length)) {
		job_writeResult("error: cannot write the list of deals");
	} else {
		writeResult(plan);
	}
	buffer_free(&text);
}

void job_planContract(const Job *job) {
	static ContractJob work; // too big for the stack; one job runs at a time
	work = (ContractJob){.request = &job->contract};
	// For another player the trainer's estimates mean nothing: only the switches count.
	work.plan.request = (ContractRequest){
		.haggle = job->contract.haggle,
		.release = job->contract.release,
		.fee = CONTRACT_USE_ESTIMATE,
	};
	for (int i = 0; i < BonusCount; ++i) {
		work.plan.request.seasons[i] = CONTRACT_USE_ESTIMATE;
	}
	const FreezeResult frozen = freeze_run(planContract, &work);
	if (frozen == FreezeNotPaused) {
		job_writeResult("error: cannot pause the game's threads; is the game idle? See the log");
	} else if (frozen == FreezeTimedOut) {
		job_writeResult("error: the search outlasted the watchdog; restart FM24. See the log");
	} else if (work.plan.outcome != ContractPlanned || !work.plan.count) {
		job_writeResult("error: %s", getProblem(work.plan.outcome));
	} else {
		reportPlan(job, &work.plan);
	}
}
