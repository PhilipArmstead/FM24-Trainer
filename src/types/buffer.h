// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <stddef.h>
#include <stdint.h>


// A growable byte buffer, also used as a string builder (it keeps a NUL after the last byte).
typedef struct ByteBuffer {
	uint8_t *data;
	size_t length;
	size_t capacity;
} ByteBuffer;
