// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/match_experience.h"
#include "test.h"


TEST(experience_finds_no_leavers_when_everyone_stays) {
	const uint32_t tracked[] = {3, 7, 9};
	const uint32_t current[] = {1, 3, 7, 9, 12}; // 1 and 12 are new arrivals, not leavers
	uint32_t leavers[3] = {0};
	ASSERT_INT_EQ((int)matchExperience_findLeavers(tracked, 3, current, 5, leavers), 0);
}

TEST(experience_finds_every_leaver) {
	const uint32_t tracked[] = {3, 7, 9};
	uint32_t leavers[3] = {0};
	ASSERT_INT_EQ((int)matchExperience_findLeavers(tracked, 3, NULL, 0, leavers), 3);
	ASSERT_INT_EQ((int)leavers[0], 3);
	ASSERT_INT_EQ((int)leavers[2], 9);
}

TEST(experience_finds_leavers_among_stayers) {
	const uint32_t tracked[] = {2, 4, 6, 8, 10};
	const uint32_t current[] = {1, 4, 5, 8, 11};
	uint32_t leavers[5] = {0};
	ASSERT_INT_EQ((int)matchExperience_findLeavers(tracked, 5, current, 5, leavers), 3);
	ASSERT_INT_EQ((int)leavers[0], 2);
	ASSERT_INT_EQ((int)leavers[1], 6);
	ASSERT_INT_EQ((int)leavers[2], 10);
}

TEST(experience_handles_empty_lists) {
	const uint32_t current[] = {1, 2};
	uint32_t leavers[1] = {0};
	ASSERT_INT_EQ((int)matchExperience_findLeavers(NULL, 0, current, 2, leavers), 0);
	ASSERT_INT_EQ((int)matchExperience_findLeavers(NULL, 0, NULL, 0, leavers), 0);
}

void matchExperienceTest_register(void) {
	test_run(
		"experience finds no leavers when everyone stays",
		test_experience_finds_no_leavers_when_everyone_stays
	);
	test_run("experience finds every leaver", test_experience_finds_every_leaver);
	test_run("experience finds leavers among stayers", test_experience_finds_leavers_among_stayers);
	test_run("experience handles empty lists", test_experience_handles_empty_lists);
}
