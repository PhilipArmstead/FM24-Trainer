// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "dll/hook.h"

#include "dll/game.h"
#include "dll/log.h"
#include "enums/game.h"
#include "enums/hook.h"

#include <string.h>
#include <windows.h>


static bool writeMemory(void *at, const void *bytes, size_t size, DWORD access);
static bool patchCall(CallHook *hook, const uint8_t *target);
static const uint8_t *getJumpTarget(const uint8_t *jump);

bool hook_installCall(CallHook *hook, const VoidFn replacement) {
	if (!hook->trampoline) {
		uint8_t *memory = game_allocateNear(HookTrampolineSize);
		if (!memory) {
			return false;
		}
		static const uint8_t jump[6] = {0xFF, 0x25, 0, 0, 0, 0}; // jmp [rip+0]
		memcpy(memory, jump, sizeof jump);
		memcpy(memory + sizeof jump, &replacement, sizeof replacement);
		FlushInstructionCache(GetCurrentProcess(), memory, HookTrampolineSize);
		hook->trampoline = memory;
	}
	return patchCall(hook, hook->trampoline);
}

bool hook_removeCall(CallHook *hook) {
	return patchCall(hook, game_getAddress(hook->original));
}

bool hook_installSlot(const SlotHook *hook, const VoidFn replacement) {
	uint8_t *slot = game_getAddress(hook->slot);
	VoidFn current = NULL;
	memcpy(&current, slot, sizeof current);
	if (current != game_getFunction(hook->original) && current != replacement) {
		log_message("fm.exe+0x%x does not hold fm.exe+0x%x", hook->slot, hook->original);
		return false;
	}
	return writeMemory(slot, &replacement, sizeof replacement, PAGE_READWRITE);
}

bool hook_removeSlot(const SlotHook *hook) {
	const VoidFn original = game_getFunction(hook->original);
	return writeMemory(game_getAddress(hook->slot), &original, sizeof original, PAGE_READWRITE);
}

bool hook_installDetour(DetourHook *hook, const uint8_t *body, const size_t length) {
	uint8_t *site = game_getAddress(hook->site);
	const bool patched = site[0] == JmpRel32 && hook->cave && getJumpTarget(site) == hook->cave;
	if (!patched && memcmp(site, hook->stolen, hook->length) != 0) {
		log_message("fm.exe+0x%x does not hold the expected instructions", hook->site);
		return false;
	}
	uint8_t jump[32];
	if (length + JmpRel32Length > HookCaveSize || hook->length > sizeof jump ||
			hook->length < JmpRel32Length) {
		log_message("the detour at fm.exe+0x%x does not fit", hook->site);
		return false;
	}
	if (!hook->cave) {
		hook->cave = game_allocateNear(HookCaveSize);
		if (!hook->cave) {
			return false;
		}
	}
	// The cave is not in use: either the site does not jump there yet, or the threads are paused.
	memcpy(hook->cave, body, length);
	uint8_t *back = hook->cave + length;
	const int32_t home = (int32_t)(site + hook->length - (back + JmpRel32Length));
	back[0] = JmpRel32;
	memcpy(back + 1, &home, sizeof home);
	FlushInstructionCache(GetCurrentProcess(), hook->cave, length + JmpRel32Length);

	memset(jump, HookNop, hook->length);
	const int32_t away = (int32_t)(hook->cave - (site + JmpRel32Length));
	jump[0] = JmpRel32;
	memcpy(jump + 1, &away, sizeof away);
	return writeMemory(site, jump, hook->length, PAGE_EXECUTE_READWRITE);
}

bool hook_removeDetour(DetourHook *hook) {
	return writeMemory(
		game_getAddress(hook->site), hook->stolen, hook->length, PAGE_EXECUTE_READWRITE
	);
}

static bool writeMemory(void *at, const void *bytes, const size_t size, const DWORD access) {
	DWORD protection = 0;
	if (!VirtualProtect(at, size, access, &protection)) {
		log_message(
			"cannot unprotect fm.exe+0x%x (Windows error %lu)", game_getRva(at), GetLastError()
		);
		return false;
	}
	memcpy(at, bytes, size);
	(void)VirtualProtect(at, size, protection, &protection);
	FlushInstructionCache(GetCurrentProcess(), at, size);
	return true;
}

// Points the hook's call at `target` if it calls the function or its trampoline now.
static bool patchCall(CallHook *hook, const uint8_t *target) {
	uint8_t *call = game_getAddress(hook->site);
	const uint8_t *current = getJumpTarget(call);
	if (call[0] != CallRel32 || (current != (const uint8_t *)game_getAddress(hook->original) &&
																(!hook->trampoline || current != hook->trampoline))) {
		log_message("fm.exe+0x%x is not a call of fm.exe+0x%x", hook->site, hook->original);
		return false;
	}
	const int32_t displacement = (int32_t)(target - (call + CallRel32Length));
	return writeMemory(call + 1, &displacement, sizeof displacement, PAGE_EXECUTE_READWRITE);
}

// Where a `call rel32` or `jmp rel32` goes.
static const uint8_t *getJumpTarget(const uint8_t *jump) {
	int32_t displacement = 0;
	memcpy(&displacement, jump + 1, sizeof displacement);
	return jump + JmpRel32Length + displacement;
}
