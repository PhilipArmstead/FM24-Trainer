// SPDX-License-Identifier: GPL-3.0-or-later

#include "dll/job.h"
#include "test.h"

#include <stdio.h>
#include <string.h>
#include <wchar.h>


// job_parse modifies its text, so each case parses a fresh copy.
static bool parseJob(const char *text, Job *job) {
	char copy[512];
	(void)snprintf(copy, sizeof copy, "%s", text);
	return job_parse(copy, job);
}

TEST(job_parses_a_training_talks_job) {
	Job job;
	ASSERT_BOOL_EQ(
		parseJob("command=training_talks\r\noutput=C:\\temp\\t\xC3\xA9.txt\n", &job), true
	);
	ASSERT_INT_EQ((int)job.command, JobTrainingTalks);
	ASSERT_BOOL_EQ(wcscmp(job.output, L"C:\\temp\\t\u00E9.txt") == 0, true);
	// Any order, blank lines allowed.
	ASSERT_BOOL_EQ(parseJob("output=C:\\x.txt\n\ncommand=training_talks", &job), true);
	ASSERT_INT_EQ((int)job.command, JobTrainingTalks);
}

TEST(job_parses_a_form_talks_job) {
	Job job;
	ASSERT_BOOL_EQ(parseJob("command=form_talks\noutput=C:\\x.txt\n", &job), true);
	ASSERT_INT_EQ((int)job.command, JobFormTalks);
	ASSERT_BOOL_EQ(parseJob("command=form_talks\n", &job), false); // no output
}

TEST(job_parses_a_perfect_intake_job) {
	Job job;
	ASSERT_BOOL_EQ(parseJob("command=perfect_intake\nenabled=1\n", &job), true);
	ASSERT_INT_EQ((int)job.command, JobPerfectIntake);
	ASSERT_INT_EQ((int)job.enabled, JobSwitchOn);
	ASSERT_BOOL_EQ(parseJob("enabled=0\ncommand=perfect_intake", &job), true);
	ASSERT_INT_EQ((int)job.enabled, JobSwitchOff);
	ASSERT_BOOL_EQ(parseJob("command=perfect_intake\n", &job), false); // no switch
	ASSERT_BOOL_EQ(parseJob("command=perfect_intake\nenabled=yes\n", &job), false);
	ASSERT_BOOL_EQ(parseJob("command=training_talks\nenabled=1\n", &job), false); // no output
}

TEST(job_parses_a_match_experience_job) {
	Job job;
	ASSERT_BOOL_EQ(parseJob("command=match_experience\nenabled=1\n", &job), true);
	ASSERT_INT_EQ((int)job.command, JobMatchExperience);
	ASSERT_INT_EQ((int)job.enabled, JobSwitchOn);
	ASSERT_BOOL_EQ(parseJob("enabled=0\ncommand=match_experience", &job), true);
	ASSERT_INT_EQ((int)job.enabled, JobSwitchOff);
	ASSERT_BOOL_EQ(parseJob("command=match_experience\n", &job), false); // no switch
}

TEST(job_parses_schedule_jobs) {
	Job job;
	ASSERT_BOOL_EQ(parseJob("command=schedule_teams\noutput=C:\\x.txt\n", &job), true);
	ASSERT_INT_EQ((int)job.command, JobScheduleTeams);
	ASSERT_BOOL_EQ(parseJob("command=schedule_teams\n", &job), false); // no output
	ASSERT_BOOL_EQ(parseJob("team=74915\ncommand=schedule_copy\n", &job), true);
	ASSERT_INT_EQ((int)job.command, JobScheduleCopy);
	ASSERT_INT_EQ((int)job.team, 74915);
	ASSERT_BOOL_EQ(parseJob("command=schedule_copy\n", &job), false); // no team
	ASSERT_BOOL_EQ(parseJob("command=schedule_copy\nteam=\n", &job), false);
	ASSERT_BOOL_EQ(parseJob("command=schedule_copy\nteam=-1\n", &job), false);
	ASSERT_BOOL_EQ(parseJob("command=schedule_copy\nteam=12x\n", &job), false);
	ASSERT_BOOL_EQ(parseJob("command=schedule_copy\nteam=4294967296\n", &job), false);
	ASSERT_BOOL_EQ(parseJob("command=schedule_teams\noutput=C:\\x\nteam=1\n", &job), false);
}

