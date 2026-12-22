// SPDX-License-Identifier: GPL-3.0-or-later

// How the window looks: its controls, the pages the sidebar switches between, and the drawing
// around them.
#pragma once

#include "types/window.h"

#include <stdbool.h>
#include <stddef.h>
#include <windows.h>


void layout_createControls(HWND window);

// Moves the controls to fit the window's size.
void layout_placeControls(HWND window);

void layout_showPage(HWND window, WindowPage page);

// Shows a line in the status bar, in red if it starts with "error".
void layout_setStatus(HWND window, const wchar_t *text);

// Whether the status bar shows an error.
bool layout_hasStatusError(void);

// Paints everything behind the controls.
void layout_paintBackground(HWND window, HDC dc);

// Draws one of the window's buttons (WM_DRAWITEM).
void layout_drawButton(const DRAWITEMSTRUCT *item);

// Sets a label's or checkbox's colours (WM_CTLCOLORSTATIC); returns its background brush.
HBRUSH layout_colourControl(HWND control, HDC dc);

const WindowControlSpec *layout_getControls(size_t *count);

// Where a place on `page` is in a window whose client area is `client`.
RECT layout_getRect(const WindowPlace *place, WindowPage page, const RECT *client);
