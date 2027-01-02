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
	// Form talks: the evaluator's scores for a line (player, the line's tone, 1, accept out, resist
	// out, line), false without match ratings; and morale held to what the player's age, personality
	// and complaints allow (player, morale, 1).
	RvaFormTalkScores = 0x4CE6350,
	RvaMoraleClamp = 0x217E620,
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
	// Youth intake (knowledge base: "FM24 Youth Intake — Reverse Engineering Notes"). Generates a
	// newgen's CA and PA from his template (regeneration manager, player, template, record, flag).
	RvaYouthGenerate = 0x361FB60,
	// Builds a club's intake preview (regeneration manager, club, preview).
	RvaYouthPreview = 0x361B6D0,
	// After the head of youth development's pull, rerolls a new player's Professionalism, Ambition
	// and Determination (the player's person, vbase slot 4).
	RvaYouthPersonalityDrift = 0x2435270,
	// REGENERATION_MANAGER vtable +32: picks an archetype and copies its 69 multipliers (manager,
	// HoYD category, player, multipliers, category matched, role mask).
	RvaArchetypeChoose = 0x3637DE0,
	// The calls the cheat redirects.
	RvaYouthGenerateCallIntake = 0x36241DE,    // in player creation sub_143623630
	RvaYouthGenerateCallPreview = 0x361BECA,   // in the preview, for each temporary player
	RvaYouthDriftCall = 0x3625133,             // in player creation, after the HoYD's pull
	RvaYouthPreviewCallClubScreen = 0x2E6EC52, // the club screen's "CNGr" handler
	RvaYouthPreviewCallNews = 0x3616252,       // preview day's news item
	RvaYouthPreviewCallOther = 0x3FD0F9A,
	// In the per-club intake sub_1436162F0: `cmp bx/si, 25; mov edx/r15d, 25; cmovl` caps the number
	// of templates at 25 before the existing ones are subtracted. The club is at [rbp+0x298].
	RvaYouthCountCapA = 0x3618D9C, // the youth-squad-limited path; the count ends in edx
	RvaYouthCountCapB = 0x361ABAA, // the reputation path; the count ends in r15d
	// Training schedules. The calendar's paste (sub_140C4DC30) sends a week with this (week, sender,
	// date, &object whose +152 holds the team's TeamIndex): it posts "cstw" to the training manager,
	// whose handler (sub_1438E5420) fits the week around the team's fixtures and stores it.
	RvaScheduleWeekSend = 0xC4E4A0,
	RvaScheduleWeekInit = 0x42CA620, // a default week (week): no modules, dated 1 Jan 1900
	// Whether a team's season runs on ClubSeason's second set of dates (team).
	RvaTeamUsesSecondSeason = 0x1D5A900,
	// The live match (knowledge base: "FM24 Live Match State and Interventions"). Each time a watched
	// match's session applies changes, it serialises a scratch match holding kick-off plus every
	// change so far into its DataBuffer with this call; replaying those bytes reproduces the match.
	RvaMatchSerializeCall = 0x12D10B3, // in MATCH_SESSION__apply_changes_and_broadcast
	RvaMatchSerialize = 0x1AC76A0,     // (match, stream, 0); refuses once the match has kicked off
	// Loading and playing a match, as the match harness does.
	RvaDataBufferCtor = 0x19253A0,   // (buffer)
	RvaMatchCreate = 0x1A8FAF0,      // a new, empty GAME_MATCH
	RvaMatchDeserialize = 0x1AC7840, // (match, input stream, 0)
	RvaMatchPrepare = 0x1A92070,     // jmp thunk: (match, 0)
	RvaMatchRun = 0x1A98930,         // (match, MatchRunToEnd, until tick or -1)
	// (copy from RvaMatchCreate, match): a deep copy that plays on as the original would, as the
	// viewer's highlight snapshots (sub_141279140).
	RvaMatchCopy = 0x1ACE9C0,
	// Queuing a touchline shout in the session (knowledge base: "FM24 Live Match State and
	// Interventions", Phase 2, milestone 2).
	RvaGameNew = 0x54E8A4C, // operator new (bytes): what the game deletes changes with
	RvaShoutCreate =
		0x1C33F40, // TOUCHLINE_TEAM_TALK_AS_TACTIC_CHANGE ctor (change): 11 empty entries
	RvaPoolAllocate = 0x18FEF20, // (pool, bytes): the blocks change vectors live in
	RvaPoolFree = 0x18FF320,     // (pool, block, bytes)
	// (match, {start, end, capacity} of changes, tick, side or -1): clones each change to apply at
	// `tick`, first deleting that side's changes at or after it (GAME_MATCH__queue_tactic_changes)
	RvaQueueChanges = 0x1ACC2D0,
	// The team talks the game's talk panel offers (sub_140250400, sub_140721740) and the change it
	// sends for the one given (sub_14025CCC0).
	RvaTeamContext = 0x1AA3070,   // (match, team, 0): the situation's flags, 0 before it is prepared
	RvaTeamStanding = 0x1AC9190,  // (match, team): more of them
	RvaPlayerContext = 0x1ACDD50, // (match, player): the same for one player
	RvaMinutesPlayed = 0x1B4ACD0, // jmp thunk: (player)
	RvaTeamTalkOffered = 0x1A25480, // (code, TeamTalkContext, 16 zero bytes): whether a code fits
	// (code, context, 1, 4, vector<i32>): the code's statements to offer now; it returns what (0,
	// context, 1, 5, NULL) does if there are none
	RvaTeamTalkStatements = 0x38232F0,
	RvaTeamTalkCodeGestures = 0x1A3B2A0,      // (u32 out, code): a bit set for each barred gesture
	RvaTeamTalkStatementGestures = 0x1A312A0, // (u32 out, statement, u32 *): the same
	// (statement, string out, 0, 0, 1, TEAM, the other TEAM, a player's person, the manager's person,
	// the referee or NULL, the match team's TeamTalkHistory, context)
	RvaTeamTalkText = 0x37FE7F0,
	RvaReferee = 0x1E4DB50,             // (the match result's ResultFixture)
	RvaStringRelease = 0x192E8A0,       // (string)
	RvaTeamTalkCreate = 0x1C32FA0,      // TEAM_TALK_AS_TACTIC_CHANGE ctor (change)
	RvaTeamTalkEntryCreate = 0x1A23650, // a new PLAYER_TEAM_TALK_ENTRY, its bytes unset
	RvaTeamTalkEntryAppend = 0x1A23D80, // (change + TeamTalkObject, entry)
	// Applying for a manager's job (knowledge base: "FM24 Job Applications"). The decision (managers
	// module, team, application, score to beat, wage limit, score out) changes the club's vacancy if
	// it refuses over the wage, and only then.
	RvaJobDecide = 0x2FCCC60,
	RvaCanApply = 0x33F6C00,         // (team, human)
	RvaClubJobScore = 0x3734C20,     // (human, team): without the bonus for applying
	RvaClubMinimumScore = 0x22444D0, // (club, job code, team)
	RvaClubWageLimit = 0x22129A0,    // (club, job code, team)
	RvaContractWage = 0x234A420,     // (contract, 1, team)
	RvaNationalScore = 0x4FA00A0, // (scoring module, human or candidate, team, job code, strictness)
	RvaNationalBestCandidate = 0x37049E0, // (candidate pools, team, job code, NULL, strictness)
	RvaTeamTakesHumans = 0x30394E0,       // (team, 1, 1, 0, 1, 0, 0, 0)
	RvaNationTakesHumans = 0x25FE1C0,     // (team)
	RvaNationalBlocked = 0x2CE3970,       // (blocks, federation, person, team)
	// Contract talks (knowledge base: "FM24 Contract Negotiations"). A contract here is a
	// db::FULL_CONTRACT, a state the record of the talks at SessionState.
	RvaContractCtor = 0x2171BA0, // jmp thunk: (contract)
	RvaContractDtor = 0x2171D70, // (contract): frees what it holds, not itself
	RvaOfferFill = 0x32749F0,    // (state, contract, person): the state's terms
	// (contract out, 1 byte out, state, session, player, club): what he demands at the state's
	// padding
	RvaDemandBuild = 0x3275000,
	RvaOfferScore =
		0x250D200, // (demand, offer, NULL, NULL, NULL, 1, NULL): £ a week, 0 or more agrees
	RvaClauseAdd = 0x2508840, // (contract, type, amount, number)
	// (contract, type, null date, RvaContractSeasonDate's): whether it may be added to the others
	RvaClauseAllowed = 0x2506E80,
	RvaContractSeasonDate = 0x25199E0, // (contract, date out): when its league's clauses next apply
	RvaPaddingCut = 0x2E50BE0,         // (state): takes this round's share off the padding
	RvaRoundsLeft = 0x2E50CE0,         // (state): u8, until the padding is gone
	RvaClauseLock = 0x235F560,         // (type): its bit in TalksLockedClauses
};

