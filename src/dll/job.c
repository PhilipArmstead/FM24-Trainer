// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "dll/job.h"

#include "dll/log.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>


static char result[ProtocolResultLength]; // the current job's outcome (jobs run one at a time)

static bool parseLine(Job *job, const char *key, const char *value);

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
	const bool complete = job->command == JobTrainingTalks ? job->output[0] != 0
												: job->command == JobPerfectIntake || job->command == JobMatchExperience
													? job->enabled != JobSwitchUnset
													: false;
	if (!complete) {
		log_message("job is missing required keys");
		return false;
	}
	return true;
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

static bool parseLine(Job *job, const char *key, const char *value) {
	if (strcmp(key, "command") == 0) {
		job->command = strcmp(value, "training_talks") == 0     ? JobTrainingTalks
									 : strcmp(value, "perfect_intake") == 0   ? JobPerfectIntake
									 : strcmp(value, "match_experience") == 0 ? JobMatchExperience
																														: JobNone;
		return job->command != JobNone;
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
