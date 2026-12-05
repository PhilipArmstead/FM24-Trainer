// SPDX-License-Identifier: GPL-3.0-or-later

#include "dll/memory.h"
#include "test.h"

#include <windows.h>


TEST(memory_reads_fail_instead_of_faulting) {
	uint32_t value = 0;
	ASSERT_BOOL_EQ(memory_read(NULL, &value, sizeof value), false);
	ASSERT_BOOL_EQ(memory_readU32(NULL, 0, &value), false);
	// A freed page, as a stale pointer into the game's heap would be.
	uint8_t *freed = VirtualAlloc(NULL, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
	ASSERT_BOOL_EQ(freed && VirtualFree(freed, 0, MEM_RELEASE), true);
	uint8_t *pointer = (uint8_t *)&value;
	ASSERT_BOOL_EQ(memory_readPointer(freed, 0, &pointer), false);
	ASSERT_BOOL_EQ(pointer == NULL, true);
}

TEST(memory_reads_live_values) {
	const uint32_t number = 0xDEADBEEF;
	const uint32_t *slots[2] = {NULL, &number};
	uint32_t value = 0;
	ASSERT_BOOL_EQ(memory_readU32(&number, 0, &value), true);
	ASSERT_BOOL_EQ(value == number, true);
	uint8_t *pointer = NULL;
	ASSERT_BOOL_EQ(memory_readPointer(slots, sizeof slots[0], &pointer), true);
	ASSERT_BOOL_EQ(pointer == (const uint8_t *)&number, true);
	ASSERT_BOOL_EQ(memory_readPointer(slots, 0, &pointer), false); // a NULL pointer fails
}

void memoryTest_register(void) {
	test_run("memory reads fail instead of faulting", test_memory_reads_fail_instead_of_faulting);
	test_run("memory reads live values", test_memory_reads_live_values);
}
