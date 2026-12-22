// SPDX-License-Identifier: GPL-3.0-or-later

#include "test.h"
#include "trainer/layout.h"

#include <stdio.h>
#include <windows.h>


// Every control is inside the window, and no two shown together overlap.
static void checkLayout(const RECT *client) {
	size_t count = 0;
	const WindowControlSpec *controls = layout_getControls(&count);
	for (size_t i = 0; i < count; ++i) {
		const RECT a = layout_getRect(&controls[i].place, controls[i].page, client);
		const bool inside = a.left >= 0 && a.top >= 0 && a.left < a.right && a.top < a.bottom &&
												a.right <= client->right && a.bottom <= client->bottom;
		ASSERT_BOOL_EQ(inside, true);
		for (size_t j = i + 1; j < count; ++j) {
			if (controls[i].page != controls[j].page && controls[i].page != WindowPageAll) {
				continue;
			}
			const RECT b = layout_getRect(&controls[j].place, controls[j].page, client);
			RECT overlap;
			const bool overlaps = IntersectRect(&overlap, &a, &b);
			if (overlaps) {
				(void)fprintf(stderr, "controls %zu and %zu overlap\n", i, j);
			}
			ASSERT_BOOL_EQ(overlaps, false);
		}
	}
}

TEST(layout_keeps_controls_apart) {
	// The client areas are a little smaller than the windows.
	checkLayout(&(RECT){0, 0, WindowWidth - 20, WindowHeight - 45});
	checkLayout(&(RECT){0, 0, WindowMinWidth - 20, WindowMinHeight - 45});
	checkLayout(&(RECT){0, 0, 1900, 1000});
}

void layoutTest_register(void) {
	test_run("layout keeps controls apart", test_layout_keeps_controls_apart);
}
