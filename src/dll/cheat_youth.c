// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

// The perfect youth intake's hooks run on the game's own threads, in the middle of its youth code
// (knowledge base: "FM24 Youth Intake — Reverse Engineering Notes"):
//
// - generate (both calls of sub_14361FB60): type 1 on the template, then PA and CA overwritten;
// - personality drift (sub_142435270, the last change to a new player's personality): then the
//   personality and hidden attributes are overwritten;
// - archetype choice (vtable slot of sub_143637DE0): every multiplier raised to the best any
//   archetype has, for a human club's player being created;
// - preview (sub_14361B6D0's calls): 5 stars, grade A, the exact count;
// - the count's cap of 25 in sub_1436162F0: 25 for a human club, so the game makes 25 minus the
//   templates it already holds.

#include "dll/cheat_youth.h"

#include "common/perfect_intake.h"
#include "dll/database.h"
#include "dll/freeze.h"
#include "dll/game.h"
#include "dll/hook.h"
#include "dll/log.h"

#include <stdio.h>
#include <string.h>
#include <windows.h>


enum {
	HumanClubCapacity = 16,
	CallHookCount = 6,
	DetourBodyLength = 96,
};

typedef struct Switch {
	bool on;
	bool ok;
	const uint32_t *clubs; // the human clubs, when turning it on
	size_t clubCount;
} Switch;

static uint32_t humanClubs[HumanClubCapacity]; // written only while the game's threads are paused
static size_t humanClubCount;
static uint64_t randomState;
// The human club's player being created on this thread: set by his generation, cleared once his
// personality is final.
static _Thread_local uint8_t *creatingPlayer;

static char
onGenerateIntake(void *manager, uint8_t *player, uint8_t *youthTemplate, void *record, char flag);
static char
onGeneratePreview(void *manager, uint8_t *player, uint8_t *youthTemplate, void *record, char flag);
static void onPersonalityDrift(uint8_t *person);
static uint64_t onChooseArchetype(
	void *manager,
	uint64_t category,
	void *player,
	float *multipliers,
	bool *matched,
	uint64_t *roleMask
);
static uint64_t onPreview(void *manager, uint8_t *club, uint8_t *preview);
static int onCountCap(const uint8_t *club, int count);

static CallHook callHooks[CallHookCount] = {
	{RvaYouthGenerateCallIntake, RvaYouthGenerate, NULL},
	{RvaYouthGenerateCallPreview, RvaYouthGenerate, NULL},
	{RvaYouthDriftCall, RvaYouthPersonalityDrift, NULL},
	{RvaYouthPreviewCallClubScreen, RvaYouthPreview, NULL},
	{RvaYouthPreviewCallNews, RvaYouthPreview, NULL},
	{RvaYouthPreviewCallOther, RvaYouthPreview, NULL},
};
static const SlotHook chooseHook = {RvaArchetypeChooseSlot, RvaArchetypeChoose};

// cmp bx, 25; mov edx, 25; cmovl edx, ebx
static const uint8_t capStolenA[] =
	{0x66, 0x83, 0xFB, 0x19, 0xBA, 0x19, 0x00, 0x00, 0x00, 0x0F, 0x4C, 0xD3};
// cmp si, 25; mov r15d, 25; cmovl r15d, esi
static const uint8_t capStolenB[] =
	{0x66, 0x83, 0xFE, 0x19, 0x41, 0xBF, 0x19, 0x00, 0x00, 0x00, 0x44, 0x0F, 0x4C, 0xFE};
static DetourHook capHookA = {RvaYouthCountCapA, capStolenA, sizeof capStolenA, NULL};
static DetourHook capHookB = {RvaYouthCountCapB, capStolenB, sizeof capStolenB, NULL};