// Game data.
enum GameData {
	RvaConversationVtable = 0x5C8C998,    // CONVERSATION_EDIT_SESSION, what RvaConversationFind finds
	RvaInteractionManager = 0x6376370,    // [p]: the talk-offered check's first argument
	RvaHumanNonPlayerVtable = 0x5A6A388,  // db::HUMAN_NON_PLAYER
	RvaPeopleList = 0x642ED38,            // [p] + PeopleListHolder -> {start, end}
	RvaTlsIndex = 0x638EEC0,              // fm.exe's _tls_index
	RvaTrainingManager = 0x63651C8,       // [p]
	RvaPlayerStatsSource = 0x642DD60,     // [p]: its FormVfPlayerStats finds a player's statistics
	RvaRegenerationManager = 0x637C8B8,   // [p]
	RvaArchetypeChooseSlot = 0x5AF9A28,   // REGENERATION_MANAGER vtable (0x5AF9A08) +32
	RvaNullDate = 0x5A4C04C,              // "today" for a person's age getter
	RvaCurrentDate = 0x631D5BC,           // GameDate: today
	RvaSessionManager = 0x6374480,        // [p] + SessionManagerSessions -> {start, end}
	RvaSessionVtable = 0x5604F08,         // GAME_MATCH_SESSION
	RvaChangePool = 0x63634E8,            // [p]: the pool RvaPoolAllocate takes for change vectors
	RvaManagersModule = 0x642EB40,        // [p]
	RvaScoringModule = 0x642DD50,         // [p]
	RvaCandidatePools = 0x63651D0,        // [p]
	RvaJobCentre = 0x6433A98,             // [p] + JobCentreAdverts -> {start, end}
	RvaHumanManagers = 0x6365118,         // [p] + HumanManagersList -> {start, end}
	RvaGameHolder = 0x6429AD8,            // [[p] + 8] + NationalBlocks
	RvaContractSessionVtable = 0x5C85F78, // CONTRACT_DETAILS_EDIT_SESSION
};

