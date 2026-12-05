#pragma once


#define TEST(name) static void test_##name(void)
#define ASSERT_INT_EQ(actual, expected)                                                            \
	test_assertIntEq((actual), (expected), #actual, __FILE__, __LINE__)
#define ASSERT_BOOL_EQ(actual, expected)                                                           \
	test_assertBoolEq((actual), (expected), #actual, __FILE__, __LINE__)
