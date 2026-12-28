// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

// Job "vacancies": every manager's job in the Job Centre that nobody holds, and whether it would
// accept the human, asked of the game's own functions (knowledge base: "FM24 Job Applications").

#include "common/buffer.h"
#include "common/files.h"
#include "common/vacancy.h"
#include "dll/database.h"
#include "dll/freeze.h"
#include "dll/game.h"
#include "dll/job.h"
#include "dll/log.h"
#include "dll/memory.h"
#include "enums/training_schedule.h"

#include <string.h>


static bool readGlobal(const uint32_t rva, uint8_t **out) {
	return memory_readPointer(game_getAddress(rva), 0, out);
}

static bool readByte(const uint8_t *base, const ptrdiff_t offset, uint8_t *out) {
	return base && memory_read(base + offset, out, sizeof *out);
}

static int16_t readReputation(const uint8_t *object, const ptrdiff_t offset) {
	int16_t reputation = 0;
	return object && memory_read(object + offset, &reputation, sizeof reputation) ? reputation : 0;
}

static VoidFn getMethod(const uint8_t *object, const ptrdiff_t slot) {
	uint8_t *vtable = NULL;
	uint8_t *method = NULL;
	return memory_readPointer(object, 0, &vtable) && memory_readPointer(vtable, slot, &method)
					 ? game_getFunctionAt(method)
					 : NULL;
}

static bool readApplicant(VacancyApplicant *applicant) {
	uint8_t *holder = NULL;
	uint8_t **humans[2] = {NULL, NULL};
	// Unemployed managers too, whom database_findHumanManager leaves out.
	if (!readGlobal(RvaHumanManagers, &holder) ||
			!memory_read(holder + HumanManagersList, humans, sizeof humans) || humans[1] <= humans[0] ||
			!memory_readPointer(humans[0], 0, &applicant->human) ||
			!readGlobal(RvaManagersModule, &applicant->managers) ||
			!readGlobal(RvaScoringModule, &applicant->scoring)) {
		return false;
	}
	applicant->person = applicant->human + HumanPerson;
	return true;
}

// The club's record of the team's manager vacancy, or NULL.
static uint8_t *findClubVacancy(const uint8_t *club, const uint8_t *team) {
	uint8_t *board = NULL;
	uint8_t **range[2] = {NULL, NULL};
	if (!memory_readPointer(club, ClubBoard, &board) ||
			!memory_read(board + BoardVacancies, range, sizeof range)) {
		return NULL;
	}
	for (uint8_t **entry = range[0]; entry < range[1]; ++entry) {
		uint8_t *vacancy = NULL;
		const uint8_t *itsTeam = NULL;
		uint8_t job = 0;
		if (memory_readPointer(entry, 0, &vacancy) && readByte(vacancy, ClubVacancyJob, &job) &&
				job == JobManagerCode && memory_read(vacancy + ClubVacancyTeam, &itsTeam, sizeof itsTeam) &&
				itsTeam == team) {
			return vacancy;
		}
	}
	return NULL;
}

// The score of the candidate an applicant to a club must beat, or VacancyNoScore if none is listed.
static int32_t readListedScore(const uint8_t *clubVacancy) {
	uint8_t **range[2] = {NULL, NULL};
	uint8_t *candidate = NULL;
	int32_t score = VacancyNoScore;
	if (!memory_read(clubVacancy, range, sizeof range) || range[1] <= range[0]) {
		return VacancyNoScore;
	}
	const ptrdiff_t count = range[1] - range[0];
	const ptrdiff_t place = (count < VacancyListedToBeat ? count : VacancyListedToBeat) - 1;
	return memory_readPointer(range[0] + place, 0, &candidate) &&
						 memory_read(candidate + CandidateScore, &score, sizeof score)
					 ? score
					 : VacancyNoScore;
}