// Clubs, teams and their training schedules (sub_1438F6940, sub_144EB1030, sub_144EB1FE0).
enum ScheduleLayout {
	ClubIndex = 0x08,        // u32: the club's place in the club list
	ClubTeams = 24,          // vector<TEAM *>: {start, end}
	ClubName = 0xC0,         // string object
	ClubSeason = 0x100,      // pointer to the season dates
	SeasonEnd = 136,         // GameDate: the season's end (Mon 20 May 2024 for the 2023/24 PL)
	SeasonEndSecond = 160,   // the same for a team on the second set
	TeamIndex = 0x08,        // u32: the team's place in the team list
	TeamAgeLimit = 44,       // u8: 100 for none
	TeamSquad = 56,          // vector<player *>: {start, end}
	TrainingContainers = 32, // in the training manager: vector of schedule containers
	ContainerTeams = 64,     // map<TEAM *, record>: its head node
	MapNodeLeft = 0,         // map node (MSVC red-black tree)
	MapNodeParent = 8,       // the head's parent is the root
	MapNodeRight = 16,
	MapNodeIsNil = 25,        // u8
	MapNodeKey = 32,          // TEAM *, or the club index of an intake
	MapNodeWeeks = 72,        // the record's vector<week *>: {start, end}, in no order
	ScheduleSenderTeam = 152, // u32 in the object RvaScheduleWeekSend reads the team from
};

