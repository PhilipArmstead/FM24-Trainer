// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/training_talk.h"
#include "test.h"


// The talks logged live on 2026-12-04. The log shows the ratings to 2 dp; a 6.55 that S puts at
// -30 was a float just under 6.55.
static TalkInputs makePlayer(
	const int a0,
	const int r0,
	const float rating,
	const int prof,
	const int amb,
	const int loy,
	const int temp,
	const int contr
) {
	return (TalkInputs){
		.baseAccept = a0,
		.baseResist = r0,
		.rating = rating,
		.professionalism = prof,
		.ambition = amb,
		.loyalty = loy,
		.temperament = temp,
		.controversy = contr,
	};
}

TEST(talk_matches_the_logged_talks) {
	TalkInputs coutinho = makePlayer(42, 39, 4.70f, 15, 13, 10, 12, 9);
	coutinho.tone[TalkCriticise][TalkGesture1] = 3;
	TalkResult r = trainingTalk_evaluate(&coutinho, TalkCriticise, TalkGesture1);
	ASSERT_INT_EQ(r.storedAccept, 180);
	ASSERT_INT_EQ(r.accept, 186);
	ASSERT_INT_EQ((int)r.reply, TalkPositive);

	TalkInputs watkins = makePlayer(46, 36, 8.60f, 18, 13, 13, 13, 6);
	watkins.recent[TalkPraise] = 1;
	watkins.tone[TalkPraise][TalkGesture3] = 4;
	r = trainingTalk_evaluate(&watkins, TalkPraise, TalkGesture3);
	ASSERT_INT_EQ(r.resist, 53);
	ASSERT_INT_EQ(r.accept, 157); // bonus halved to 12 by the overuse
	ASSERT_BOOL_EQ(r.overused, true);
	ASSERT_INT_EQ((int)r.reply, TalkPositive);

	const TalkInputs moreno = makePlayer(37, 38, 7.05f, 13, 13, 11, 13, 10);
	r = trainingTalk_evaluate(&moreno, TalkPraise, TalkNoGesture);
	ASSERT_INT_EQ(r.resist, 48);
	ASSERT_INT_EQ(r.accept, 62);
	ASSERT_INT_EQ((int)r.reply, TalkQuestioned);

	const TalkInputs olsen = makePlayer(43, 32, 6.549f, 16, 11, 8, 16, 4);
	r = trainingTalk_evaluate(&olsen, TalkPraise, TalkNoGesture);
	ASSERT_INT_EQ(r.resist, 75);
	ASSERT_INT_EQ(r.accept, 68);
	ASSERT_INT_EQ((int)r.reply, TalkRejected);

	TalkInputs kellyman = makePlayer(35, 37, 6.549f, 10, 13, 12, 12, 7);
	kellyman.recent[TalkCriticise] = 1;
	r = trainingTalk_evaluate(&kellyman, TalkCriticise, TalkNoGesture);
	ASSERT_INT_EQ(r.accept, 44);
	ASSERT_INT_EQ(r.resist, 59);
	ASSERT_INT_EQ((int)r.reply, TalkOverused);
}

TEST(talk_back_down_adds_the_follow_up_term) {
	// Carroll: stored 32 / 60 after the push-back; Prof + Loy + Temp = 34 adds 56.
	const TalkInputs carroll = makePlayer(0, 0, 6.65f, 7, 10, 13, 14, 10);
	const TalkResult first = {.storedAccept = 32, .storedResist = 60, .reply = TalkRejected};
	const TalkResult r = trainingTalk_backDown(&carroll, TalkPraise, TalkGesture3, &first);
	ASSERT_INT_EQ(r.storedAccept, 88);
	ASSERT_INT_EQ(r.accept, 113);
	ASSERT_INT_EQ((int)r.reply, TalkPositive);
}