// Whether the club also asks for a score of its own, as vacancy_test_applicants (0x14485F290).
static bool hasMinimumScore(const uint8_t *club) {
	uint8_t *finances = NULL;
	if (memory_readPointer(club, ClubFinances, &finances)) {
		// What this asks is unknown.
		const ObjectByteFn method = (ObjectByteFn)getMethod(finances, FinancesVfHasMinimum);
		if (method && method(finances) == 1) {
			return true;
		}
	}
	uint8_t *teams = NULL;
	uint8_t *first = NULL;
	uint8_t *owner = NULL;
	uint8_t *division = NULL;
	uint8_t *nation = NULL;
	uint8_t level = 1;
	if (!memory_readPointer(club, ClubTeams, &teams) || !memory_readPointer(teams, 0, &first)) {
		return false;
	}
	return readReputation(first, TeamReputation) >= ClubMinimumReputation ||
				 (memory_readPointer(first, TeamClub, &owner) &&
					 memory_readPointer(first, TeamDivision, &division) &&
					 memory_readPointer(division, DivisionNation, &nation) &&
					 readByte(division, DivisionLevel, &level) && level == 0);
}

static int32_t getWage(const VacancyApplicant *applicant, uint8_t *team) {
	uint8_t *contract = NULL;
	if (!memory_readPointer(applicant->person, PersonContract, &contract)) {
		return 0;
	}
	const ObjectByteFn getKind = (ObjectByteFn)getMethod(contract, ContractVfKind);
	return getKind && getKind(contract) != ContractKindNoWage
					 ? ((ContractWageFn)game_getFunction(RvaContractWage))(contract, 1, team)
					 : 0;
}

// Asks the game whether it takes the applicant. The record is ours, so no application is made.
static VacancyOutcome
decide(const VacancyApplicant *applicant, uint8_t *team, uint8_t *record, Vacancy *vacancy) {
	int32_t score = 0;
	// No wage limit: refusing over the wage is the one case where the function changes the club's
	// vacancy, so the caller compares the wage instead.
	const bool accepted = ((JobDecideFn)game_getFunction(RvaJobDecide))(
		applicant->managers, team, record, vacancy->toBeat, INT32_MAX, &score
	);
	if (score) {
		vacancy->score = score;
	}
	return accepted ? VacancyAccepted : vacancy_getRefusal(record[ApplicantStatus]);
}

static VacancyOutcome judgeClub(
	const VacancyApplicant *applicant,
	uint8_t *club,
	uint8_t *team,
	const uint8_t *clubVacancy,
	uint8_t *record,
	Vacancy *vacancy
) {
	const int32_t listed = readListedScore(clubVacancy);
	const int32_t minimum =
		hasMinimumScore(club)
			? ((ClubJobFn)game_getFunction(RvaClubMinimumScore))(club, JobManagerCode, team)
			: VacancyNoScore;
	vacancy->toBeat = listed > minimum ? listed : minimum;
	vacancy->score =
		vacancy_addBonus(((ClubScoreFn)game_getFunction(RvaClubJobScore))(applicant->human, team));
	vacancy->wage = getWage(applicant, team);
	vacancy->wageLimit = ((ClubJobFn)game_getFunction(RvaClubWageLimit))(club, JobManagerCode, team);
	const VacancyOutcome outcome = decide(applicant, team, record, vacancy);
	if (outcome != VacancyAccepted) {
		return outcome;
	}
	if (vacancy_isWageTooHigh(vacancy->wage, vacancy->wageLimit)) {
		return VacancyWage;
	}
	return listed == VacancyNoScore ? VacancyUnlisted : VacancyAccepted;
}

// The candidate the nation would appoint if no human applied, and how strict it was in finding him,
// as national_pick_manager (0x143704660); NULL if there is none. `nobody` tells whether the nation
// would then appoint no one, applicants included.
static uint8_t *findBestCandidate(uint8_t *team, int64_t *strictness, bool *nobody) {
	const BestCandidateFn find = (BestCandidateFn)game_getFunction(RvaNationalBestCandidate);
	uint8_t *pools = NULL;
	*nobody = false;
	*strictness = NationalStrict;
	if (!readGlobal(RvaCandidatePools, &pools)) {
		return NULL;
	}
	uint8_t *best = find(pools, team, JobManagerCode, NULL, NationalStrict);
	const int16_t reputation = readReputation(team, TeamReputation);
	if (!best || reputation < NationalPickyReputation ||
			reputation * 0.7 <= readReputation(best, NonPlayerCurrentReputation)) {
		return best; // with no candidate, an applicant is taken whatever his score
	}
	*strictness = NationalRelaxed;
	best = find(pools, team, JobManagerCode, NULL, NationalRelaxed);
	if (!best || reputation * 0.5 > readReputation(best, NonPlayerCurrentReputation)) {
		*strictness = NationalAnyone;
		best = find(pools, team, JobManagerCode, NULL, NationalAnyone);
		*nobody = !best;
	}
	return best;
}

