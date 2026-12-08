// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

// Jobs "schedule_teams" and "schedule_copy": the human clubs' teams with players, and copying one
// team's training week (the week of today) onto every later week of its season, as the training
// calendar's paste does each week: the game empties the week's match modules, keeps each target
// week's own details and fits the modules around that week's fixtures as it stores it ("cstw").

#include "common/buffer.h"
#include "common/files.h"
#include "common/training_schedule.h"
#include "dll/database.h"
#include "dll/freeze.h"
#include "dll/game.h"
#include "dll/job.h"
#include "dll/log.h"
#include "dll/memory.h"
#include "dll/poll.h"
#include "enums/database.h"

#include <stdio.h>
#include <string.h>


static VoidFn senderVtable[ScheduleSenderSlots];
static ScheduleSender sender = {.vtable = senderVtable};
// What RvaScheduleWeekSend reads the team from: its TeamIndex at ScheduleSenderTeam.
static uint8_t teamObject[ScheduleTeamObjectSize];

// Every slot of the sender's vtable: does nothing and returns 0.
static intptr_t ignoreReply(void) {
	return 0;
}

static bool isAmong(uint8_t *const *items, const size_t count, const uint8_t *item) {
	for (size_t i = 0; i < count; ++i) {
		if (items[i] == item) {
			return true;
		}
	}
	return false;
}

// The node of the container's team map holding `team`, or NULL.
static uint8_t *findMapNode(const uint8_t *container, const uint8_t *team) {
	uint8_t *head = NULL;
	uint8_t *node = NULL;
	if (!memory_readPointer(container, ContainerTeams, &head) ||
			!memory_readPointer(head, MapNodeParent, &node)) {
		return NULL;
	}
	for (int depth = 0; depth < ScheduleMaxTreeDepth; ++depth) {
		uint8_t isNil = 1;
		uint8_t *key = NULL;
		if (!memory_read(node + MapNodeIsNil, &isNil, sizeof isNil) || isNil ||
				!memory_read(node + MapNodeKey, &key, sizeof key)) {
			return NULL;
		}
		if (key == team) {
			return node;
		}
		// std::less on the keys: their addresses.
		const ptrdiff_t next = (uintptr_t)key < (uintptr_t)team ? MapNodeRight : MapNodeLeft;
		if (!memory_readPointer(node, next, &node)) {
			return NULL;
		}
	}
	return NULL;
}

// The team's stored weeks ({start, end} of week pointers), from the training manager's schedule
// containers; false if the game holds none.
static bool findWeeks(const uint8_t *team, uint8_t **weeks[2]) {
	uint8_t *manager = NULL;
	uint8_t **containers[2] = {NULL, NULL};
	if (!memory_readPointer(game_getAddress(RvaTrainingManager), 0, &manager) ||
			!memory_read(manager + TrainingContainers, containers, sizeof containers)) {
		return false;
	}
	for (uint8_t **entry = containers[0]; entry < containers[1]; ++entry) {
		uint8_t *container = NULL;
		const uint8_t *node = NULL;
		if (memory_readPointer(entry, 0, &container) && (node = findMapNode(container, team))) {
			return memory_read(node + MapNodeWeeks, weeks, 2 * sizeof *weeks) && weeks[1] >= weeks[0];
		}
	}
	return false;
}

// The stored week `date` falls in, or NULL.
static uint8_t *findStoredWeek(uint8_t **const weeks[2], const GameDate date) {
	for (uint8_t **entry = weeks[0]; entry < weeks[1]; ++entry) {
		uint8_t *week = NULL;
		GameDate first = {0};
		if (memory_readPointer(entry, 0, &week) &&
				memory_read(week + ScheduleWeekDate, &first, sizeof first) &&
				trainingSchedule_isInWeek(first, date)) {
			return week;
		}
	}
	return NULL;
}

// The day the team's season ends; frozen (it asks the game which of the club's dates apply).
static bool readSeasonEnd(uint8_t *team, GameDate *end) {
	uint8_t *club = NULL;
	uint8_t *season = NULL;
	if (!memory_readPointer(team, TeamClub, &club) ||
			!memory_readPointer(club, ClubSeason, &season)) {
		return false;
	}
	const bool second = ((TeamUsesSecondSeasonFn)game_getFunction(RvaTeamUsesSecondSeason))(team);
	return memory_read(season + (second ? SeasonEndSecond : SeasonEnd), end, sizeof *end) &&
				 end->year != GameDateUnsetYear;
}

