// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

// Submitting jobs to the injected DLL (see defines/protocol.h).
#pragma once

#include "types/buffer.h"
#include "types/contract.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <wchar.h>


// Sends the job to the DLL serving `pipeName` and waits at most `timeoutMs` in all (including any
// wait for another trainer's job) for its one-line result, which goes to `reply`. Injects the DLL
// first if no DLL of this version is loaded in fm.exe yet. On failure, `reply` holds "error: " and
// why.
void client_submit(
	const wchar_t *pipeName,
	const char *job,
	unsigned timeoutMs,
	char *reply,
	size_t replySize
);

// True if a result line reports success.
bool client_hasSucceeded(const char *reply);

// Holds the training talks with every player of the manager's club, injecting the DLL if needed.
// `out` gets the result line and, if the DLL wrote one, a blank line and the talk table.
// Returns false only if memory runs out.
bool client_holdTrainingTalks(ByteBuffer *out);

bool client_holdFormTalks(ByteBuffer *out);

// Turns the perfect youth intake on or off, injecting the DLL if needed; the result line goes to
// `reply`.
void client_setPerfectIntake(bool enabled, char *reply, size_t size);

// Turns the max match experience on or off, injecting the DLL if needed; the result line goes to
// `reply`.
void client_setMatchExperience(bool enabled, char *reply, size_t size);

// Makes players of the next youth intake the manager's sons until `sons` are, injecting the DLL if
// needed; the result line goes to `reply`.
void client_makeSons(uint32_t sons, char *reply, size_t size);

// Lists the human clubs' teams whose training week can be copied, injecting the DLL if needed.
// `out` gets the result line and, if the DLL wrote one, a blank line and the team list (lines of
// trainingSchedule_formatTeamLine). Returns false only if memory runs out.
bool client_listScheduleTeams(ByteBuffer *out);

// Lists the manager vacancies and whether each would accept the manager, injecting the DLL if
// needed. `out` gets the result line and, if the DLL wrote one, a blank line and the list (lines of
// vacancy_formatLine). Returns false only if memory runs out.
bool client_listVacancies(ByteBuffer *out);

// Lists the cheapest contracts the player in talks with the manager would sign, injecting the DLL
// if needed. `out` gets the result line and, if the DLL wrote one, a blank line, the request with
// its estimates filled in (contract_formatRequest) and the deals (lines of contract_formatDeal).
// Returns false only if memory runs out.
bool client_listContractDeals(const ContractRequest *request, ByteBuffer *out);

// Copies the team's (TeamIndex) current training week onto the rest of its season, injecting the
// DLL if needed; the result line goes to `reply`.
void client_copySchedule(uint32_t team, char *reply, size_t size);

// Replays the watched match's record and predicts its ending, injecting the DLL if needed; the
// result line goes to `reply`.
void client_predictMatch(char *reply, size_t size);

// Starts the shout search; the result line goes to `reply`.
void client_startSearch(char *reply, size_t size);

// The shout search's state: `out` gets the result line and, if there is one, a blank line and the
// list of the futures meeting `goals` (MatchGoal bits; see matchSearch_poll). Returns false only if
// memory runs out.
bool client_pollSearch(uint32_t goals, ByteBuffer *out);

// Stops the shout search; the result line goes to `reply`.
void client_stopSearch(char *reply, size_t size);

// Queues the team shout `shout` for `tick` in the watched match; the result line goes to `reply`.
void client_applyShout(uint32_t shout, uint32_t tick, char *reply, size_t size);
