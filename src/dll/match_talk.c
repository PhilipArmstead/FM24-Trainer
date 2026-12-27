// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "dll/match_talk.h"

#include "common/match_talk.h"
#include "dll/freeze.h"
#include "dll/game.h"
#include "dll/log.h"
#include "dll/match.h"
#include "dll/memory.h"
#include "enums/game.h"
#include "enums/match.h"

#include <string.h>


typedef struct Listing {
	const uint8_t *match;
	MatchTalks *talks;
} Listing;

static void listTalks(void *context);
static void listListeners(const uint8_t *match, const uint8_t *team, MatchTalks *talks);
static uint32_t findStatement(uint64_t code, const TeamTalkContext *context, uint32_t *barred);
static uint8_t *
createText(const Listing *listing, const TeamTalkContext *context, uint32_t statement);
static uint8_t *createTalk(const MatchTalks *talks, const MatchTalk *talk);

bool matchTalk_isDue(const uint8_t *match) {
	return match[MatchPeriod] == MatchPeriodKickOff || match[MatchPeriod] == MatchPeriodHalfTime;
}

bool matchTalk_list(const uint8_t *match, const int side, MatchTalks *out) {
	out->side = (uint8_t)side;
	out->tick = match_getClock(match);
	out->period = match[MatchPeriod];
	out->count = 0;
	Listing listing = {match, out};
	if (freeze_run(listTalks, &listing) != FreezeOk) {
		log_message("talks: cannot pause the game to list them");
		return false;
	}
	log_message("talks: %zu to try, %zu listeners", out->count, out->listenerCount);
	return out->count != 0;
}

bool matchTalk_add(uint8_t *match, const MatchTalks *talks, const MatchTalk *talk) {
	uint8_t *change = createTalk(talks, talk);
	if (!change) {
		return false;
	}
	match_addChange(match, change, talks->tick);
	return true;
}

// Runs while the game's threads are paused. As the talk panel does for the whole team: the codes
// that fit the situation, and each one's gestures.
static void listTalks(void *context) {
	const Listing *listing = context;
	MatchTalks *talks = listing->talks;
	const uint8_t *match = listing->match;
	const uint8_t *team = memory_getPointer(match, MatchTeamHome + 8 * (ptrdiff_t)talks->side);
	game_initThread();
	listListeners(match, team, talks);
	memcpy(&talks->manager, memory_getPointer(team, TeamManager) + ManagerUid, sizeof talks->manager);
	TeamTalkContext situation = {
		.situation = ((TeamContextFn)game_getFunction(RvaTeamContext))(match, team, 0),
		.standing = ((TeamStandingFn)game_getFunction(RvaTeamStanding))(match, team),
	};
	memcpy(&situation.teamSituation, team + TeamSituation, sizeof situation.teamSituation);
	memcpy(&situation.teamFlags, team + TeamFlags, sizeof(uint16_t));
	uint32_t statements[TalkCodeCount];
	uint32_t hidden = UINT32_MAX; // the gestures barred for every statement
	for (unsigned i = 0; i < TalkCodeCount; ++i) {
		statements[i] = findStatement((uint64_t)1 << i, &situation, &hidden);
	}
	for (unsigned i = 0; i < TalkCodeCount; ++i) {
		if (!statements[i]) {
			continue;
		}
		const uint64_t code = (uint64_t)1 << i;
		uint32_t barred = 0;
		((TeamTalkCodeGesturesFn)game_getFunction(RvaTeamTalkCodeGestures))(&barred, code);
		uint8_t *text = createText(listing, &situation, statements[i]);
		uint32_t length = 0;
		if (text) {
			memcpy(&length, text, sizeof length);
		}
		for (unsigned j = 0; j < TalkGestureCount; ++j) {
			const uint8_t gesture = matchTalkGestures[j];
			if (gesture && (((barred | hidden) >> gesture) & 1)) {
				continue;
			}
			MatchTalk *talk = &talks->talks[talks->count++];
			talk->code = code;
			talk->statement = statements[i];
			talk->gesture = gesture;
			matchTalk_formatText(
				gesture,
				text ? (const char *)text + sizeof length : "?",
				text ? length : 1,
				talk->text,
				sizeof talk->text
			);
		}
		((StringReleaseFn)game_getFunction(RvaStringRelease))(&text);
	}
}

// Those on the pitch hear the talk; at half-time the change also names whoever has been taken off.
static void listListeners(const uint8_t *match, const uint8_t *team, MatchTalks *talks) {
	talks->listenerCount = 0;
	for (int i = 0; i < TalkMaxListeners; ++i) {
		const uint8_t *player = memory_getPointer(team, TeamPlayers + 8 * (ptrdiff_t)i);
		if (!player) {
			continue;
		}
		const bool onPitch = player[PlayerOnPitch] == 1;
		if (!onPitch &&
				(talks->period != MatchPeriodHalfTime ||
					((MinutesPlayedFn)game_getFunction(RvaMinutesPlayed))(player) < TalkMinutesPlayed)) {
			continue;
		}
		MatchTalkListener *listener = &talks->listeners[talks->listenerCount++];
		listener->index = (uint8_t)i;
		listener->onPitch = onPitch;
		listener->context = ((PlayerContextFn)game_getFunction(RvaPlayerContext))(match, player);
		memcpy(&listener->uid, player + PlayerUid, sizeof listener->uid);
	}
}

