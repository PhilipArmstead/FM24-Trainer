#pragma once

#include "defines/test.h"
#include "types/test.h"

#include <stdbool.h>


void test_run(const char *name, TestFunction fn);
int test_finish(void);
void test_assertIntEq(int actual, int expected, const char *expression, const char *file, int line);
void test_assertBoolEq(
	bool actual,
	bool expected,
	const char *expression,
	const char *file,
	int line
);

// Each test file's tests (tests/*_test.c).
void trainingTalkTest_register(void);
void formTalkTest_register(void);
void perfectIntakeTest_register(void);
void youthSonsTest_register(void);
void matchExperienceTest_register(void);
void trainingScheduleTest_register(void);
void vacancyTest_register(void);
void contractTest_register(void);
void matchPredictionTest_register(void);
void matchSearchTest_register(void);
void matchDetailsTest_register(void);
void jobTest_register(void);
void memoryTest_register(void);
void gameTest_register(void);
void freezeTest_register(void);
void pollTest_register(void);
void embeddedTest_register(void);
void clientTest_register(void);
void windowTest_register(void);
void tableTest_register(void);
void layoutTest_register(void);
