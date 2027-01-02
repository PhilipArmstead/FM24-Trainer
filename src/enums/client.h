// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once


enum ClientLimit {
	ClientReadyTimeoutMs = 10000, // from injection until the DLL has created its pipe
	ClientReadyPollMs = 50,
	ClientTalksTimeoutMs = 30 * 60 * 1000,       // a whole squad's talks, a few seconds each
	ClientIntakeTimeoutMs = 2 * 60 * 1000,       // pausing the game's threads and patching it
	ClientExperienceTimeoutMs = 2 * 60 * 1000,   // pausing the game's threads for the first pass
	ClientSonsTimeoutMs = 2 * 60 * 1000,         // pausing the game's threads
	ClientVacanciesTimeoutMs = 2 * 60 * 1000,    // pausing the game's threads
	ClientContractTimeoutMs = 2 * 60 * 1000,     // pausing the game's threads
	ClientScheduleTeamsTimeoutMs = 30 * 1000,    // reading the human clubs' teams
	ClientScheduleCopyTimeoutMs = 2 * 60 * 1000, // pausing the game, then waiting for it to store
	ClientPredictTimeoutMs = 2 * 60 * 1000,      // replaying a whole match: a few seconds
	ClientSearchTimeoutMs = 2 * 60 * 1000,       // waiting for the replay up to the latest change
	ClientSearchPollTimeoutMs = 30 * 1000,       // copying the list
	ClientSearchStopTimeoutMs = 60 * 1000,       // waiting for the replays in flight
	ClientShoutTimeoutMs = 2 * 60 * 1000, // replaying to its time, then pausing the game's threads
	ClientErrorLength = 256,
};
