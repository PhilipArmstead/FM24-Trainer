// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "enums/contract.h"
#include "types/training_schedule.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>


// A clause as the game stores it.
typedef struct ContractClause {
	int32_t amount; // £
	int16_t number; // a percentage or a count; -1 for none
	uint8_t type;
	uint8_t unused;
} ContractClause;

typedef struct ContractOffer {
	int32_t wage; // £ a week
	int32_t signingFee;
	int32_t agentFee;
	GameDate end;
	size_t clauseCount;
	ContractClause clauses[ContractClauseCapacity];
} ContractOffer;

// What the trainer asks for, and gets back with the player and the estimates filled in.
typedef struct ContractRequest {
	uint32_t haggle;              // 1 for the best deal over several rounds, 0 for one now
	uint32_t release;             // 1 to offer release clauses
	uint32_t player;              // whom the rest is about; it is ignored for anyone else
	uint32_t fee;                 // £: the lowest release fee, or CONTRACT_USE_ESTIMATE
	uint32_t seasons[BonusCount]; // tenths a season, or CONTRACT_USE_ESTIMATE
} ContractRequest;

// The game's valuation of an offer against a demand, in £ a week: he agrees from 0 up.
typedef int32_t (*ContractScoreFn)(
	void *context,
	ContractDemand demand,
	const ContractOffer *offer
);
// Whether the game lets the offer have this clause too.
typedef bool (*ContractAllowsFn)(void *context, const ContractOffer *offer, uint8_t type);

// The state of the talks, and the game's judgement of offers.
typedef struct ContractTalks {
	ContractScoreFn score;
	ContractAllowsFn allows;
	void *context;
	ContractOffer demands[DemandCount];
	GameDate start;
	bool locked[ClauseTypeCount]; // the clauses he won't negotiate any more
	bool endLocked;
	bool warned;         // one more short offer ends the talks
	bool stalled;        // the demand doesn't fall any more
	int32_t storedScore; // an offer scoring lower gets no cut; ContractNoScore before the first
	int32_t roundsUsed;
	int32_t roundsLeft; // until the padding is gone
} ContractTalks;

typedef struct ContractDeal {
	ContractOffer offer; // the closing one
	int32_t days;
	int32_t wageNow;   // £ a year, to offer this round
	int32_t wageFinal; // £ a year, to close with
	int64_t cost;      // of the whole contract with the closing offer
} ContractDeal;

typedef struct ContractPlan {
	char name[ContractNameLength];
	ContractRequest request;
	ContractOutcome outcome;
	bool closing;       // this round's offer is the closing one
	bool warningNext;   // this round's offer will be met with a warning
	int32_t demandNext; // £ a year, after this round's offer
	int32_t demandTrue; // £ a year, with no padding
	int32_t roundsLeft;
	size_t count;
	ContractDeal deals[ContractDealCapacity];
} ContractPlan;