// Whether the nation takes humans at all, and this one.
static bool
canManageNation(const VacancyApplicant *applicant, const uint8_t *country, uint8_t *team) {
	uint8_t *holder = NULL;
	uint8_t *news = NULL;
	uint8_t *blocks = NULL;
	uint8_t *nation = NULL;
	uint8_t *federation = NULL;
	uint8_t second = 0;
	if (!((TeamTakesHumansFn)game_getFunction(RvaTeamTakesHumans))(team, 1, 1, 0, 1, 0, 0, 0) ||
			!((NationTakesHumansFn)game_getFunction(RvaNationTakesHumans))(team) ||
			!readGlobal(RvaGameHolder, &holder) || !memory_readPointer(holder, 8, &news) ||
			!memory_readPointer(news, NationalBlocks, &blocks) ||
			!memory_readPointer(country, CountryNation, &nation)) {
		return false;
	}
	if (!readByte(country, CountryUsesSecond, &second) || !second ||
			!memory_readPointer(nation, NationSecondFederation, &federation)) {
		(void)memory_readPointer(nation, NationFederation, &federation);
	}
	return !((NationalBlockedFn)game_getFunction(RvaNationalBlocked))(
		blocks, federation, applicant->person, team
	);
}

static VacancyOutcome judgeNation(
	const VacancyApplicant *applicant,
	const uint8_t *country,
	uint8_t *team,
	uint8_t *record,
	Vacancy *vacancy
) {
	const NationalScoreFn getScore = (NationalScoreFn)game_getFunction(RvaNationalScore);
	int64_t strictness = NationalStrict;
	bool nobody = false;
	uint8_t *best = findBestCandidate(team, &strictness, &nobody);
	vacancy->toBeat = best ? getScore(applicant->scoring, best, team, JobManagerCode, strictness) : 0;
	vacancy->score = vacancy_addBonus(
		getScore(applicant->scoring, applicant->human, team, JobManagerCode, NationalAnyone)
	);
	if (!canManageNation(applicant, country, team)) {
		return VacancyNotAllowed;
	}
	const VacancyOutcome outcome = decide(applicant, team, record, vacancy);
	return nobody && outcome == VacancyAccepted ? VacancyNobody : outcome;
}

// Fills `record` with the human's application to the team, or a new one if there is none.
static void readRecord(const uint8_t *team, const uint8_t *human, uint8_t *record) {
	uint8_t *status = NULL;
	uint8_t *details = NULL;
	uint8_t **range[2] = {NULL, NULL};
	if (memory_readPointer(team, TeamStatus, &status) &&
			memory_readPointer(status, StatusManagerDetails, &details) &&
			memory_read(details + DetailsApplicants, range, sizeof range)) {
		for (uint8_t **entry = range[0]; entry < range[1]; ++entry) {
			uint8_t *applicant = NULL;
			uint8_t *person = NULL;
			if (memory_readPointer(entry, 0, &applicant) && memory_readPointer(applicant, 0, &person) &&
					person == human && memory_read(applicant, record, ApplicantReadSize)) {
				return;
			}
		}
	}
	const int32_t noScore = -1;
	memset(record, 0, ApplicantSize);
	memcpy(record, &human, sizeof human);
	memcpy(record + ApplicantScore, &noScore, sizeof noScore);
}

static void readName(const uint8_t *owner, const bool national, uint8_t *team, Vacancy *vacancy) {
	char *name = vacancy->name;
	const size_t size = sizeof vacancy->name;
	uint8_t *nation = NULL;
	uint8_t ageLimit = 0;
	const bool ok = national ? memory_readPointer(owner, CountryNation, &nation) &&
															 database_getNationName(nation, name, size)
													 : database_getClubName(owner, name, size);
	if (!ok) {
		name[0] = 0;
	}
	if (readByte(team, TeamAgeLimit, &ageLimit) && ageLimit < ScheduleNoAgeLimit) {
		vacancy->ageLimit = ageLimit;
	}
}

