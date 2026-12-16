#pragma once

#include <cstdint>

// Save the World (Zone) addresses, found the way the rest of Reboot finds its addresses (finder.h): Memcury signatures over the
// loaded exe instead of fixed RVAs. Each one is resolved the first time it is asked for, logged once, and is 0 when its signature
// did not match (callers check and skip what needs it). The signatures were made from the 7.30.1 exe (CL 4834550) with
// ~/Documents/FortniteLinux/stw-tools/re/sig730.py, which grows each pattern until it matches exactly once; rip-relative and
// call displacements are wildcarded like Reboot's own patterns. Offsets the game's own code uses are read back out of that code.
//
// What is NOT found here and why: the vtable slots of server functions the client exe was compiled without (the objective's
// Activate/StartPlaying/StopObjective, the mission's OnObjectiveStatusChanged, ...). Their entries point at shared one-instruction
// stubs (ret / xor eax,eax; ret) that nothing in the exe calls, so there is no code to read the slot from; like the vtable offsets
// upstream Reboot keeps per version (NetDriver.cpp), they are the named constants at the bottom, held to 7.30.
namespace ZoneFinder
{
	bool Is730(); // the build these signatures and constants were made from (Engine_Version 422-424; Fortnite_Version reads as the CL here)

	// ---- matchmaking / lobby beacons (ZoneMatchmaking.cpp)
	uint64_t DoesSessionMatch();             // AOnlineBeaconHost session check (party/qos beacons)
	uint64_t AddEmptyServerReservation();    // APartyBeaconHost::AddEmptyServerReservationRequest
	uint64_t AllowedToProceed();             // ALobbyBeaconState::AllowedToProceed (... OnAllowedToProceed)
	uint64_t ReceivedNetworkEncryptionToken();
	uint64_t LobbyDoesSessionMatch();        // ALobbyBeaconHost::DoesSessionMatch
	uint64_t LobbyHandlePlayerLogin();       // ALobbyBeaconHost::HandlePlayerLogin
	uint64_t StartLobby();                   // ALobbyBeaconState::StartLobby

	// ---- zone world, missions, player (dllmain.cpp)
	uint64_t InitMissionManagerRecord();     // FFortMissionManagerRecord init (record handed to the game state's LoadMissionManager)
	uint64_t ActivateAIDirector();           // AFortAIDirector activation
	uint64_t NotifyWorldReady();             // AFortWorldSettings::NotifyWorldReady
	uint64_t OnRetrieveZoneInformationComplete();
	uint64_t OnRetrieveTheaterInformationComplete();
	uint64_t CreateNewWorldRecord();
	uint64_t OnInitWorldRecordComplete();    // AFortGameModeZone
	uint64_t GetPawnGoalSelectionCriteria();
	uint64_t AddItemToQuickBars();           // AFortPlayerController
	uint64_t SetHasFinishedLoading();        // AFortPlayerController
	uint64_t GetOrInitializeHero();          // AFortPlayerController

	// ---- AI crash patches (dllmain.cpp): the instruction or function each patch rewrites
	uint64_t GoalCriteriaCompareSite();      // GetPawnGoalSelectionCriteria: cmp rbx, rdi (made test rbx, rbx)
	uint64_t AIPawnBeginPlayAssignSite();    // AFortAIPawn::BeginPlay: je over the assignment registration (made jmp)
	uint64_t AssignmentRegistration();       // stubbed to ret
	uint64_t MakeGoalSelectionQuery();       // stubbed to xor eax, eax; ret

	// ---- AI manager lookups (dllmain.cpp Zone_PatchAIDirectorCallers)
	uint64_t AIManagerLookupStub();          // the folded "return nullptr" the AI director/goal manager getters became in the client exe
	// call sites (the call instruction itself) whose callee works on the goal manager, or that pass a world-context object straight through
	int GoalManagerSites(const uint64_t*& Out);
	int ContextGoalManagerSites(const uint64_t*& Out);
	int ContextDirectorSites(const uint64_t*& Out);

	// ---- replication graph (dllmain.cpp Zone_RouteQuickBars, ZoneSearch.cpp)
	uint64_t ClassRepNodePolicyLookup();     // UFortReplicationGraph class policy map lookup
	int ClassRepNodePoliciesOffset();        // the map's offset in the graph, read from the caller's lea; -1 if not found

	// ---- AI director curve warning (ZoneHusks.cpp)
	uint8_t* CurveTableWarningVerbosity();   // the log category verbosity byte FCurveTableRowHandle::Eval checks before warning

