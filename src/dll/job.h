// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

// Jobs submitted by the trainer: a message of key=value lines, and a one-line result (see
// defines/protocol.h). A job is "command=training_talks" or "command=form_talks" and
// "output=<full path>", or
// "command=perfect_intake" or "command=match_experience" and "enabled=1" or "enabled=0",
// "command=schedule_teams" and "output=<full path>", or "command=schedule_copy" and
// "team=<TeamIndex>", or "command=predict_match", or "command=inject_shout", "shout=<code>" and
// "tick=<tick>", or "command=search_start", or "command=search_poll", "goals=<MatchGoal bits>" and
// "output=<full path>", or "command=search_stop", or "command=make_sons" and "sons=<1 to 25>", or
// "command=vacancies" and "output=<full path>", or "command=contract_deals",
// "contract=<contract_formatRequest's>" and "output=<full path>", in any order.
#pragma once

#include "types/job.h"

#include <stdbool.h>


// Parses a job's key=value lines (modifying `text`); logs and returns false if it is malformed, has
// an unknown key or lacks a required one.
bool job_parse(char *text, Job *job);

// Sets the job's one-line outcome (must start with "ok" or "error"); a later call replaces it.
void job_writeResult(const char *format, ...) __attribute__((format(printf, 1, 2)));
// The outcome set since the last call ("" if none), for the reply to the trainer.
const char *job_takeResult(void);

// The job implementations (job_*.c); each reports through job_writeResult and the log.
void job_holdTrainingTalks(const Job *job);
void job_holdFormTalks(const Job *job);
void job_setPerfectIntake(const Job *job);
void job_setMatchExperience(const Job *job);
void job_listScheduleTeams(const Job *job);
void job_copySchedule(const Job *job);
void job_predictMatch(const Job *job);
void job_injectShout(const Job *job);
void job_startSearch(const Job *job);
void job_pollSearch(const Job *job);
void job_stopSearch(const Job *job);
void job_makeSons(const Job *job);
void job_listVacancies(const Job *job);
void job_planContract(const Job *job);