TEST(talk_plan_prefers_a_plain_positive_reply) {
	// Olsen at 6.55 rejects praise but accepts criticism outright.
	TalkInputs olsen = makePlayer(43, 32, 6.549f, 16, 11, 8, 16, 4);
	olsen.tone[TalkCriticise][TalkGesture3] = 5;
	TalkPlan plan = trainingTalk_plan(&olsen);
	ASSERT_BOOL_EQ(plan.talk, true);
	ASSERT_INT_EQ((int)plan.topic, TalkCriticise);
	ASSERT_INT_EQ((int)plan.gesture, TalkNoGesture); // the gesture changes nothing
	ASSERT_BOOL_EQ(plan.backDown, false);

	// Kellyman's criticism is overused, so praise and back down.
	TalkInputs kellyman = makePlayer(35, 37, 6.549f, 10, 13, 12, 12, 7);
	kellyman.recent[TalkCriticise] = 1;
	plan = trainingTalk_plan(&kellyman);
	ASSERT_INT_EQ((int)plan.topic, TalkPraise);
	ASSERT_BOOL_EQ(plan.backDown, true);
	ASSERT_INT_EQ(plan.result.accept, 116);
	ASSERT_INT_EQ((int)plan.result.reply, TalkPositive);

	// Olsen with criticism not offered by the game: no criticism planned.
	olsen.unavailable[TalkCriticise] = true;
	plan = trainingTalk_plan(&olsen);
	ASSERT_BOOL_EQ(plan.talk && plan.topic == TalkCriticise, false);
}

TEST(talk_plan_uses_a_gesture_only_when_it_flips_the_reply) {
	// Criticism: A 42 + S 6 = 48 against R0 50; a +2 tone (+4) makes it positive.
	TalkInputs close = makePlayer(42, 50, 6.53f, 10, 10, 1, 1, 20);
	close.recent[TalkPraise] = 3; // praise: overused, and too few points to back down
	close.tone[TalkCriticise][TalkGesture2] = 1;
	close.tone[TalkCriticise][TalkGesture1] = 2;
	const TalkPlan plan = trainingTalk_plan(&close);
	ASSERT_INT_EQ((int)plan.topic, TalkCriticise);
	ASSERT_INT_EQ((int)plan.gesture, TalkGesture1); // point finger
	ASSERT_INT_EQ((int)plan.result.reply, TalkPositive);
}

TEST(talk_plan_is_empty_when_no_topic_is_offered) {
	TalkInputs olsen = makePlayer(43, 32, 6.549f, 16, 11, 8, 16, 4);
	olsen.unavailable[TalkPraise] = true;
	olsen.unavailable[TalkCriticise] = true;
	ASSERT_BOOL_EQ(trainingTalk_plan(&olsen).talk, false);
}

TEST(talk_reply_lines_are_classified) {
	TalkReply reply = TalkPositive;
	ASSERT_BOOL_EQ(trainingTalk_classifyReply(1267, &reply), true); // Cash's push-back
	ASSERT_INT_EQ((int)reply, TalkRejected);
	ASSERT_BOOL_EQ(trainingTalk_classifyReply(1840, &reply), true); // Carroll after backing down
	ASSERT_INT_EQ((int)reply, TalkPositive);
	ASSERT_BOOL_EQ(trainingTalk_classifyReply(1699, &reply), false);
}

void trainingTalkTest_register(void) {
	test_run("talk matches the logged talks", test_talk_matches_the_logged_talks);
	test_run("talk back down adds the follow-up term", test_talk_back_down_adds_the_follow_up_term);
	test_run(
		"talk plan prefers a plain positive reply", test_talk_plan_prefers_a_plain_positive_reply
	);
	test_run(
		"talk plan uses a gesture only when it flips the reply",
		test_talk_plan_uses_a_gesture_only_when_it_flips_the_reply
	);
	test_run(
		"talk plan is empty when no topic is offered", test_talk_plan_is_empty_when_no_topic_is_offered
	);
	test_run("talk reply lines are classified", test_talk_reply_lines_are_classified);
}
