#include "test.h"

#include <stdio.h>


static unsigned int testsRun;
static unsigned int testsFailed;
static bool currentTestFailed;

void test_run(const char *name, const TestFunction fn) {
	currentTestFailed = false;
	++testsRun;
	fn();

	if (currentTestFailed) {
		++testsFailed;
	}
	printf("[%s] %s\n", currentTestFailed ? "FAIL" : "PASS", name);
}

int test_finish(void) {
	printf("%u tests, %u failed\n", testsRun, testsFailed);
	return testsRun == 0 || testsFailed != 0;
}

void test_assertIntEq(
	const int actual,
	const int expected,
	const char *expression,
	const char *file,
	const int line
) {
	if (expected == actual) {
		return;
	}

	currentTestFailed = true;
	fprintf(stderr, "%s:%d: %s expected %d, got %d\n", file, line, expression, expected, actual);
}

void test_assertBoolEq(
	const bool actual,
	const bool expected,
	const char *expression,
	const char *file,
	const int line
) {
	if (expected == actual) {
		return;
	}

	currentTestFailed = true;
	fprintf(
		stderr,
		"%s:%d: %s expected %s, got %s\n",
		file,
		line,
		expression,
		expected ? "true" : "false",
		actual ? "true" : "false"
	);
}

static void registerTests(void) {
	// The DLL's.
	trainingTalkTest_register();
	formTalkTest_register();
	perfectIntakeTest_register();
	youthSonsTest_register();
	matchExperienceTest_register();
	trainingScheduleTest_register();
	vacancyTest_register();
	contractTest_register();
	matchPredictionTest_register();
	matchSearchTest_register();
	matchDetailsTest_register();
	jobTest_register();
	memoryTest_register();
	gameTest_register();
	freezeTest_register();
	pollTest_register();
	// The trainer's.
	embeddedTest_register();
	clientTest_register();
	windowTest_register();
	tableTest_register();
	layoutTest_register();
}

int main(void) {
	registerTests();
	return test_finish();
}
