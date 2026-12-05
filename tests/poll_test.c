// SPDX-License-Identifier: GPL-3.0-or-later

#include "dll/poll.h"
#include "test.h"


// Counts its calls; true from call `readyAt` on (0: never).
typedef struct Countdown {
	int calls;
	int readyAt;
} Countdown;

static bool isReady(void *context) {
	Countdown *countdown = context;
	++countdown->calls;
	return countdown->readyAt && countdown->calls >= countdown->readyAt;
}

TEST(poll_checks_before_sleeping) {
	Countdown countdown = {.readyAt = 1};
	const double started = poll_getMilliseconds();
	ASSERT_BOOL_EQ(poll_waitUntil(isReady, &countdown, 1000, 500), true);
	ASSERT_INT_EQ(countdown.calls, 1);
	ASSERT_BOOL_EQ(poll_getMilliseconds() - started < 250, true); // no 500 ms sleep first
}

TEST(poll_keeps_checking_until_ready) {
	Countdown countdown = {.readyAt = 3};
	ASSERT_BOOL_EQ(poll_waitUntil(isReady, &countdown, 5000, 1), true);
	ASSERT_INT_EQ(countdown.calls, 3);
}

TEST(poll_gives_up_after_the_timeout) {
	Countdown countdown = {0};
	const double started = poll_getMilliseconds();
	ASSERT_BOOL_EQ(poll_waitUntil(isReady, &countdown, 30, 5), false);
	ASSERT_BOOL_EQ(poll_getMilliseconds() - started >= 30, true);
	ASSERT_BOOL_EQ(countdown.calls >= 2, true);
}

void pollTest_register(void) {
	test_run("poll checks before sleeping", test_poll_checks_before_sleeping);
	test_run("poll keeps checking until ready", test_poll_keeps_checking_until_ready);
	test_run("poll gives up after the timeout", test_poll_gives_up_after_the_timeout);
}
