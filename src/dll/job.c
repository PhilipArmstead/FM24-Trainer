// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "dll/job.h"

#include "dll/log.h"
#include "enums/match.h"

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

// Whether the job has the keys its command needs and none it doesn't use.
static bool hasRightKeys(const Job *job) {
	const bool complete = (job->command == JobTrainingTalks || job->command == JobScheduleTeams)
													? job->output[0] != 0
												: job->command == JobPerfectIntake || job->command == JobMatchExperience
													? job->enabled != JobSwitchUnset
												: job->command == JobScheduleCopy ? job->hasTeam
												: job->command == JobPredictMatch ? true
												: job->command == JobInjectShout  ? job->hasShout && job->hasDelay
																													: false;
	// A team only means something to schedule_copy, a shout and a delay only to inject_shout.
	return complete && job->hasTeam == (job->command == JobScheduleCopy) &&
				 (!(job->hasShout || job->hasDelay) || job->command == JobInjectShout);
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
		{"perfect_intake", JobPerfectIntake},
		{"match_experience", JobMatchExperience},
		{"schedule_teams", JobScheduleTeams},
		{"schedule_copy", JobScheduleCopy},
		{"predict_match", JobPredictMatch},
		{"inject_shout", JobInjectShout},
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
	if (strcmp(key, "delay") == 0) {
		job->hasDelay = parseU32(value, &job->delay) && job->delay >= 1 && job->delay <= ShoutMaxDelay;
		return job->hasDelay;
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