// The first statement the game offers for `code`, 0 if none; `barred` keeps only the gestures all
// its statements bar too.
static uint32_t
findStatement(const uint64_t code, const TeamTalkContext *context, uint32_t *barred) {
	static const uint64_t zeros[2] = {0};
	const TeamTalkStatementsFn list = (TeamTalkStatementsFn)game_getFunction(RvaTeamTalkStatements);
	if (!((TeamTalkOfferedFn)game_getFunction(RvaTeamTalkOffered))(code, context, zeros)) {
		return 0;
	}
	uint8_t *ids[3] = {NULL}; // {start, end, capacity}
	const int listed = list(code, context, 1, 4, ids);
	uint32_t first = 0;
	if (listed != list(0, context, 1, 5, NULL)) {
		for (const uint8_t *at = ids[0]; at < ids[1]; at += sizeof first) {
			const uint32_t date = TeamTalkDate;
			uint32_t statement = 0;
			uint32_t own = 0;
			memcpy(&statement, at, sizeof statement);
			((TeamTalkStatementGesturesFn)game_getFunction(RvaTeamTalkStatementGestures))(
				&own, statement, &date
			);
			*barred &= own;
			first = first ? first : statement;
		}
	}
	if (ids[0]) {
		uint8_t *pool = memory_getPointer(game_getAddress(RvaChangePool), 0);
		((PoolFreeFn)game_getFunction(RvaPoolFree))(pool, ids[0], (size_t)(ids[2] - ids[0]));
	}
	return first;
}

// The statement as the talk screen words it: a game string (its u32 length, then its bytes) to
// release, or NULL.
static uint8_t *
createText(const Listing *listing, const TeamTalkContext *context, const uint32_t statement) {
	const uint8_t *match = listing->match;
	const int side = listing->talks->side;
	const uint8_t *team = memory_getPointer(match, MatchTeamHome + 8 * (ptrdiff_t)side);
	const uint8_t *opponent = memory_getPointer(match, MatchTeamHome + 8 * (ptrdiff_t)!side);
	const uint8_t *player = memory_getPointer(team, TeamPlayers);
	const uint8_t *fixture = memory_getPointer(memory_getPointer(match, MatchResult), ResultFixture);
	uint8_t *text = NULL;
	((TeamTalkTextFn)game_getFunction(RvaTeamTalkText))(
		statement,
		&text,
		0,
		0,
		1,
		memory_getPointer(team, TeamDatabaseTeam),
		memory_getPointer(opponent, TeamDatabaseTeam),
		player ? memory_getPointer(player, MatchPlayerPerson) : NULL,
		memory_getPointer(memory_getPointer(team, TeamManager), MatchPlayerPerson),
		fixture ? ((RefereeFn)game_getFunction(RvaReferee))(fixture) : NULL,
		team + TeamTalkHistory,
		context
	);
	return text;
}

// The change the talk screen sends; NULL if the game is out of memory.
static uint8_t *createTalk(const MatchTalks *talks, const MatchTalk *talk) {
	uint8_t *change = ((GameNewFn)game_getFunction(RvaGameNew))(TeamTalkSize);
	if (!change) {
		return NULL;
	}
	((TeamTalkCreateFn)game_getFunction(RvaTeamTalkCreate))(change);
	const uint32_t statement = talk ? talk->statement : TalkNoneStatement;
	change[ChangeSide] = talks->side;
	change[TeamTalkGesture] = talk ? talk->gesture : TalkNoneGesture;
	change[TeamTalkPeriod] = talks->period;
	memcpy(change + TeamTalkManager, &talks->manager, sizeof talks->manager);
	memcpy(change + TeamTalkStatement, &statement, sizeof statement);
	for (size_t i = 0; i < talks->listenerCount; ++i) {
		const MatchTalkListener *listener = &talks->listeners[i];
		if (!talk && listener->onPitch) {
			continue;
		}
		uint8_t *entry = ((TeamTalkEntryCreateFn)game_getFunction(RvaTeamTalkEntryCreate))();
		if (!entry) {
			match_deleteChange(change);
			return NULL;
		}
		const bool told = talk && listener->onPitch;
		const uint64_t code = told ? talk->code | TalkEntryWholeTeam : 0;
		const int32_t none = -1;
		memset(entry, 0, TalkEntrySize);
		memcpy(entry + TalkEntryCode, &code, sizeof code);
		memcpy(entry + TalkEntryContext, &listener->context, sizeof listener->context);
		memcpy(entry + TalkEntryPlayer, &listener->uid, sizeof listener->uid);
		memcpy(entry + TalkEntryNoOther, &none, sizeof none);
		memcpy(entry + TalkEntryNoStat, &none, sizeof none);
		entry[TalkEntryGesture] = told ? talk->gesture : 0;
		entry[TalkEntryIndex] = listener->index;
		entry[TalkEntryRest] = TalkEntryRestValue;
		((TeamTalkEntryAppendFn)game_getFunction(RvaTeamTalkEntryAppend))(
			change + TeamTalkObject, entry
		);
	}
	return change;
}
