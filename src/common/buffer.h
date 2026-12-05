// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "types/buffer.h"

#include <stdbool.h>
#include <stddef.h>


// Appends `size` bytes; returns false if memory runs out (the buffer is unchanged).
bool buffer_append(ByteBuffer *buffer, const void *bytes, size_t size);

// The contents as a C string ("" when empty).
const char *buffer_getString(const ByteBuffer *buffer);

void buffer_clear(ByteBuffer *buffer);
void buffer_free(ByteBuffer *buffer);
