// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

// The cheapest contract a player would sign, found with the game's own valuation of offers
// (knowledge base: "FM24 Contract Negotiations"); here so it can be tested without the game.
#pragma once

#include "types/contract.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>


// Fills the plan's deals, one for each length he would sign for, and what it says of the rounds.
// `plan->request` says what to look for; the estimates it leaves out are filled in.
void contract_plan(const ContractTalks *talks, ContractPlan *plan);

// Rounds an amount up (or down) to three significant figures, as the game's screens show them.
int32_t contract_roundUp(int32_t amount);
int32_t contract_roundDown(int32_t amount);

// "£1.35M", "£151K" or "£950".
void contract_formatMoney(int64_t amount, char out[static ContractMoneyLength]);

// "12.5" to 125 tenths and back ("12" for 120); CONTRACT_USE_ESTIMATE if it isn't such a number.
uint32_t contract_parseSeason(const char *text);
void contract_formatSeason(uint32_t tenths, char out[static ContractSeasonLength]);

// A request as numbers separated by commas; false if it doesn't fit or is malformed.
bool contract_formatRequest(const ContractRequest *request, char *out, size_t size);
bool contract_parseRequest(const char *text, ContractRequest *request);

// "\t<length>\t<until>\t<offer now>\t<closing wage>\t<agent fee>\t<total>\t<bonuses>\t<release
// clauses>\n"; false if it doesn't fit.
bool contract_formatDeal(const ContractDeal *deal, char *out, size_t size);