TEST(job_parses_a_predict_match_job) {
	Job job;
	ASSERT_BOOL_EQ(parseJob("command=predict_match\n", &job), true);
	ASSERT_INT_EQ((int)job.command, JobPredictMatch);
	ASSERT_BOOL_EQ(parseJob("command=predict_match\nteam=1\n", &job), false);
}

TEST(job_parses_an_inject_shout_job) {
	Job job;
	ASSERT_BOOL_EQ(parseJob("command=inject_shout\nshout=64\ntick=14760\n", &job), true);
	ASSERT_INT_EQ((int)job.command, JobInjectShout);
	ASSERT_INT_EQ((int)job.shout, 64);
	ASSERT_INT_EQ((int)job.tick, 14760);
	ASSERT_BOOL_EQ(parseJob("command=inject_shout\nshout=64\n", &job), false);        // no tick
	ASSERT_BOOL_EQ(parseJob("command=inject_shout\ntick=480\n", &job), false);        // no shout
	ASSERT_BOOL_EQ(parseJob("command=inject_shout\nshout=1\ntick=1\n", &job), false); // none
	ASSERT_BOOL_EQ(parseJob("command=inject_shout\nshout=6\ntick=1\n", &job), false); // a mix
	ASSERT_BOOL_EQ(parseJob("command=inject_shout\nshout=512\ntick=1\n", &job), false);
	ASSERT_BOOL_EQ(parseJob("command=inject_shout\nshout=2\ntick=0\n", &job), false);
	ASSERT_BOOL_EQ(parseJob("command=inject_shout\nshout=2\ntick=48001\n", &job), false);
	ASSERT_BOOL_EQ(parseJob("command=inject_shout\nshout=256\ntick=48000\n", &job), true);
	ASSERT_BOOL_EQ(parseJob("command=predict_match\nshout=2\n", &job), false);
}

TEST(job_parses_the_search_jobs) {
	Job job;
	ASSERT_BOOL_EQ(parseJob("command=search_start\n", &job), true);
	ASSERT_INT_EQ((int)job.command, JobSearchStart);
	ASSERT_BOOL_EQ(parseJob("command=search_start\ngoals=5\n", &job), false);
	ASSERT_BOOL_EQ(parseJob("command=search_stop\ngoals=1\n", &job), false);
	ASSERT_BOOL_EQ(parseJob("command=search_poll\ngoals=5\noutput=C:\\list.txt\n", &job), true);
	ASSERT_INT_EQ((int)job.command, JobSearchPoll);
	ASSERT_INT_EQ((int)job.goals, 5);
	ASSERT_BOOL_EQ(parseJob("command=search_poll\ngoals=31\noutput=C:\\list.txt\n", &job), true);
	ASSERT_BOOL_EQ(parseJob("command=search_poll\ngoals=0\noutput=C:\\list.txt\n", &job), true);
	ASSERT_BOOL_EQ(parseJob("command=search_poll\ngoals=32\noutput=C:\\list.txt\n", &job), false);
	ASSERT_BOOL_EQ(parseJob("command=search_poll\noutput=C:\\list.txt\n", &job), false); // no goals
	ASSERT_BOOL_EQ(parseJob("command=search_poll\ngoals=5\n", &job), false);             // no output
	ASSERT_BOOL_EQ(parseJob("command=search_stop\n", &job), true);
	ASSERT_INT_EQ((int)job.command, JobSearchStop);
}

TEST(job_parses_a_make_sons_job) {
	Job job;
	ASSERT_BOOL_EQ(parseJob("command=make_sons\nsons=25\n", &job), true);
	ASSERT_INT_EQ((int)job.command, JobMakeSons);
	ASSERT_INT_EQ((int)job.sons, 25);
	ASSERT_BOOL_EQ(parseJob("command=make_sons\nsons=1\n", &job), true);
	ASSERT_BOOL_EQ(parseJob("command=make_sons\nsons=0\n", &job), false);
	ASSERT_BOOL_EQ(parseJob("command=make_sons\nsons=26\n", &job), false);
	ASSERT_BOOL_EQ(parseJob("command=make_sons\n", &job), false); // no number
	ASSERT_BOOL_EQ(parseJob("command=search_stop\nsons=1\n", &job), false);
}

