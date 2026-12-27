// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

// Reads of game memory that may have been freed in the meantime. They go through
// ReadProcessMemory on our own process, so a bad address fails the read instead of crashing fm.exe.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>


bool memory_read(const void *address, void *out, size_t size);

// The pointer at `base + offset`; false (and NULL) if it can't be read or is NULL.
bool memory_readPointer(const void *base, ptrdiff_t offset, uint8_t **out);
bool memory_readU32(const void *base, ptrdiff_t offset, uint32_t *out);

// The pointer at `base + offset`, of an object known to be alive.
uint8_t *memory_getPointer(const uint8_t *base, ptrdiff_t offset);
