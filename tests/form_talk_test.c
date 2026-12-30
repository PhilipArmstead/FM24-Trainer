// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/form_talk.h"
#include "common/training_talk.h"
#include "test.h"

#include <stddef.h>


// The talks held live on 2026-12-30. The game's scores for criticism are those for praise swapped.
static FormTalkInputs makePlayer(
	const int form,
	const int expected,
	const int a0,
	const int r0,
	const int prof,
	const int contr,
	const int morale,
	const int ceiling
) {
	return (FormTalkInputs){
		.rated = true,
		.accept = {form, expected},
		.resist = {expected, form},
		.baseAccept = a0,
		.baseResist = r0,
		.professionalism = prof,
		.controversy = contr,
		.morale = morale,
		.moraleCeiling = ceiling,
	};
}

TEST(form_talk_matches_the_live_talks) {
	const FormTalkInputs wooh = makePlayer(89, 70, 51, 29, 10, 10, 12, 12);
	ASSERT_INT_EQ((int)formTalk_evaluate(&wooh, TalkPraise).reply, TalkPositive);
	const FormTalkInputs costa = makePlayer(78, 70, 41, 33, 10, 10, 19, 20);
	ASSERT_INT_EQ((int)formTalk_evaluate(&costa, TalkCriticise).reply, TalkRejected);

	// Oliveira's scores were level, which he accepted for both topics.
	FormTalkInputs oliveira = makePlayer(70, 70, 36, 41, 14, 6, 14, 14);
	ASSERT_INT_EQ((int)formTalk_evaluate(&oliveira, TalkPraise).reply, TalkPositive);
	ASSERT_INT_EQ((int)formTalk_evaluate(&oliveira, TalkCriticise).reply, TalkPositive);
	oliveira.recent[TalkPraise] = 1;
	const TalkResult again = formTalk_evaluate(&oliveira, TalkPraise);
	ASSERT_INT_EQ(again.resist, 89);
	ASSERT_INT_EQ((int)again.reply, TalkOverused);

	FormTalkInputs agoume = makePlayer(59, 70, 44, 45, 15, 10, 12, 12);
	ASSERT_INT_EQ((int)formTalk_evaluate(&agoume, TalkPraise).reply, TalkRejected);
	agoume.recent[TalkCriticise] = 1;
	ASSERT_INT_EQ((int)formTalk_evaluate(&agoume, TalkCriticise).reply, TalkOverused);
}

TEST(form_talk_predicts_the_morale_criticism_adds) {
	// Agoumé went from 11 to 12, his ceiling; there he would gain nothing.
	FormTalkInputs player = makePlayer(59, 70, 44, 45, 15, 10, 11, 12);
	TalkResult result = formTalk_evaluate(&player, TalkCriticise);
	ASSERT_INT_EQ(formTalk_predictMoraleGain(&player, &result), 1);
	player.moraleCeiling = 11;
	ASSERT_INT_EQ(formTalk_predictMoraleGain(&player, &result), 0);
	player.moraleCeiling = 8; // a new complaint can put it below his morale
	ASSERT_INT_EQ(formTalk_predictMoraleGain(&player, &result), 0);
	// Above 11 a small gain rounds down to nothing.
	player.morale = 12;
	player.moraleCeiling = 20;
	ASSERT_INT_EQ(formTalk_predictMoraleGain(&player, &result), 0);
	// The sizes start at 31 and 70.
	player.morale = 11;
	player.baseAccept = player.baseResist = 0;
	result = (TalkResult){.accept = 69};
	ASSERT_INT_EQ(formTalk_predictMoraleGain(&player, &result), 1);
	result.accept = 70;
	ASSERT_INT_EQ(formTalk_predictMoraleGain(&player, &result), 2);
	player.morale = 12;
	result.accept = 30;
	ASSERT_INT_EQ(formTalk_predictMoraleGain(&player, &result), 0);
	result.accept = 31;
	ASSERT_INT_EQ(formTalk_predictMoraleGain(&player, &result), 1);
}

TEST(form_talk_plan_holds_only_talks_that_help) {
	// Praise wins when both are accepted, even at his morale ceiling: it also improves how much he
	// likes the manager.
	FormTalkInputs player = makePlayer(70, 70, 36, 41, 14, 6, 11, 11);
	TalkPlan plan = formTalk_plan(&player);
	ASSERT_BOOL_EQ(plan.talk, true);
	ASSERT_INT_EQ((int)plan.topic, TalkPraise);

	// Criticism only when it raises morale.
	player = makePlayer(59, 70, 44, 45, 15, 10, 11, 12);
	plan = formTalk_plan(&player);
	ASSERT_BOOL_EQ(plan.talk, true);
	ASSERT_INT_EQ((int)plan.topic, TalkCriticise);
	player.morale = 12;
	ASSERT_BOOL_EQ(formTalk_plan(&player).talk, false);

	// Nothing the game doesn't offer, and nothing without ratings.
	player = makePlayer(120, 70, 40, 40, 10, 10, 11, 20);
	player.unavailable[TalkPraise] = true;
	ASSERT_BOOL_EQ(formTalk_plan(&player).talk, false);
	player.unavailable[TalkPraise] = false;
	player.rated = false;
	ASSERT_BOOL_EQ(formTalk_plan(&player).talk, false);
}

TEST(form_talk_reply_lines_are_classified) {
	static const struct {
		unsigned line;
		TalkReply reply;
	} seen[] = {
		{3260, TalkPositive},
		{3261, TalkRejected},
		{3262, TalkOverused},
		{3510, TalkPositive},
		{3512, TalkRejected},
		{3625, TalkOverused},
	};
	for (size_t i = 0; i < sizeof seen / sizeof seen[0]; ++i) {
		TalkReply reply = TalkQuestioned;
		ASSERT_BOOL_EQ(trainingTalk_classifyReply(seen[i].line, &reply), true);
		ASSERT_INT_EQ((int)reply, (int)seen[i].reply);
	}
}

void formTalkTest_register(void) {
	test_run("form talk matches the live talks", test_form_talk_matches_the_live_talks);
	test_run(
		"form talk predicts the morale criticism adds",
		test_form_talk_predicts_the_morale_criticism_adds
	);
	test_run(
		"form talk plan holds only talks that help", test_form_talk_plan_holds_only_talks_that_help
	);
	test_run("form talk reply lines are classified", test_form_talk_reply_lines_are_classified);
}