// Database layouts.
enum DatabaseLayout {
	PersonRowId = 0x08, // u32: the person's database row
	PersonUniqueId = 0x0C,
	PersonForename = 0x58,   // doubly indirect string
	PersonSurname = 0x60,    // doubly indirect string
	PersonCommonName = 0x68, // doubly indirect string; absent for most people
	PersonNation = 0x70,
	PersonRelationships = 0x80, // pointer to a vector of entries: {start, end}; may be NULL
	PersonContract = 0xC8,
	RelationshipSize = 16, // the other object's pointer first
	RelationshipKind = 10, // u8: what the other object is
	RelationshipWithPlace = 2,
	RelationshipWithNation = 8,
	RelationshipCategory = 11, // u8
	RelationshipNationality = 9,
	PlaceNation = 368,            // pointer
	PlayerTrainingRating = 0x1C0, // u8, 1-20, in the player record
	ContractTeam = 0x10,
	TeamClub = 0x30,
	TeamManagerObject = 0x80, // the manager's complete object
	PeopleListHolder = 0x80,
	RttiLocatorSignature = 1, // a complete object locator's first u32 on x64
	RttiTypeDescriptorName = 0x10,
};

// Youth intake objects. A player record's person is a virtual base, as in TalkLayout.
enum YouthLayout {
	ClubUniqueId = 0x0C,
	TemplateClub = 16,      // pointer
	TemplateType = 51,      // u8: quality tier, 1 is the best
	TemplateBrothers = 128, // vector: {start, end}
	TemplateFather = 152,   // his person, or NULL
	TemplateNation = 168,
	TemplateSecondNation = 176, // may be NULL
	TemplateSurname = 200,
	TemplateSize = 232,
	PlayerCurrentAbility = 0x200,      // i16, 0-200
	PlayerPotentialAbility = 0x202,    // i16, 0-200
	PlayerAttributes = 0x208,          // 69 u8: 15 positions (1-20), then 54 attributes (x5)
	PlayerHighestCurrentAbility = 605, // u8
	PlayerHighestPotentialAbility = 606,
	PlayerDevelopmentFlags = 446, // u8: 0x40 late developer (growth runs id % 4 + 1 years late)
	PersonPersonality = 80,       // 8 u8 at vbase slot 8: adaptability ... controversy
	PersonVfAge = 408,            // char (person at vbase slot 4, const int *date)
	RegenArchetypes = 144,        // vector<record *>: {start, end}
	ArchetypeMultipliers = 16,    // 69 floats
	RegenIntakes = 256,           // map<ClubIndex, vector<template>>: its head node; MapNode* below
	IntakeTemplates = 40,         // in its nodes: {start, end}
	PreviewGrades = 48,           // vector of {u8 group, u8 grade}: {start, end}
	PreviewWeakGroups = 104,      // vector: {start, end}
	PreviewRating = 148,          // u8, 11-20 (20 = 5 stars)
	PreviewCountLow = 149,        // u8: the count shown is low-high
	PreviewCountHigh = 150,
};