// Sends one target week: the stored week (or a new default one) given the source's days.
static void sendWeek(uint8_t **const weeks[2], const uint8_t *source, const GameDate first) {
	_Alignas(16) uint8_t week[ScheduleWeekSize] = {0};
	const uint8_t *stored = findStoredWeek(weeks, first);
	if (!stored || !memory_read(stored, week, sizeof week)) {
		((ScheduleWeekInitFn)game_getFunction(RvaScheduleWeekInit))(week);
	}
	memcpy(week + ScheduleWeekDate, &first, sizeof first);
	trainingSchedule_copyDays(week, source);
	uint32_t date = 0;
	memcpy(&date, &first, sizeof date);
	uint8_t *object = teamObject;
	((ScheduleWeekSendFn)game_getFunction(RvaScheduleWeekSend))(week, &sender, date, &object);
}

// Finds the weeks and sends them; frozen (no heap or log calls).
static void sendCopy(void *context) {
	ScheduleCopy *copy = context;
	game_initThread();
	uint8_t *team = copy->team->team;
	uint8_t **weeks[2] = {NULL, NULL};
	GameDate today = {0};
	GameDate seasonEnd = {0};
	_Alignas(16) uint8_t source[ScheduleWeekSize];
	const uint8_t *current = NULL;
	if (!findWeeks(team, weeks)) {
		copy->outcome = ScheduleCopyNoSchedule;
	} else if (!memory_read(game_getAddress(RvaCurrentDate), &today, sizeof today) ||
						 !(current = findStoredWeek(weeks, today)) ||
						 !memory_read(current, source, sizeof source)) {
		copy->outcome = ScheduleCopyNoCurrentWeek;
	} else if (!readSeasonEnd(team, &seasonEnd)) {
		copy->outcome = ScheduleCopyNoSeason;
	} else {
		memcpy(&copy->source, source + ScheduleWeekDate, sizeof copy->source);
		copy->count =
			trainingSchedule_listWeeks(copy->source, seasonEnd, copy->weeks, ScheduleMaxWeeks);
		// At the start of pre-season the game still holds the finished season's end.
		copy->outcome =
			copy->count ? ScheduleCopyOk
			: trainingSchedule_getDayNumber(seasonEnd) < trainingSchedule_getDayNumber(copy->source)
				? ScheduleCopySeasonUnset
				: ScheduleCopySeasonOver;
	}
	if (copy->outcome != ScheduleCopyOk) {
		return;
	}
	for (size_t i = 0; i < ScheduleSenderSlots; ++i) {
		senderVtable[i] = (VoidFn)ignoreReply;
	}
	memcpy(teamObject + ScheduleSenderTeam, &copy->team->index, sizeof copy->team->index);
	for (size_t i = 0; i < copy->count; ++i) {
		sendWeek(weeks, source, copy->weeks[i]);
	}
}

// True once the game has stored every target week.
static bool hasStoredAll(void *context) {
	const ScheduleCopy *copy = context;
	uint8_t **weeks[2] = {NULL, NULL};
	if (!findWeeks(copy->team->team, weeks)) {
		return false;
	}
	for (size_t i = 0; i < copy->count; ++i) {
		if (!findStoredWeek(weeks, copy->weeks[i])) {
			return false;
		}
	}
	return true;
}

// Adds the club's teams with players to the list; `humans` are the human managers' teams.
static void addClubTeams(
	ScheduleTeamList *list,
	const uint8_t *club,
	uint8_t *const *humans,
	const size_t humanCount
) {
	char name[DatabaseNameLength + 1] = "";
	uint32_t clubId = 0;
	if (!database_getClubName(club, name, sizeof name)) {
		(void)memory_readU32(club, ClubUniqueId, &clubId);
		(void)snprintf(name, sizeof name, "Club %u", (unsigned)clubId);
	}
	uint8_t **teams[2] = {NULL, NULL};
	if (!memory_read(club + ClubTeams, teams, sizeof teams)) {
		return;
	}
	unsigned other = ScheduleFirstOtherTeam;
	for (uint8_t **entry = teams[0]; entry < teams[1] && list->count < ScheduleMaxTeams; ++entry) {
		uint8_t *team = NULL;
		uint8_t **squad[2] = {NULL, NULL};
		uint8_t ageLimit = 0;
		ScheduleTeam *item = &list->teams[list->count];
		if (!memory_readPointer(entry, 0, &team) ||
				!memory_read(team + TeamSquad, squad, sizeof squad) || squad[1] <= squad[0] ||
				!memory_read(team + TeamAgeLimit, &ageLimit, sizeof ageLimit) ||
				!memory_readU32(team, TeamIndex, &item->index)) {
			continue;
		}
		const bool managerTeam = isAmong(humans, humanCount, team);
		const bool numbered = !managerTeam && ageLimit >= ScheduleNoAgeLimit;
		if (trainingSchedule_formatTeamLabel(
					item->label, sizeof item->label, name, managerTeam, ageLimit, other
				)) {
			item->team = team;
			++list->count;
			other += numbered;
		}
	}
}