// Around the call of onCountCap(club, count): save the volatile registers the game may still need,
// align the stack, load the club from the frame (`mov rcx, [rbp+0x298]`), then restore. A's count
// is in edx (the second argument already), B's in r15d.
static const uint8_t capBeforeA[] = {
	0x50,
	0x51,
	0x41,
	0x50,
	0x41,
	0x51,
	0x41,
	0x52,
	0x41,
	0x53, // push rax, rcx, r8-r11
	0x41,
	0x54,
	0x49,
	0x89,
	0xE4, // push r12; mov r12, rsp
	0x48,
	0x83,
	0xE4,
	0xF0,
	0x48,
	0x83,
	0xEC,
	0x20, // and rsp, -16; sub rsp, 32
	0x48,
	0x8B,
	0x8D,
	0x98,
	0x02,
	0x00,
	0x00, // mov rcx, [rbp+0x298]
};
static const uint8_t capAfterA[] = {
	0x4C,
	0x89,
	0xE4,
	0x41,
	0x5C, // mov rsp, r12; pop r12
	0x89,
	0xC2, // mov edx, eax
	0x41,
	0x5B,
	0x41,
	0x5A,
	0x41,
	0x59,
	0x41,
	0x58,
	0x59,
	0x58, // pop r11-r8, rcx, rax
};
static const uint8_t capBeforeB[] = {
	0x50,
	0x51,
	0x52,
	0x41,
	0x50,
	0x41,
	0x51,
	0x41,
	0x52,
	0x41,
	0x53, // push rax, rcx, rdx, r8-r11
	0x41,
	0x54,
	0x49,
	0x89,
	0xE4, // push r12; mov r12, rsp
	0x48,
	0x83,
	0xE4,
	0xF0,
	0x48,
	0x83,
	0xEC,
	0x20, // and rsp, -16; sub rsp, 32
	0x48,
	0x8B,
	0x8D,
	0x98,
	0x02,
	0x00,
	0x00, // mov rcx, [rbp+0x298]
	0x44,
	0x89,
	0xFA, // mov edx, r15d
};
static const uint8_t capAfterB[] = {
	0x4C,
	0x89,
	0xE4,
	0x41,
	0x5C, // mov rsp, r12; pop r12
	0x41,
	0x89,
	0xC7, // mov r15d, eax
	0x41,
	0x5B,
	0x41,
	0x5A,
	0x41,
	0x59,
	0x41,
	0x58,
	0x5A,
	0x59,
	0x58, // pop r11-r8, rdx, rcx, rax
};

static void switchHooks(void *context);
static bool installHooks(void);
static void removeHooks(void);
static size_t buildCapBody(
	uint8_t *body,
	const DetourHook *hook,
	const uint8_t *before,
	size_t beforeLength,
	const uint8_t *after,
	size_t afterLength
);
static bool isHumanClub(const uint8_t *club);
static uint8_t *getVirtualBase(uint8_t *object, ptrdiff_t slot);
static uint32_t getRandom(void);
static void setAbilities(uint8_t *player);
static void raiseToBestArchetypes(float *multipliers);

size_t cheatYouth_enable(char *error, const size_t size) {
	uint32_t clubs[HumanClubCapacity];
	const size_t count = database_findHumanClubIds(clubs, HumanClubCapacity);
	if (count == 0) {
		(void)snprintf(error, size, "cannot find a club with a human manager; is a save loaded?");
		return 0;
	}
	Switch request = {.on = true, .clubs = clubs, .clubCount = count};
	const FreezeResult frozen = freeze_run(switchHooks, &request);
	if (frozen != FreezeOk || !request.ok) {
		(void)snprintf(
			error,
			size,
			frozen == FreezeOk ? "cannot patch the game; see the log"
												 : "cannot pause the game; keep it idle and try again"
		);
		return 0;
	}
	log_message("perfect youth intake on for %zu clubs", count);
	return count;
}

bool cheatYouth_disable(char *error, const size_t size) {
	Switch request = {.on = false};
	if (freeze_run(switchHooks, &request) != FreezeOk) {
		(void)snprintf(error, size, "cannot pause the game; keep it idle and try again");
		return false;
	}
	log_message("perfect youth intake off");
	return true;
}

static void switchHooks(void *context) {
	Switch *request = context;
	request->ok = true;
	if (request->on) {
		memcpy(humanClubs, request->clubs, request->clubCount * sizeof *humanClubs);
		humanClubCount = request->clubCount;
		randomState = GetTickCount64();
	}
	if (request->on && !installHooks()) {
		request->ok = false;
		removeHooks();
	} else if (!request->on) {
		removeHooks();
	}
}

