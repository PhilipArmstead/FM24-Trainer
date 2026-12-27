// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "dll/memory.h"

#include <string.h>
#include <windows.h>


bool memory_read(const void *address, void *out, const size_t size) {
	SIZE_T got = 0;
	return ReadProcessMemory(GetCurrentProcess(), address, out, size, &got) && got == size;
}

bool memory_readPointer(const void *base, const ptrdiff_t offset, uint8_t **out) {
	*out = NULL;
	return base && memory_read((const uint8_t *)base + offset, out, sizeof *out) && *out;
}

bool memory_readU32(const void *base, const ptrdiff_t offset, uint32_t *out) {
	return base && memory_read((const uint8_t *)base + offset, out, sizeof *out);
}

uint8_t *memory_getPointer(const uint8_t *base, const ptrdiff_t offset) {
	uint8_t *pointer = NULL;
	memcpy(&pointer, base + offset, sizeof pointer);
	return pointer;
}