// Every human club's teams with players, club by club in the people list's order.
static void listTeams(ScheduleTeamList *list) {
	uint8_t *humans[ScheduleMaxHumans];
	uint8_t *clubs[ScheduleMaxHumans];
	size_t clubCount = 0;
	list->count = 0;
	const size_t humanCount = database_findHumanTeams(humans, ScheduleMaxHumans);
	for (size_t i = 0; i < humanCount; ++i) {
		uint8_t *club = NULL;
		if (memory_readPointer(humans[i], TeamClub, &club) && !isAmong(clubs, clubCount, club)) {
			clubs[clubCount++] = club;
			addClubTeams(list, club, humans, humanCount);
		}
	}
}

void job_listScheduleTeams(const Job *job) {
	ScheduleTeamList list;
	listTeams(&list);
	if (list.count == 0) {
		job_writeResult("error: no human club has a team with players; is a save loaded?");
		return;
	}
	ByteBuffer text = {0};
	bool ok = true;
	for (size_t i = 0; ok && i < list.count; ++i) {
		char line[ScheduleLineLength];
		ok = trainingSchedule_formatTeamLine(
					 line, sizeof line, list.teams[i].index, list.teams[i].label
				 ) &&
				 buffer_append(&text, line, strlen(line));
	}
	if (!ok) {
		job_writeResult("error: out of memory listing the teams");
	} else if (!files_write(job->output, text.data, text.length)) {
		job_writeResult("error: cannot write the team list");
	} else {
		job_writeResult("ok: %zu team%s", list.count, list.count == 1 ? "" : "s");
	}
	buffer_free(&text);
}

static void reportCopy(const ScheduleCopy *copy) {
	const char *label = copy->team->label;
	char from[ScheduleDateLength] = "";
	char first[ScheduleDateLength] = "";
	char last[ScheduleDateLength] = "";
	switch (copy->outcome) {
		case ScheduleCopyNoSchedule:
			job_writeResult("error: the game holds no training schedule for %s", label);
			return;
		case ScheduleCopyNoCurrentWeek:
			job_writeResult(
				"error: no schedule is stored for %s's current week; open it in the game's training "
				"calendar first",
				label
			);
			return;
		case ScheduleCopyNoSeason:
			job_writeResult("error: cannot read when %s's season ends", label);
			return;
		case ScheduleCopySeasonOver:
			job_writeResult("error: no week of %s's season is left after this one", label);
			return;
		case ScheduleCopySeasonUnset:
			job_writeResult(
				"error: the game has not set when %s's new season ends yet; try again later in "
				"pre-season",
				label
			);
			return;
		case ScheduleCopyOk: break;
	}
	(void)trainingSchedule_formatDate(copy->source, from, sizeof from);
	(void)trainingSchedule_formatDate(copy->weeks[0], first, sizeof first);
	(void)trainingSchedule_formatDate(copy->weeks[copy->count - 1], last, sizeof last);
	log_message(
		"schedule_copy: %s: week of %s sent to %zu weeks, %s to %s",
		label,
		from,
		copy->count,
		first,
		last
	);
	if (!poll_waitUntil(hasStoredAll, (void *)copy, ScheduleApplyTimeoutMs, ScheduleApplyPollMs)) {
		job_writeResult(
			"error: the game did not store every week of %s's copy; check its training calendar", label
		);
		return;
	}
	job_writeResult(
		"ok: %s's week of %s copied to %zu week%s, %s to %s",
		label,
		from,
		copy->count,
		copy->count == 1 ? "" : "s",
		first,
		last
	);
}

void job_copySchedule(const Job *job) {
	ScheduleTeamList list;
	listTeams(&list);
	const ScheduleTeam *team = NULL;
	for (size_t i = 0; i < list.count && !team; ++i) {
		team = list.teams[i].index == job->team ? &list.teams[i] : NULL;
	}
	if (!team) {
		job_writeResult("error: that team is no longer a human club's; reopen the team list");
		return;
	}
	ScheduleCopy copy = {.team = team};
	const FreezeResult frozen = freeze_run(sendCopy, &copy);
	if (frozen == FreezeNotPaused) {
		job_writeResult("error: cannot pause the game's threads; is the game idle? See the log");
	} else if (frozen == FreezeTimedOut) {
		job_writeResult("error: the copy outlasted the watchdog; restart FM24. See the log");
	} else {
		reportCopy(&copy);
	}
}
