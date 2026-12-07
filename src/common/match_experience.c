// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/match_experience.h"


size_t matchExperience_findLeavers(
	const uint32_t *tracked,
	const size_t trackedCount,
	const uint32_t *current,
	const size_t currentCount,
	uint32_t *leavers
) {
	size_t count = 0;
	size_t j = 0;
	for (size_t i = 0; i < trackedCount; ++i) {
		while (j < currentCount && current[j] < tracked[i]) {
			++j;
		}
		if (j == currentCount || current[j] != tracked[i]) {
			leavers[count++] = tracked[i];
		}
	}
	return count;
}
