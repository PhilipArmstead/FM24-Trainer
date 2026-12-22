// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "enums/window.h"

#include <stdbool.h>
#include <wchar.h>
#include <windows.h>


// A place in a page's content area, or in the whole window for WindowPageAll. A negative `x` or `y`
// counts from the area's right or bottom edge; a `width` or `height` of 0 or less ends that far
// short of the edge.
typedef struct WindowPlace {
	int x;
	int y;
	int width;
	int height;
} WindowPlace;

typedef struct WindowControlSpec {
	int id;
	WindowPage page;
	const wchar_t *type;
	const wchar_t *text;
	DWORD style;
	WindowFont font;
	WindowLook look;
	WindowPlace place;
} WindowControlSpec;

// A white, bordered box drawn behind some of a page's controls.
typedef struct WindowPanel {
	WindowPage page;
	WindowPlace place;
} WindowPanel;

typedef struct WindowColumn {
	const wchar_t *title;
	int percent; // of the table's width; the last column takes what is left
} WindowColumn;
