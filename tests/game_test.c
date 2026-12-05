// SPDX-License-Identifier: GPL-3.0-or-later

#include "dll/game.h"
#include "test.h"


TEST(game_refuses_to_serve_outside_fm_exe) {
	ASSERT_BOOL_EQ(game_init(), false);
}

TEST(game_converts_code_addresses_to_functions) {
	ASSERT_BOOL_EQ(game_getFunctionAt(NULL) == NULL, true);
}

void gameTest_register(void) {
	test_run("game refuses to serve outside fm.exe", test_game_refuses_to_serve_outside_fm_exe);
	test_run(
		"game converts code addresses to functions", test_game_converts_code_addresses_to_functions
	);
}