static bool installHooks(void) {
	static const VoidFn replacements[CallHookCount] = {
		(VoidFn)onGenerateIntake,
		(VoidFn)onGeneratePreview,
		(VoidFn)onPersonalityDrift,
		(VoidFn)onPreview,
		(VoidFn)onPreview,
		(VoidFn)onPreview,
	};
	for (size_t i = 0; i < CallHookCount; ++i) {
		if (!hook_installCall(&callHooks[i], replacements[i])) {
			return false;
		}
	}
	uint8_t bodyA[DetourBodyLength];
	uint8_t bodyB[DetourBodyLength];
	const size_t lengthA =
		buildCapBody(bodyA, &capHookA, capBeforeA, sizeof capBeforeA, capAfterA, sizeof capAfterA);
	const size_t lengthB =
		buildCapBody(bodyB, &capHookB, capBeforeB, sizeof capBeforeB, capAfterB, sizeof capAfterB);
	return hook_installSlot(&chooseHook, (VoidFn)onChooseArchetype) &&
				 hook_installDetour(&capHookA, bodyA, lengthA) &&
				 hook_installDetour(&capHookB, bodyB, lengthB);
}

// Undoing an install that never happened rewrites what the game holds anyway, so this also rolls
// back a partial install.
static void removeHooks(void) {
	for (size_t i = 0; i < CallHookCount; ++i) {
		(void)hook_removeCall(&callHooks[i]);
	}
	(void)hook_removeSlot(&chooseHook);
	(void)hook_removeDetour(&capHookA);
	(void)hook_removeDetour(&capHookB);
}

// The stolen instructions, `before`, `call [rip+2]; jmp +8; <onCountCap>`, then `after`.
static size_t buildCapBody(
	uint8_t *body,
	const DetourHook *hook,
	const uint8_t *before,
	const size_t beforeLength,
	const uint8_t *after,
	const size_t afterLength
) {
	static const uint8_t call[] = {0xFF, 0x15, 0x02, 0x00, 0x00, 0x00, 0xEB, 0x08};
	const VoidFn target = (VoidFn)onCountCap;
	size_t length = 0;
	memcpy(body + length, hook->stolen, hook->length);
	length += hook->length;
	memcpy(body + length, before, beforeLength);
	length += beforeLength;
	memcpy(body + length, call, sizeof call);
	length += sizeof call;
	memcpy(body + length, &target, sizeof target);
	length += sizeof target;
	memcpy(body + length, after, afterLength);
	return length + afterLength;
}

static char generate(
	void *manager,
	uint8_t *player,
	uint8_t *youthTemplate,
	void *record,
	const char flag,
	const bool creating
) {
	uint8_t *club = NULL;
	memcpy(&club, youthTemplate + TemplateClub, sizeof club);
	const bool human = isHumanClub(club);
	if (human) {
		youthTemplate[TemplateType] = PerfectIntakeType;
	}
	const char result = ((YouthGenerateFn)game_getFunction(RvaYouthGenerate))(
		manager, player, youthTemplate, record, flag
	);
	if (human) {
		setAbilities(player);
	}
	if (creating) {
		creatingPlayer = human ? player : NULL;
	}
	return result;
}

static char onGenerateIntake(
	void *manager,
	uint8_t *player,
	uint8_t *youthTemplate,
	void *record,
	const char flag
) {
	return generate(manager, player, youthTemplate, record, flag, true);
}

static char onGeneratePreview(
	void *manager,
	uint8_t *player,
	uint8_t *youthTemplate,
	void *record,
	const char flag
) {
	return generate(manager, player, youthTemplate, record, flag, false);
}

static void onPersonalityDrift(uint8_t *person) {
	((PersonalityDriftFn)game_getFunction(RvaYouthPersonalityDrift))(person);
	uint8_t *player = creatingPlayer;
	if (!player || getVirtualBase(player, VbaseSlot4) != person) {
		return;
	}
	creatingPlayer = NULL;
	perfectIntake_fillPersonality(getVirtualBase(player, VbaseSlot8) + PersonPersonality);
	perfectIntake_setHiddenAttributes(player + PlayerAttributes);
	// sub_14217E290 gives this mark at random during the attribute build, which has run by now.
	perfectIntake_markLateDeveloper(player + PlayerDevelopmentFlags);
}

static uint64_t onChooseArchetype(
	void *manager,
	const uint64_t category,
	void *player,
	float *multipliers,
	bool *matched,
	uint64_t *roleMask
) {
	const uint64_t found = ((ArchetypeChooseFn)game_getFunction(RvaArchetypeChoose))(
		manager, category, player, multipliers, matched, roleMask
	);
	// shortcut: a player no archetype fits (e.g. a keeper under 177 cm) keeps the game's attributes;
	// faking a choice would need a role mask.
	if (creatingPlayer && (uint8_t)found && multipliers) {
		raiseToBestArchetypes(multipliers);
	}
	return found;
}

