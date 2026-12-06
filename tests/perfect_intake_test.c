// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/perfect_intake.h"
#include "test.h"

#include <string.h>


TEST(intake_potential_spans_170_to_200) {
	ASSERT_INT_EQ(perfectIntake_getPotential(0, 0), 170);
	ASSERT_INT_EQ(perfectIntake_getPotential(29, 1), 200);
	ASSERT_INT_EQ(perfectIntake_getPotential(29, 0), 199);
	int low = 200;
	int high = 0;
	for (uint32_t roll = 0; roll < 1000; ++roll) {
		const int potential = perfectIntake_getPotential(roll * 2654435761u, roll);
		low = potential < low ? potential : low;
		high = potential > high ? potential : high;
	}
	ASSERT_INT_EQ(low, 170);
	ASSERT_INT_EQ(high, 200);
}

TEST(intake_current_is_the_best_top_up) {
	ASSERT_INT_EQ(perfectIntake_getCurrent(200, 15), 114); // 55 % + 4, no under-16 penalty
	ASSERT_INT_EQ(perfectIntake_getCurrent(170, 16), 97);
	ASSERT_INT_EQ(perfectIntake_getCurrent(180, 17), 107); // 57.5 %
	ASSERT_INT_EQ(perfectIntake_getCurrent(180, 19), 121); // 65 %
	ASSERT_INT_EQ(perfectIntake_getCurrent(180, 40), 179); // capped at 100 %, kept below PA
}

TEST(intake_personality_is_perfect) {
	uint8_t personality[PersonalityLength];
	perfectIntake_fillPersonality(personality);
	const uint8_t expected[PersonalityLength] = {20, 20, 20, 20, 20, 20, 20, 1};
	ASSERT_BOOL_EQ(memcmp(personality, expected, sizeof expected) == 0, true);
}

TEST(intake_hidden_attributes_are_perfect) {
	uint8_t attributes[AttributeCount];
	memset(attributes, 50, sizeof attributes);
	perfectIntake_setHiddenAttributes(attributes);
	ASSERT_INT_EQ(attributes[AttributeDetermination], 100);
	ASSERT_INT_EQ(attributes[AttributeConsistency], 100);
	ASSERT_INT_EQ(attributes[AttributeImportantMatches], 100);
	ASSERT_INT_EQ(attributes[AttributeVersatility], 100);
	ASSERT_INT_EQ(attributes[AttributeInjuryProneness], 5);
	ASSERT_INT_EQ(attributes[AttributeDirtiness], 5);
	ASSERT_INT_EQ(attributes[AttributeFirstShaped], 50); // others untouched
}

TEST(intake_marks_a_late_developer) {
	uint8_t flags = 0;
	perfectIntake_markLateDeveloper(&flags);
	ASSERT_INT_EQ(flags, 0x40);
	flags = 0x10; // the other flags stay (Kellyman's 16 became 80)
	perfectIntake_markLateDeveloper(&flags);
	ASSERT_INT_EQ(flags, 0x50);
	perfectIntake_markLateDeveloper(&flags); // already marked: unchanged
	ASSERT_INT_EQ(flags, 0x50);
}

TEST(intake_multipliers_take_each_best) {
	float best[AttributeCount] = {0};
	float archetype[AttributeCount] = {0};
	best[20] = 1.0f;
	archetype[20] = 0.8f;
	archetype[30] = 1.3f;
	archetype[3] = 9.0f; // positions are not shaped
	perfectIntake_raiseMultipliers(best, archetype);
	ASSERT_BOOL_EQ(best[20] == 1.0f, true);
	ASSERT_BOOL_EQ(best[30] == 1.3f, true);
	ASSERT_BOOL_EQ(best[3] == 0.0f, true);
}

void perfectIntakeTest_register(void) {
	test_run("intake potential spans 170 to 200", test_intake_potential_spans_170_to_200);
	test_run("intake current is the best top-up", test_intake_current_is_the_best_top_up);
	test_run("intake personality is perfect", test_intake_personality_is_perfect);
	test_run("intake hidden attributes are perfect", test_intake_hidden_attributes_are_perfect);
	test_run("intake marks a late developer", test_intake_marks_a_late_developer);
	test_run("intake multipliers take each best", test_intake_multipliers_take_each_best);
}