// The Job Centre, vacancies and applications (knowledge base: "FM24 Job Applications").
enum JobCentreLayout {
	JobCentreAdverts = 24,  // vector<advert *>: {start, end}
	HumanManagersList = 24, // vector<human *>: {start, end}, unemployed ones too
	HumanPerson = 1104,     // the person in a human manager's object
	AdvertTeam = 32,
	AdvertJob = 60,     // u8: the job code
	JobCodeMask = 0xFE, // the lowest bit doesn't change the job
	JobManagerCode = 16,
	TeamNational = 47, // u8: 0 for a club's team; for a nation's, TeamClub is its country
	TeamDivision = 80,
	TeamStatus = 160,
	TeamReputation = 168, // i16
	StatusManagerDetails = 192,
	DetailsApplicants = 88, // vector<application *>: {start, end}
	ApplicantScore = 8,     // i32 in an application, whose first field is the human; -1 for none yet
	ApplicantStatus = 21,   // u8: VacancyStatus
	ApplicantReadSize = 24, // what the decision reads of it
	ApplicantSize = 64,     // more than an application has
	DivisionNation = 96,
	DivisionLevel = 244, // u8: 0 is the top
	ClubBoard = 264,
	ClubFinances = 336,
	FinancesVfHasMinimum = 112, // u8 (finances)
	ClubMinimumReputation = 5250,
	BoardVacancies = 200, // vector<vacancy *>: {start, end}
	ClubVacancyTeam = 40, // the vacancy starts with a vector<candidate *>, best first
	ClubVacancyJob = 85,  // u8: the job code
	CandidateScore = 4,   // i32
	ContractVfKind = 136, // u8 (contract)
	ContractKindNoWage = 5,
	CountryUsesSecond = 185, // u8
	CountryNation = 368,
	NationName = 24, // string object
	NationFederation = 264,
	NationSecondFederation = 272, // may be NULL
	NationalBlocks = 112,
	NonPlayerCurrentReputation = 210, // i16, in a manager's object
	NationalPickyReputation = 3251,   // from here on a nation may relax its search for a manager
	// How strict it is, in the order it tries.
	NationalStrict = 2,
	NationalRelaxed = 1,
	NationalAnyone = 0,
};

// Contract talks (knowledge base: "FM24 Contract Negotiations").
enum ContractLayout {
	HumanSessions = 480, // in a human manager's object: vector<edit session *>: {start, end}
	SessionPerson = 24,
	SessionFlags = 92,   // u8
	SessionNoCut = 0x20, // these three keep the padding as it is
	SessionFixed = 7195, // u8[2]
	SessionScore = 7208, // i32: the last offer's, ContractNoScore before the first
	SessionState = 1432, // the talks as they stand
	TalksStateSize = 1416,
	TalksPadding = 88,         // i8: a percentage
	TalksRounds = 133,         // u8: offers made
	TalksPhase = 134,          // u8: TalksPhase*
	TalksLockedClauses = 1232, // u64: RvaClauseLock bits
	TalksLockedTerms = 1296,   // u16
	TalksLockedEnd = 0x2,
	TalksTeam = 1360,
	TalksPhaseOpening = 4,
	TalksPhaseContinues = 5,
	TalksPhaseWarned = 6,
	TalksPhaseWorse = 7, // he objects to a worse offer
	TalksPhaseEnded = 8,
	TalksPhaseAgreed = 9,
	TalksPhaseAgreedGladly = 10,
	PersonVfPlayer = 1704,    // player record * (person), NULL if he isn't one
	ContractObjectSize = 256, // more than a FULL_CONTRACT has
	ContractWage = 24,        // i32, a week
	ContractStart = 60,       // GameDate
	ContractEnd = 64,         // GameDate
	ContractClauses = 96,     // vector<ContractClause>: {start, end, capacity}
	ContractSigningFee = 152, // i32
	ContractAgentFee = 156,   // i32
};

// Monthly development inputs in a player record (knowledge base: "FM24 Training — Attribute
// Growth", §20).
enum MatchExperienceLayout {
	PlayerMatchPoints = 0x1AE,     // u16: match experience points this period
	PlayerLastMatchPoints = 0x1B0, // i16: last period's points, the total the development bands
	PlayerAbilityCapTier = 0x263,  // u8, 1-5: caps CA growth at 0.70/0.75/0.85/0.95 x PA, or none
};

