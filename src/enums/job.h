// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once


typedef enum JobCommand {
	JobNone,          // no "command=" line: the job is rejected
	JobTrainingTalks, // hold the training talk the plan picks with each player of the manager's club
	JobFormTalks,     // praise or criticise their recent form where the plan says it helps
	JobPerfectIntake, // turn the perfect youth intake on or off
	JobMatchExperience, // turn the max match experience on or off
	JobScheduleTeams,   // list the human clubs' teams whose training week can be copied
	JobScheduleCopy,    // copy a team's current training week onto the rest of its season
	JobPredictMatch,    // replay the watched match's record and report its ending
	JobInjectShout,     // queue a team shout in the session for a later tick (the match paused)
	JobSearchStart,     // start the shout search (the match paused)
	JobSearchPoll,      // report the shout search's state and list
	JobSearchStop,      // stop the shout search
	JobMakeSons,        // make players of the next youth intake the manager's sons
	JobVacancies,       // list the manager vacancies and whether each would accept the manager
	JobContractDeals,   // list the cheapest contracts the player in talks would sign
} JobCommand;

typedef enum JobSwitch {
	JobSwitchUnset, // no "enabled=" line
	JobSwitchOn,
	JobSwitchOff,
} JobSwitch;
