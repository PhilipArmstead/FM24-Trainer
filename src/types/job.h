// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "enums/job.h"
#include "enums/protocol.h"
#include "types/contract.h"

#include <stdbool.h>
#include <stdint.h>
#include <wchar.h>


typedef struct Job {
	JobCommand command;
	wchar_t output[ProtocolPathLength]; // the full path of the file the job writes its table to
	JobSwitch enabled; // perfect_intake, match_experience: "enabled=1" or "enabled=0"
	uint32_t team;     // schedule_copy: "team=<TeamIndex>"
	bool hasTeam;
	uint32_t shout; // inject_shout: "shout=<code>", a power of two from ShoutEncourage to ShoutBerate
	uint32_t tick;  // inject_shout: "tick=<tick>" it applies at, 1 to ShoutMaxTick
	uint32_t goals; // search_poll: "goals=<MatchGoal bits>", 0 (any future) to GoalAll
	uint32_t sons;  // make_sons: "sons=<total wanted>", YouthSonsMin to YouthSonsMax
	bool hasSons;
	bool hasShout;
	bool hasTick;
	bool hasGoals;
	ContractRequest contract; // contract_deals: "contract=<numbers>" (contract_formatRequest)
	bool hasContract;
} Job;
