// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "dll/job.h"

#include "common/contract.h"
#include "dll/log.h"
#include "enums/match.h"
#include "enums/youth_sons.h"

#include <errno.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>


static char result[ProtocolResultLength]; // the current job's outcome (jobs run one at a time)

static bool parseLine(Job *job, const char *key, const char *value);
static bool hasRightKeys(const Job *job);

bool job_parse(char *text, Job *job) {
	*job = (Job){0};
	for (char *line = text; *line;) {
		const size_t length = strcspn(line, "\n");
		char *next = line[length] ? line + length + 1 : line + length;
		line[length] = 0;
		line[strcspn(line, "\r")] = 0;
		char *equals = strchr(line, '=');
		if (line[0] && !equals) {
			log_message("bad job line: %s", line);
			return false;
		}
		if (equals) {
			*equals = 0;
			if (!parseLine(job, line, equals + 1)) {
				log_message("bad job line: %s=%s", line, equals + 1);
				return false;
			}
		}
		line = next;
	}
	if (!hasRightKeys(job)) {
		log_message("job is missing required keys");
		return false;
	}
	return true;
}

// Whether the job has the key(s) its command needs.
static bool hasRequiredKeys(const Job *job) {
	switch (job->command) {
		case JobTrainingTalks:
		case JobFormTalks:
		case JobVacancies:
		case JobScheduleTeams: return job->output[0] != 0;
		case JobPerfectIntake:
		case JobMatchExperience: return job->enabled != JobSwitchUnset;
		case JobScheduleCopy: return job->hasTeam;
		case JobPredictMatch:
		case JobSearchStart:
		case JobSearchStop: return true;
		case JobInjectShout: return job->hasShout && job->hasTick;
		case JobSearchPoll: return job->hasGoals && job->output[0];
		case JobMakeSons: return job->hasSons;
		case JobContractDeals: return job->hasContract && job->output[0];
		case JobNone: return false;
	}
	return false;
}

// Whether the job has the keys its command needs and none it doesn't use: a team only means
// something to schedule_copy, a shout and a tick only to inject_shout, goals only to search_poll,
// a number of sons only to make_sons, a contract only to contract_deals.
static bool hasRightKeys(const Job *job) {
	return hasRequiredKeys(job) && job->hasTeam == (job->command == JobScheduleCopy) &&
				 (job->hasShout || job->hasTick) == (job->command == JobInjectShout) &&
				 job->hasGoals == (job->command == JobSearchPoll) &&
				 job->hasSons == (job->command == JobMakeSons) &&
				 job->hasContract == (job->command == JobContractDeals);
}

void job_writeResult(const char *format, ...) {
	va_list args;
	va_start(args, format);
	const int length = vsnprintf(result, sizeof result, format, args);
	va_end(args);
	if (length < 0) {
		result[0] = 0;
		log_message("cannot format the job result");
	}
}

const char *job_takeResult(void) {
	static char taken[ProtocolResultLength];
	memcpy(taken, result, sizeof taken);
	result[0] = 0;
	return taken;
}

static JobCommand parseCommand(const char *value) {
	static const struct {
		const char *name;
		JobCommand command;
	} commands[] = {
		{"training_talks", JobTrainingTalks},
		{"form_talks", JobFormTalks},
		{"perfect_intake", JobPerfectIntake},
		{"match_experience", JobMatchExperience},
		{"schedule_teams", JobScheduleTeams},
		{"schedule_copy", JobScheduleCopy},
		{"predict_match", JobPredictMatch},
		{"inject_shout", JobInjectShout},
		{"search_start", JobSearchStart},
		{"search_poll", JobSearchPoll},
		{"search_stop", JobSearchStop},
		{"make_sons", JobMakeSons},
		{"vacancies", JobVacancies},
		{"contract_deals", JobContractDeals},
	};
	for (size_t i = 0; i < sizeof commands / sizeof commands[0]; ++i) {
		if (strcmp(value, commands[i].name) == 0) {
			return commands[i].command;
		}
	}
	return JobNone;
}

// A decimal u32 with nothing around it.
static bool parseU32(const char *value, uint32_t *out) {
	char *end = NULL;
	errno = 0;
	const unsigned long number = strtoul(value, &end, 10);
	*out = (uint32_t)number;
	return value[0] >= '0' && value[0] <= '9' && !*end && !errno && number <= UINT32_MAX;
}

static bool parseLine(Job *job, const char *key, const char *value) {
	if (strcmp(key, "command") == 0) {
		job->command = parseCommand(value);
		return job->command != JobNone;
	}
	if (strcmp(key, "team") == 0) {
		job->hasTeam = parseU32(value, &job->team);
		return job->hasTeam;
	}
	if (strcmp(key, "shout") == 0) {
		// One code, not a mix: a single bit from Encourage to Berate.
		job->hasShout = parseU32(value, &job->shout) && job->shout >= ShoutEncourage &&
										job->shout <= ShoutBerate && (job->shout & (job->shout - 1)) == 0;
		return job->hasShout;
	}
	if (strcmp(key, "tick") == 0) {
		job->hasTick = parseU32(value, &job->tick) && job->tick >= 1 && job->tick <= ShoutMaxTick;
		return job->hasTick;
	}
	if (strcmp(key, "goals") == 0) {
		job->hasGoals = parseU32(value, &job->goals) && job->goals <= GoalAll;
		return job->hasGoals;
	}
	if (strcmp(key, "sons") == 0) {
		job->hasSons =
			parseU32(value, &job->sons) && job->sons >= YouthSonsMin && job->sons <= YouthSonsMax;
		return job->hasSons;
	}
	if (strcmp(key, "contract") == 0) {
		job->hasContract = contract_parseRequest(value, &job->contract);
		return job->hasContract;
	}
	if (strcmp(key, "enabled") == 0) {
		job->enabled = strcmp(value, "1") == 0   ? JobSwitchOn
									 : strcmp(value, "0") == 0 ? JobSwitchOff
																						 : JobSwitchUnset;
		return job->enabled != JobSwitchUnset;
	}
	if (strcmp(key, "output") == 0) {
		return value[0] && MultiByteToWideChar(
												 CP_UTF8, MB_ERR_INVALID_CHARS, value, -1, job->output, ProtocolPathLength
											 ) > 0;
	}
	return false;
}
