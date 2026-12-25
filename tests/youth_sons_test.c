// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/youth_sons.h"
#include "dll/cheat_sons.h"
#include "enums/game.h"
#include "test.h"

#include <string.h>


TEST(sons_are_chosen_by_tier_then_nationality) {
	YouthCandidate candidates[] = {
		{.tier = 6},
		{.tier = 1, .foreign = true},
		{.tier = 2},
		{.tier = 1},
		{.tier = 1, .taken = true}, // another player's son
		{.tier = 3, .taken = true, .son = true},
	};
	ASSERT_INT_EQ((int)youthSons_choose(candidates, 6, 1), 0); // one already
	ASSERT_INT_EQ((int)youthSons_choose(candidates, 6, 3), 2);
	ASSERT_BOOL_EQ(candidates[3].son && candidates[1].son, true);
	ASSERT_BOOL_EQ(candidates[0].son || candidates[2].son || candidates[4].son, false);
	ASSERT_INT_EQ((int)youthSons_choose(candidates, 6, 2), 0); // fewer than there are
	ASSERT_INT_EQ((int)youthSons_count(candidates, 6), 3);
	ASSERT_INT_EQ((int)youthSons_choose(candidates, 6, 25), 2); // all that are left
	ASSERT_BOOL_EQ(candidates[4].son, false);
}

static void setPointer(uint8_t *base, const ptrdiff_t offset, const void *pointer) {
	memcpy(base + offset, &pointer, sizeof pointer);
}

static const void *getPointer(const uint8_t *base, const ptrdiff_t offset) {
	const void *pointer = NULL;
	memcpy(&pointer, base + offset, sizeof pointer);
	return pointer;
}

// A regeneration manager laid out as the game's, holding two clubs' intakes.
TEST(sons_are_written_to_the_stored_intake) {
	static uint8_t regeneration[RegenIntakes + sizeof(void *)];
	static uint8_t nodes[3][IntakeTemplates + 2 * sizeof(void *)]; // the head, another club, ours
	static uint8_t templates[3][TemplateSize];
	static uint8_t club[ClubIndex + sizeof(int32_t)];
	static uint8_t father[PersonContract];
	static uint8_t surname;
	static uint8_t nation;
	static uint8_t secondNation;
	static uint8_t relationships[2][RelationshipSize];
	const uint8_t *list[] = {relationships[0], relationships[0] + sizeof relationships};
	const int32_t otherIndex = 5;
	const int32_t index = 7055;
	memcpy(club + ClubIndex, &index, sizeof index);
	setPointer(regeneration, RegenIntakes, nodes[0]);
	nodes[0][MapNodeIsNil] = 1;
	setPointer(nodes[0], MapNodeParent, nodes[1]);
	memcpy(nodes[1] + MapNodeKey, &otherIndex, sizeof otherIndex);
	setPointer(nodes[1], MapNodeLeft, nodes[0]);
	setPointer(nodes[1], MapNodeRight, nodes[0]);
	YouthSonsResult result;
	cheatSons_apply(regeneration, club, father, 2, &result);
	ASSERT_INT_EQ((int)result.outcome, YouthSonsNoIntake);

	setPointer(nodes[1], MapNodeRight, nodes[2]);
	memcpy(nodes[2] + MapNodeKey, &index, sizeof index);
	setPointer(nodes[2], IntakeTemplates, templates[0]);
	setPointer(nodes[2], IntakeTemplates + (ptrdiff_t)sizeof(void *), templates + 3);
	setPointer(father, PersonSurname, &surname);
	setPointer(father, PersonNation, &nation);
	setPointer(father, PersonRelationships, list);
	relationships[0][RelationshipCategory] = 1;
	relationships[1][RelationshipCategory] = RelationshipNationality;
	relationships[1][RelationshipKind] = RelationshipWithNation;
	setPointer(relationships[1], 0, &secondNation);
	for (int i = 0; i < 3; ++i) {
		setPointer(templates[i], TemplateClub, club);
		templates[i][TemplateType] = (uint8_t)(3 - i);
	}
	setPointer(templates[1], TemplateFather, father);
	uint8_t before[2][TemplateSize];
	memcpy(before, templates, sizeof before);
	cheatSons_apply(regeneration, club, father, 2, &result);
	ASSERT_INT_EQ((int)result.outcome, YouthSonsOk);
	ASSERT_INT_EQ((int)result.players, 3);
	ASSERT_INT_EQ((int)result.before, 1);
	ASSERT_INT_EQ((int)result.added, 1);
	ASSERT_BOOL_EQ(memcmp(before, templates, sizeof before) == 0, true); // the others are untouched
	ASSERT_BOOL_EQ(getPointer(templates[2], TemplateFather) == father, true);
	ASSERT_BOOL_EQ(getPointer(templates[2], TemplateSurname) == &surname, true);
	ASSERT_BOOL_EQ(getPointer(templates[2], TemplateNation) == &nation, true);
	ASSERT_BOOL_EQ(getPointer(templates[2], TemplateSecondNation) == &secondNation, true);
	cheatSons_apply(regeneration, club, father, 2, &result); // again: nothing left to do
	ASSERT_INT_EQ((int)result.before, 2);
	ASSERT_INT_EQ((int)result.added, 0);

	setPointer(templates[0], TemplateClub, NULL);
	cheatSons_apply(regeneration, club, father, 3, &result);
	ASSERT_INT_EQ((int)result.outcome, YouthSonsUnreadable);
	ASSERT_BOOL_EQ(getPointer(templates[0], TemplateFather) == NULL, true);
}

void youthSonsTest_register(void) {
	test_run(
		"sons are chosen by tier then nationality", test_sons_are_chosen_by_tier_then_nationality
	);
	test_run("sons are written to the stored intake", test_sons_are_written_to_the_stored_intake);
}