static uint64_t onPreview(void *manager, uint8_t *club, uint8_t *preview) {
	const uint64_t result =
		((YouthPreviewFn)game_getFunction(RvaYouthPreview))(manager, club, preview);
	if (!isHumanClub(club)) {
		return result;
	}
	preview[PreviewRating] = PerfectIntakePreviewRating;
	const uint8_t count = (uint8_t)((preview[PreviewCountLow] + preview[PreviewCountHigh]) / 2);
	preview[PreviewCountLow] = count;
	preview[PreviewCountHigh] = count;
	uint8_t *grades[2] = {NULL, NULL};
	memcpy(grades, preview + PreviewGrades, sizeof grades);
	for (uint8_t *grade = grades[0]; grade && grade + 1 < grades[1]; grade += 2) {
		if (grade[1] != PerfectIntakeNoGrade) {
			grade[1] = PerfectIntakePreviewGrade;
		}
	}
	// No weak position groups: the vector's end goes back to its start.
	memcpy(preview + PreviewWeakGroups + sizeof(void *), preview + PreviewWeakGroups, sizeof(void *));
	return result;
}

static int onCountCap(const uint8_t *club, const int count) {
	return isHumanClub(club) ? PerfectIntakeMaxCount : count;
}

static bool isHumanClub(const uint8_t *club) {
	if (!club) {
		return false;
	}
	uint32_t id = 0;
	memcpy(&id, club + ClubUniqueId, sizeof id);
	for (size_t i = 0; i < humanClubCount; ++i) {
		if (humanClubs[i] == id) {
			return true;
		}
	}
	return false;
}

// A virtual base of a player record: `object + 8 + vbtable[slot]`.
static uint8_t *getVirtualBase(uint8_t *object, const ptrdiff_t slot) {
	const uint8_t *vbtable = NULL;
	int32_t offset = 0;
	memcpy(&vbtable, object + Vbtable, sizeof vbtable);
	memcpy(&offset, vbtable + slot, sizeof offset);
	return object + Vbtable + offset;
}

// splitmix64: any spread will do, and the game's own generator stays untouched.
static uint32_t getRandom(void) {
	uint64_t z = (randomState += 0x9E3779B97F4A7C15u);
	z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9u;
	z = (z ^ (z >> 27)) * 0x94D049BB133111EBu;
	return (uint32_t)((z ^ (z >> 31)) >> 32);
}

static void setAbilities(uint8_t *player) {
	uint8_t *person = getVirtualBase(player, VbaseSlot4);
	const uint8_t *vtable = NULL;
	VoidFn age = NULL;
	memcpy(&vtable, person, sizeof vtable);
	memcpy(&age, vtable + PersonVfAge, sizeof age);
	const int years = (uint8_t)((PersonAgeFn)age)(person, game_getAddress(RvaNullDate));
	const int16_t potential = (int16_t)perfectIntake_getPotential(getRandom(), getRandom());
	const int16_t current = (int16_t)perfectIntake_getCurrent(potential, years);
	memcpy(player + PlayerCurrentAbility, &current, sizeof current);
	memcpy(player + PlayerPotentialAbility, &potential, sizeof potential);
	if (player[PlayerHighestCurrentAbility] < current) {
		player[PlayerHighestCurrentAbility] = (uint8_t)current;
	}
	if (player[PlayerHighestPotentialAbility] < potential) {
		player[PlayerHighestPotentialAbility] = (uint8_t)potential;
	}
}

// Each multiplier the chosen archetype gave, raised to the highest any archetype has.
static void raiseToBestArchetypes(float *multipliers) {
	uint8_t *manager = NULL;
	uint8_t **range[2] = {NULL, NULL};
	memcpy(&manager, game_getAddress(RvaRegenerationManager), sizeof manager);
	if (!manager) {
		return;
	}
	memcpy(range, manager + RegenArchetypes, sizeof range);
	float best[AttributeCount];
	memcpy(best, multipliers, sizeof best);
	for (uint8_t **entry = range[0]; entry && entry < range[1]; ++entry) {
		float archetype[AttributeCount];
		memcpy(archetype, *entry + ArchetypeMultipliers, sizeof archetype);
		perfectIntake_raiseMultipliers(best, archetype);
	}
	memcpy(multipliers, best, sizeof best);
}