TEST(job_parses_a_contract_deals_job) {
	Job job;
	ASSERT_BOOL_EQ(
		parseJob("command=contract_deals\ncontract=1,0,7,1000,52,0,0,0,0\noutput=C:\\x.txt\n", &job),
		true
	);
	ASSERT_INT_EQ((int)job.command, JobContractDeals);
	ASSERT_INT_EQ((int)job.contract.player, 7);
	ASSERT_BOOL_EQ(parseJob("command=contract_deals\noutput=C:\\x.txt\n", &job), false);
	ASSERT_BOOL_EQ(parseJob("command=contract_deals\ncontract=1,0,7\noutput=C:\\x\n", &job), false);
	ASSERT_BOOL_EQ(
		parseJob("command=vacancies\ncontract=1,0,7,1000,52,0,0,0,0\noutput=C:\\x\n", &job), false
	);
}

TEST(job_parses_a_vacancies_job) {
	Job job;
	ASSERT_BOOL_EQ(parseJob("command=vacancies\noutput=C:\\x.txt\n", &job), true);
	ASSERT_INT_EQ((int)job.command, JobVacancies);
	ASSERT_BOOL_EQ(parseJob("command=vacancies\n", &job), false); // no output
	ASSERT_BOOL_EQ(parseJob("command=vacancies\noutput=C:\\x\nteam=1\n", &job), false);
}

TEST(job_rejects_malformed_jobs) {
	Job job;
	ASSERT_BOOL_EQ(parseJob("", &job), false);
	ASSERT_BOOL_EQ(parseJob("command=training_talks\n", &job), false); // no output
	ASSERT_BOOL_EQ(parseJob("output=C:\\x.txt\n", &job), false);       // no command
	ASSERT_BOOL_EQ(parseJob("command=format_c\noutput=C:\\x\n", &job), false);
	ASSERT_BOOL_EQ(parseJob("command=training_talks\noutput=\n", &job), false);
	ASSERT_BOOL_EQ(parseJob("command=training_talks\noutput=C:\\x\nteam=1\n", &job), false);
	ASSERT_BOOL_EQ(parseJob("command=training_talks\noutput=C:\\x\njunk\n", &job), false);
	ASSERT_BOOL_EQ(parseJob("command=training_talks\noutput=C:\\\xFF\n", &job), false); // not UTF-8
}

TEST(job_result_is_taken_once) {
	job_writeResult("ok: %d players", 3);
	ASSERT_BOOL_EQ(strcmp(job_takeResult(), "ok: 3 players") == 0, true);
	ASSERT_BOOL_EQ(strcmp(job_takeResult(), "") == 0, true);
}

void jobTest_register(void) {
	test_run("job parses a training talks job", test_job_parses_a_training_talks_job);
	test_run("job parses a form talks job", test_job_parses_a_form_talks_job);
	test_run("job parses a perfect intake job", test_job_parses_a_perfect_intake_job);
	test_run("job parses a match experience job", test_job_parses_a_match_experience_job);
	test_run("job parses schedule jobs", test_job_parses_schedule_jobs);
	test_run("job parses a predict match job", test_job_parses_a_predict_match_job);
	test_run("job parses an inject shout job", test_job_parses_an_inject_shout_job);
	test_run("job parses the search jobs", test_job_parses_the_search_jobs);
	test_run("job parses a make sons job", test_job_parses_a_make_sons_job);
	test_run("job parses a contract deals job", test_job_parses_a_contract_deals_job);
	test_run("job parses a vacancies job", test_job_parses_a_vacancies_job);
	test_run("job rejects malformed jobs", test_job_rejects_malformed_jobs);
	test_run("job result is taken once", test_job_result_is_taken_once);
}
