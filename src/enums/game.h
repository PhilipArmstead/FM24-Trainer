// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

// What the DLL knows about fm.exe (Football Manager 24, build 24.2): code addresses and object
// layouts. Addresses are RVAs (offsets from the module base, which ASLR may move).
#pragma once


// PE timestamps of the builds these addresses are valid for. The Epic Games build is a separate
// link of the same source with every address below at the same RVA.
enum GameBuild {
	GameTimestampSteam = 1744804480,
	GameTimestampEpic = 1744804949,
};

// Game functions.
enum GameFunction {
	RvaTlsOnDemandInit = 0x54E8E38, // TlsCallback_0(0, DLL_THREAD_ATTACH)
	// Training talks: the evaluator sub_144D08770's inputs. A0 and R0 (player, manager, 1), the
	// UI's decimal training rating (training manager, player, 0, NULL, 0, 0), the topic count of the
	// last `days` (manager, player, topic, days, 0) and a gesture's T (player, gesture id, manager,
	// 0); each object as TalkLayout says.
	RvaTalkBaseAccept = 0x4F41100, // jmp thunk
	RvaTalkBaseResist = 0x4F41650, // jmp thunk
	RvaTrainingRatingFloat = 0x38CD8B0,
	RvaTalkTopicCount = 0x33D4FC0,
	RvaTalkGestureTone = 0x3164170,
	// Whether the game offers a talk on a topic now (*RvaInteractionManager, topic, the manager's
	// person, the player's person, 0, 0, NULL, 0, 0): what shows the training screen's Praise and
	// Criticise buttons.
	RvaTalkOffered = 0x33B0870,
	// Messages to the game's services, as the quick chat panel sends them: build one (message,
	// fourcc, sender, service), write its payload to MessageOutput, post it, destroy it. The game
	// processes posted messages in order on its own thread.
	RvaMessageCreate = 0x1050890,
	RvaMessagePost = 0x3AD960, // jmp thunk
	RvaMessageDestroy = 0xBBF80,
	// A person's conversation with another (interaction object, ConversationKind, the other's
	// unique ID, ConversationSlot, -1, 0), as the "cprc" handler finds it (sub_143393E20).
	RvaConversationFind = 0x32B4040, // jmp thunk
	// Writes a person to a message's output (person, &MessageOutput slot, 0); returns false on a
	// failed write.
	RvaPersonWrite = 0x2409A00,
};

// Game data.
enum GameData {
	RvaConversationVtable = 0x5C8C998,   // CONVERSATION_EDIT_SESSION, what RvaConversationFind finds
	RvaInteractionManager = 0x6376370,   // [p]: the talk-offered check's first argument
	RvaHumanNonPlayerVtable = 0x5A6A388, // db::HUMAN_NON_PLAYER
	RvaPeopleList = 0x642ED38,           // [p] + PeopleListHolder -> {start, end}
	RvaTlsIndex = 0x638EEC0,             // fm.exe's _tls_index
	RvaTrainingManager = 0x63651C8,      // [p]
};

// Database layouts.
enum DatabaseLayout {
	PersonRowId = 0x08, // u32: the person's database row
	PersonUniqueId = 0x0C,
	PersonForename = 0x58, // doubly indirect string
	PersonSurname = 0x60,  // doubly indirect string
	PersonContract = 0xC8,
	PlayerTrainingRating = 0x1C0, // u8, 1-20, in the player record
	ContractTeam = 0x10,
	TeamClub = 0x30,
	PeopleListHolder = 0x80,
	RttiLocatorSignature = 1, // a complete object locator's first u32 on x64
	RttiTypeDescriptorName = 0x10,
};

// fm.exe's per-thread storage.
enum ThreadLayout {
	TebTlsPointer = 0x58, // TEB.ThreadLocalStoragePointer
	TlsInitFlag = 60,     // u8, set once the thread's TLS is initialised
};

// Training talk objects. The evaluator passes each object as a virtual base of the player record or
// the manager's complete object: `obj + 8 + vbtable[slot]`, with the vbtable at +8.
enum TalkLayout {
	Vbtable = 8,
	VbaseSlot4 = 4,
	VbaseSlot8 = 8,
	// The personality getters on the gesture's player object (sub_143164170): 1-20 each.
	TalkVfAmbition = 1472,
	TalkVfControversy = 1480,
	TalkVfLoyalty = 1496,
	TalkVfProfessionalism = 1512,
	TalkVfTemperament = 1528,
};

// Quick chat messages and conversations.
enum ConversationLayout {
	MessageSize = 96,       // sinetwork::MESSAGE
	MessageOutput = 24,     // its output stream
	MessageWriteSlot = 40,  // the stream's write(bytes, size)
	MessageWriteError = 16, // u32 in the stream: non-zero after a failed write
	InteractionService = 2045,
	PersonVfInteraction = 1752, // a person's interaction object (the conversation finder's first)
	ConversationKind = 38,
	ConversationSlot = 1,         // the quick chat's slot byte in every message
	ConversationLines = 16,       // vector<LINE *>: the lines said so far
	LineSpeaker = 0x08,           // u32 reference: table << 24 | the speaker's PersonRowId
	LineId = 0xB0,                // u32: the line (the interaction XML's response id)
	PersonReference = 0x01000000, // a person's reference: this | PersonRowId
};

// Checking the code before calling it (game.c).
enum GameCheck {
	GameImageSpan = 0x1E000000, // generous upper bound on fm.exe's mapped size
	JmpRel32 = 0xE9,
	JmpRel32Length = 5,
};
