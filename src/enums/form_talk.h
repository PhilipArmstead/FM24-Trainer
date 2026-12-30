// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once


enum FormTalkConstant {
	FormTalkTopicPraiseId = 1025,
	FormTalkTopicCriticiseId = 1002,
	// The manager's lines that make no claim about the club or a statistic.
	FormTalkLinePraise = 3250,
	FormTalkLineCriticise = 3500,
	FormTalkLineCloseCriticism = 3839, // the same words as TalkLineCloseCriticism
	FormTalkTonePraise = 1,            // the lines' tones, which decide whose score is whose
	FormTalkToneCriticise = 3,
	FormTalkRatings = 5, // the match ratings the game averages
};

// How the game sizes an accepted criticism's effect on morale (form_talk.c).
enum FormTalkEffect {
	FormTalkMaxMargin = 100,
	FormTalkMaxWill = 30,
	FormTalkLargeMargin = 70,
	FormTalkMediumMargin = 31, // the game compares with 0.3f * 100, just over 30
	FormTalkHappyMorale = 11,  // gains shrink above it
	FormTalkMaxMorale = 20,
};