// The match session's record, the streams the game serialises through and the match objects the
// prediction reads (match harness: game.h, match_stats.c).
enum MatchLayout {
	// The serialise call's stream is the session's output stream (session +112); the shared buffer
	// both its streams use sits at session +96.
	StreamSharedBuffer = -16,
	SharedBegin = 8,     // u8 *
	SharedEnd = 16,      // u8 *
	SharedCapacity = 24, // u8 *
	SharedPosition = 32, // u32: bytes written
	// A DataBuffer as the game lays it out: [0] vtable, [1] shared buffer, [2] input stream, [3]
	// output stream, plus slack. A stream's error code is a u32 at +16.
	DataBufferShared = 8,
	DataBufferInput = 16,
	DataBufferSize = 96,
	StreamError = 16,
	MatchChanges = 1872,  // vector<TACTIC_CHANGE *>: {start, end}
	ChangeTick = 8,       // i32: the tick it applies at, -1 for none
	MatchResult = 2352,   // the match's result object
	ResultFixture = 16,   // pointer
	ResultIncidents = 32, // vector<MATCH_INCIDENT *>: {start, end}, in the order they happened
	IncidentMinute = 48,  // u8, as shown
	IncidentSide = 49,    // u8: the player's, 0 home, 1 away
	IncidentPlayer = 50,  // u8: his PlayerSquadIndex
	IncidentType = 51,    // u8: MatchIncidentType, or one the match panel leaves out
	IncidentAdded = 52,   // u8: minutes of stoppage time past IncidentMinute
	MatchClock = 2536,    // u32, 4 ticks per second
	MatchFlags = 2724,    // u32
	MatchFinishedFlag = 0x4,
	// Both set from before kick-off until the half-time whistle, whose tick clears 0x20
	// (sub_141A93B30); extra time has 0x10 in place of 0x8.
	MatchFirstHalfFlags = 0x28,
	MatchTeamHome = 52728, // MATCH_TEAM *
	MatchTeamAway = 52736,
	MatchRunToEnd = 1, // GAME_MATCH__Run's mode
	TeamGoals = 0x248,
	TeamManager = 312, // the manager: u32 flags at ManagerFlags
	ManagerFlags = 7600,
	ManagerHumanInControl = 0x1,
	TeamPlayers = 376,       // MATCH_PLAYER *[TeamPlayerCount]
	TeamPlayerCount = 962,   // i8: the matchday squad, substitutes included
	PlayerUniqueId = 80,     // u32: the person's PersonUniqueId
	PlayerSquadIndex = 1723, // u8
	PlayerStats = 5856,      // GAME_MATCH_PLAYER_STATS *
	StatsPerson = 16,        // i32: -1 if not in the squad
	StatsExpectedGoals = 48, // float
	StatsShots = 132,
	StatsShotsOnTarget = 133,
	StatsFouls = 151,
	StatsYellowCards = 154,
	StatsRedCards = 155,
	StatsInjuredOffMinute = 164, // u8: the minute he went off injured, 0 if he didn't
	StatsPassesAttempted = 174,
	StatsPassesCompleted = 175,
	StatsCorners = 192,
	// The session and a touchline shout (TACTIC_CHANGE type 17), as the game's UI builds one in
	// sub_14025D290.
	SessionManagerSessions = 8, // vector<GAME_MATCH_SESSION *>: {start, end}
	SessionClients = 40,        // vector<GAME_MATCH_CLIENT *>: {start, end}; the viewer's is first
	SessionSharedBuffer = 96, // pointer to a StreamSharedBuffer: the last bytes it serialised, which
														// are the kick-off's until a change is applied
	SessionMatch = 64,        // GAME_MATCH *: the session's own copy, at kick-off's line-up
	SessionChanges = 256, // vector<TACTIC_CHANGE *>: {start, end, capacity}, applied at its next stop
	ChangeMinute = 12,    // u8
	ChangeType = 13,      // u8
	ChangeSide = 14,      // i8: 0 home, 1 away
	// The session's record of its viewer (GAME_MATCH_CLIENT, knowledge base: "FM24 Live Match State
	// and Interventions").
	ClientStopTick = 192, // i32: where the viewer last stopped for the session's changes
	ClientStopKind = 200, // u8: ClientStop*
	ClientStopHalfTime = 1,
	ClientStopKickOff = 4,
	ClientRunUntil = 196, // i32: the tick the viewer may simulate up to, at or just past its clock
	ClientPauseRequested = 208, // u8: the viewer has the match paused (sub_1412C9F00)
	ClientPausedOther = 212,    // u8: held for another reason
	ClientApplyChanges = 216,   // i32: 0 changes wait for a stoppage, 1 the viewer's next report does
	ChangeTypeShout = 17,
	ShoutSize = 56,
	ShoutEntries =
		16, // vector<{i32 person uid, i32 code} *>: {start, end}, one per player on the pitch
	ShoutTeamCode = 40, // i32: the team shout
	ShoutClock = 44,    // i32: the clock when given (only compared); the DLL's marker until stamped
	ShoutMinuteGiven = 48,   // u8
	TeamListedPlayers = 961, // i8: how many of TeamPlayers the UI's shout looks at
	TeamPlayerSlots = 26,    // the UI's shout looks at this many
	PlayerOnPitch = 2736,    // u8: 1 if on the pitch
	PlayerUid = 80,          // i32: the person's uid
	// A team talk (TACTIC_CHANGE type 7). The engine never reads the statement: the code, gesture and
	// period decide the players' reactions (sub_141AEA610).
	MatchPeriod = 54440, // u8: MatchPeriod*
	MatchPeriodKickOff = 0,
	MatchPeriodHalfTime = 1,
	TeamTalkSize = 128,
	TeamTalkObject = 16,
	TeamTalkManager = 112,   // i32: who gives it, his ManagerUid
	TeamTalkStatement = 116, // i32
	TeamTalkGesture = 123,   // u8
	TeamTalkPeriod = 124,    // u8: MatchPeriod
	ManagerUid = 80,         // i32
	// PLAYER_TEAM_TALK_ENTRY: one for each player it reaches, in squad order.
	TalkEntryCode = 0,     // u64: the code | TalkEntryWholeTeam, 0 if nothing was said to him
	TalkEntryContext = 24, // u64: RvaPlayerContext's
	TalkEntryPlayer = 32,  // i32: his PlayerUid
	TalkEntryNoOther = 36, // i32: -1
	TalkEntryNoStat = 48,  // i32: -1
	TalkEntryGesture = 53, // u8
	TalkEntryIndex = 54,   // u8: his place in TeamPlayers
	TalkEntryRest = 55,    // u8: TalkEntryRestValue
	TalkEntryRestValue = 127,
	TalkEntrySize = 56,
	TalkEntryWholeTeam = 0x8000,
	TalkMinutesPlayed = 5, // the least a player taken off has played to hear the half-time talk
	// What a statement's wording needs.
	TeamTalkHistory = 24,   // in a match team
	TeamFlags = 56,         // u16
	TeamDatabaseTeam = 72,  // TEAM *
	TeamSituation = 232,    // u64
	MatchPlayerPerson = 40, // the person; at the same place in the manager
	TeamTalkDate = 536,     // what the panel passes RvaTeamTalkStatementGestures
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
	// Form talks.
	FormVfPlayerStats = 536, // (source, player, 1): his statistics, or NULL
	FormRatings = 116,       // s8[FormTalkRatings] in them: the last match ratings x10, either sign
	PlayerMorale = 607,      // u8, 1-20, in the player record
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
	CallRel32 = 0xE8,
	CallRel32Length = 5,
	GameAllocationStep = 0x10000, // VirtualAlloc's granularity
	GameNearRange = 0x70000000,   // how far below fm.exe game_allocateNear looks (rel32 reach)
};