// Judges one advert's job; false if it is another kind of job or no longer vacant.
static bool
readVacancy(const VacancyApplicant *applicant, const uint8_t *advert, Vacancy *vacancy) {
	_Alignas(8) uint8_t record[ApplicantSize] = {0};
	uint8_t job = 0;
	uint8_t national = 0;
	uint8_t *team = NULL;
	uint8_t *owner = NULL;
	uint8_t *holder = NULL;
	const uint8_t *clubVacancy = NULL;
	*vacancy = (Vacancy){.toBeat = VacancyNoScore};
	if (!readByte(advert, AdvertJob, &job) || (job & JobCodeMask) != JobManagerCode ||
			!memory_readPointer(advert, AdvertTeam, &team) ||
			!memory_readPointer(team, TeamClub, &owner) || !readByte(team, TeamNational, &national) ||
			memory_readPointer(team, TeamManagerObject, &holder)) {
		return false;
	}
	// The Job Centre keeps adverts of clubs the save doesn't run: those have no vacancy.
	if (!national && !(clubVacancy = findClubVacancy(owner, team))) {
		return false;
	}
	readName(owner, national, team, vacancy);
	readRecord(team, applicant->human, record);
	vacancy->applied = record[ApplicantStatus] == VacancyStatusApplied;
	record[ApplicantStatus] = VacancyStatusApplied; // what applying now would make it
	vacancy->outcome = national ? judgeNation(applicant, owner, team, record, vacancy)
															: judgeClub(applicant, owner, team, clubVacancy, record, vacancy);
	if (!vacancy->applied && !((CanApplyFn)game_getFunction(RvaCanApply))(team, applicant->human)) {
		vacancy->outcome = VacancyNotAllowed;
	}
	return true;
}

// Lists the vacancies; frozen (no heap or log calls).
static void listVacancies(void *context) {
	VacancyList *list = context;
	VacancyApplicant applicant = {0};
	uint8_t *centre = NULL;
	uint8_t **range[2] = {NULL, NULL};
	game_initThread();
	list->hasHuman = readApplicant(&applicant);
	if (!list->hasHuman || !readGlobal(RvaJobCentre, &centre) ||
			!memory_read(centre + JobCentreAdverts, range, sizeof range)) {
		return;
	}
	for (uint8_t **entry = range[0]; entry < range[1] && list->count < VacancyCapacity; ++entry) {
		uint8_t *advert = NULL;
		list->count += memory_readPointer(entry, 0, &advert) &&
									 readVacancy(&applicant, advert, &list->items[list->count]);
	}
}

static void reportVacancies(const Job *job, const VacancyList *list) {
	ByteBuffer text = {0};
	size_t accepting = 0;
	bool ok = true;
	for (size_t i = 0; ok && i < list->count; ++i) {
		const Vacancy *vacancy = &list->items[i];
		char line[VacancyLineLength];
		ok = vacancy_formatLine(vacancy, line, sizeof line) && buffer_append(&text, line, strlen(line));
		accepting += vacancy->outcome == VacancyAccepted;
		log_message(
			"vacancies: %s: outcome %d, score %d, to beat %d, wage %d, limit %d, applied %d",
			vacancy->name,
			(int)vacancy->outcome,
			(int)vacancy->score,
			(int)vacancy->toBeat,
			(int)vacancy->wage,
			(int)vacancy->wageLimit,
			vacancy->applied
		);
	}
	if (!ok) {
		job_writeResult("error: out of memory listing the vacancies");
	} else if (!files_write(job->output, text.data, text.length)) {
		job_writeResult("error: cannot write the list of vacancies");
	} else {
		job_writeResult(
			"ok: %zu manager vacanc%s, %zu should accept you",
			list->count,
			list->count == 1 ? "y" : "ies",
			accepting
		);
	}
	buffer_free(&text);
}

void job_listVacancies(const Job *job) {
	static VacancyList list; // too big for the stack; one job runs at a time
	list = (VacancyList){0};
	const FreezeResult frozen = freeze_run(listVacancies, &list);
	if (frozen == FreezeNotPaused) {
		job_writeResult("error: cannot pause the game's threads; is the game idle? See the log");
	} else if (frozen == FreezeTimedOut) {
		job_writeResult("error: the check outlasted the watchdog; restart FM24. See the log");
	} else if (!list.hasHuman) {
		job_writeResult("error: cannot find a human manager; is a save loaded?");
	} else {
		vacancy_sort(list.items, list.count);
		reportVacancies(job, &list);
	}
}