	// ---- navigation (ZoneHusks.cpp)
	uint64_t PrepareBoundsAndUnlock();       // UFortNavSystem::PrepareBoundsAndUnlock, found by the string it logs (any build)
	int PrepareBoundsSlot(void** NavSystemVTable); // the vtable index holding it (or an override that only jumps to it) in a nav system's vtable; -1 if none
	int NavSystemBoundsOffset();             // the nav system's own FNavigationBounds copy, read from PrepareBoundsAndUnlock; -1 if not found

	// The layout of the FNavigationBounds PrepareBoundsAndUnlock takes (and keeps a copy of at NavSystemBoundsOffset): UniqueID, FBox AreaBox, FNavAgentSelector SupportedAgents,
	// TWeakObjectPtr<ULevel> Level. Built from the reflected sizes of its members and checked against the stores the game's own function makes into its copy. Size is -1 if
	// either step fails. Level is the weak pointer's object index; its serial number follows.
	struct NavBoundsLayout { int Size = -1; int Min = -1, Max = -1, Valid = -1, Level = -1; };
	NavBoundsLayout FindNavBoundsLayout();
	// The vtable slot of UNavigationSystemV1::ReleaseInitialBuildingLock and the NavBuildingLockFlags offset (not reflected) it clears a bit of. Both come
	// from Athena's override ("and byte [rcx+NavBuildingLockFlags], 0xfb; ret"), which is found in the vtable of Default__AthenaNavSystem (pass its VFTable);
	// any nav system object then releases the lock with its own vtable[Slot]. -1 if not found.
	struct NavLock { int Slot = -1; int FlagsOffset = -1; uint8_t KeepMask = 0xff; }; // KeepMask: the mask that override ANDs the byte with (its immediate), to clear the lock by hand
	NavLock FindNavLock(void** AthenaNavSystemVTable);

	// Where a UProperty keeps its ArrayDim and ElementSize (not reflected). Calibrated on reflected properties whose values are known: Box.IsValid (1 x 1 byte), Vector.X
	// (1 x 4) and Box.Min (1 x 12). -1 if no single offset fits all three.
	struct PropertyLayout { int ArrayDim = -1; int ElementSize = -1; };
	PropertyLayout FindPropertyLayout();

	// ---- net driver fallbacks (NetDriver.cpp), when Reboot's own finders miss on this build
	uint64_t CreateChannelByName();
	uint64_t SetChannelActor();
	uint64_t ReplicateActor();

	// ---- vtable slots of the STW classes. Each is the index of a function (found by signature) in the class's default object's vtable, so it follows the build. The
	// objective's own three virtuals are shared return stubs with nothing to match, so they are placed next to the real functions around them (a neighbour, +1).
	// All return -1 if not found; VirtualAt gives the entry or nullptr.
	void* VirtualAt(void** VTable, int Slot);
	int ObjectiveActivateSlot();            // AFortObjectiveBase::ActivateObjective
	int ObjectiveStartPlayingSlot();        // AFortObjectiveBase::StartPlayingObjective
	int ObjectiveStopSlot();                // AFortObjectiveBase::StopObjective
	int MissionObjectiveStatusChangedSlot(); // AFortMission::OnObjectiveStatusChanged
	int MissionManagerStartPlayingSlot();   // UFortMissionManager::StartPlayingMission (a thunk)
	int GameStateLoadMissionManagerSlot();  // AFortGameStateZone::LoadMissionManager
	int PartyBeaconInitSlot();              // APartyBeaconHost::InitHostBeacon
	int LobbyBeaconInitSlot();              // ALobbyBeaconHost::Init
	int LobbySetupLobbyStateSlot();         // ALobbyBeaconHost::SetupLobbyState
	int BeaconRegisterHostSlot();           // AOnlineBeaconHost::RegisterHost

	// UProperty's ExportTextItem / ImportText_Internal vtable slots (every property type overrides them at the same index). Found as the index of a float property's own
	// overrides in that property's vtable. -1 if not found.
	int PropertyExportTextItemSlot();
	int PropertyImportTextSlot();

	// ---- vtable slots and member offsets with no code to read them from (see the top); byte offsets into the vtable / object
	namespace Fixed730
	{

		constexpr int MissionInfoPointer = 0x378;         // AFortMission's FortMissionInfo (not reflected)
		constexpr int DirectorEncounterClass = 0xca0;     // AFortAIDirector's encounter class (not reflected)
		constexpr int PrimitiveNavRelevancyFlags = 0xae;  // UPrimitiveComponent nav relevancy cache bits (not reflected)
	}
}
