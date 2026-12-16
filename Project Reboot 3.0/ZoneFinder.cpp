#include "ZoneFinder.h"
#include "inc.h"
#include "reboot.h"
#include "Class.h"
#include "log.h"
#include <memcury.h>

namespace ZoneFinder
{
	namespace
	{
		// how many vtable entries are looked at: the engine's UObject vtables end well before this, and entries that do not point into the exe are skipped
		constexpr int MaxVirtualSlots = 0x200;

		uint64_t Rva(uint64_t Address) { return Address ? Address - (uint64_t)GetModuleHandleW(0) : 0; }

		// a function or instruction found by its signature, plus an optional byte offset into the pattern
		uint64_t Find(const char* Name, const char* Signature, int Offset = 0)
		{
			auto Address = Memcury::Scanner::FindPattern(Signature, false).Get();
			if (!Address)
			{
				LOG_WARN(LogDev, "ZoneFinder: {} not found", Name);
				return 0;
			}

			Address += Offset;
			LOG_INFO(LogDev, "ZoneFinder: {} at exe+0x{:x}", Name, Rva(Address));
			return Address;
		}

		// where the call (E8 rel32) at that instruction goes
		uint64_t CallTarget(const char* Name, uint64_t CallSite)
		{
			if (!CallSite) return 0;
			auto Target = Memcury::Scanner(CallSite).RelativeOffset(1).Get();
			LOG_INFO(LogDev, "ZoneFinder: {} at exe+0x{:x} (called from exe+0x{:x})", Name, Rva(Target), Rva(CallSite));
			return Target;
		}

		// a 32-bit displacement the game's own instruction uses
		int ReadDisplacement(const char* Name, uint64_t Instruction, int FieldOffset)
		{
			if (!Instruction) return -1;
			const int Value = *(int32_t*)(Instruction + FieldOffset);
			LOG_INFO(LogDev, "ZoneFinder: {} is 0x{:x} (read at exe+0x{:x})", Name, Value, Rva(Instruction));
			return Value;
		}
	}

	// ---- matchmaking / lobby beacons
	uint64_t DoesSessionMatch() { static auto A = Find("DoesSessionMatch", "48 89 5C 24 10 55 56 57 48 83 EC 40 33 ED 48 8B F2"); return A; }
	uint64_t AddEmptyServerReservation() { static auto A = Find("AddEmptyServerReservationRequest", "40 55 53 57 41 56 41 57 48 8D 6C 24 C9 48 81 EC C0 00 00 00 48 83 B9 D0 03 00 00 00"); return A; }
	uint64_t AllowedToProceed()
	{
		static auto A = Find("AllowedToProceed", "48 89 5C 24 10 48 89 74 24 18 57 48 83 EC 30 80 3D ? ? ? ? 06 48 8B F9 72 2C 48 8B 05 ? ? ? ? 4C 8D 44 24 40 48 89 44 24 40 41 B9 06 00 00 00 48 8D 05 ? ? ? ? 33 D2 33 C9 48 89 44 24 20 E8 ? ? ? ? 48 8B 9F 48 03 00 00 48 63 87 50 03 00 00 48 8D 34 C3 48 3B DE 74 47");
		return A;
	}
	uint64_t ReceivedNetworkEncryptionToken() { static auto A = Find("ReceivedNetworkEncryptionToken", "48 89 5C 24 08 48 89 74 24 10 48 89 7C 24 18 55 41 54 41 55 41 56 41 57 48 8D 6C 24 A0"); return A; }
	uint64_t LobbyDoesSessionMatch() { static auto A = Find("LobbyDoesSessionMatch", "48 89 5C 24 18 48 89 74 24 20 57 48 83 EC 40 48 89 6C 24 58"); return A; }
	uint64_t LobbyHandlePlayerLogin() { static auto A = Find("LobbyHandlePlayerLogin", "48 8B C4 55 41 55 41 56 41 57 48 8D 68 C8 48 81 EC 18 01 00 00"); return A; }
	uint64_t StartLobby() { static auto A = Find("StartLobby", "40 53 48 83 EC 20 80 B9 18 01 00 00 03 48 8B D9 75 64"); return A; }

	// ---- zone world, missions, player
	uint64_t InitMissionManagerRecord() { static auto A = Find("InitMissionManagerRecord", "48 89 5C 24 08 57 48 83 EC 20 48 8B FA 48 8B D9 48 85 D2 74 24"); return A; }
	uint64_t ActivateAIDirector() { static auto A = Find("ActivateAIDirector", "40 53 48 83 EC 20 8B 81 80 0C 00 00 48 8B D9 A8 01"); return A; }
	uint64_t NotifyWorldReady() { static auto A = Find("NotifyWorldReady", "48 8B C4 41 55 48 83 EC 40 83 B9 90 04 00 00 00"); return A; }
	uint64_t OnRetrieveZoneInformationComplete() { static auto A = Find("OnRetrieveZoneInformationComplete", "48 89 5C 24 10 48 89 74 24 18 57 48 83 EC 30 83 B9 E0 07 00 00 00"); return A; }
	uint64_t OnRetrieveTheaterInformationComplete() { static auto A = Find("OnRetrieveTheaterInformationComplete", "40 53 48 83 EC 30 83 B9 E0 07 00 00 00 7E 66 48 8B 99 D8 07 00 00"); return A; }
	uint64_t CreateNewWorldRecord() { static auto A = Find("CreateNewWorldRecord", "48 89 5C 24 20 56 41 56 41 57 48 83 EC 50 4C 8B F2"); return A; }
	uint64_t OnInitWorldRecordComplete() { static auto A = Find("OnInitWorldRecordComplete", "48 89 5C 24 10 57 48 83 EC 30 48 8B D9 E8 ? ? ? ? 48 8B 03 48 8B CB FF 90 48 0C 00 00"); return A; }
	uint64_t GetPawnGoalSelectionCriteria() { static auto A = Find("GetPawnGoalSelectionCriteria", "48 89 5C 24 18 57 48 83 EC 30 65 48 8B 04 25 58 00 00 00"); return A; }
	uint64_t AddItemToQuickBars() { static auto A = Find("AddItemToQuickBars", "48 89 5C 24 10 48 89 74 24 18 57 48 83 EC 30 48 83 B9 E8 13 00 00 00"); return A; }
	uint64_t SetHasFinishedLoading() { static auto A = Find("SetHasFinishedLoading", "48 8B C4 53 48 81 EC 80 00 00 00 80 3D ? ? ? ? 04"); return A; }
	uint64_t GetOrInitializeHero() { static auto A = Find("GetOrInitializeHero", "48 89 5C 24 18 48 89 4C 24 08 55 56 57 41 54 41 55 41 56 41 57 48 83 EC 70"); return A; }

	// ---- AI crash patches
	uint64_t GoalCriteriaCompareSite() { static auto A = Find("GetPawnGoalSelectionCriteria compare", "48 3B DF 0F 84 ? ? ? ? 66 66 0F 1F 84 00 00 00 00 00 48 8B 43 60"); return A; }
	uint64_t AIPawnBeginPlayAssignSite() { static auto A = Find("AFortAIPawn::BeginPlay assignment branch", "74 0B 48 8B D7 48 8B C8 E8 ? ? ? ? 48 8B 8F 28 05 00 00"); return A; }
	uint64_t AssignmentRegistration() { static auto A = Find("AssignmentRegistration", "40 55 53 56 48 8D 6C 24 B9 48 81 EC D0 00 00 00 48 8B 05 ? ? ? ? 48 33 C4 48 89 45 37"); return A; }
	uint64_t MakeGoalSelectionQuery() { static auto A = Find("MakeGoalSelectionQuery", "48 89 74 24 10 48 89 7C 24 18 4C 89 74 24 20 55 48 8B EC 48 83 EC 60 4D 8B F0"); return A; }

	// ---- AI manager lookups
	namespace
	{
		// each pattern starts at the call instruction
		const char* GoalManagerSitePatterns[] = {
			"E8 ? ? ? ? 48 85 C0 74 0B 48 8B D3 48 8B C8 E8 ? ? ? ? 8B D7",
			"E8 ? ? ? ? 48 85 C0 74 0B 48 8B D3 48 8B C8 E8 ? ? ? ? 33 D2",
			"E8 ? ? ? ? 48 85 C0 74 0B 48 8B D7 48 8B C8 E8 ? ? ? ? 48 8B 8F 28 05 00 00",
			"E8 ? ? ? ? 48 85 C0 74 10 48 8B D3 48 8B C8 48 83 C4 20 5B E9 ? ? ? ? 48 83 C4 20 5B C3 8B 45 10",
			"E8 ? ? ? ? 48 85 C0 74 10 48 8B D3 48 8B C8 48 83 C4 20 5B E9 ? ? ? ? 48 83 C4 20 5B C3 8B 05 ? ? ? ?",
			"E8 ? ? ? ? 48 85 C0 74 10 48 8B C8 E8 ? ? ? ? 48 8B D8 48 85 C0 75 65",
			"E8 ? ? ? ? 48 85 C0 74 10 48 8B C8 E8 ? ? ? ? 48 8B D8 48 85 C0 75 1A",
		};
		// the next four are copies of one inlined function; only the bytes after their padding tell them apart
		const char* ContextGoalManagerSitePatterns[] = {
			"E8 ? ? ? ? 48 85 C0 74 5A 33 C9 C6 44 24 20 01",
			"E8 ? ? ? ? 48 85 C0 74 48 4C 8B C3 C6 45 DF 01",
			"E8 ? ? ? ? 48 8B F8 48 85 C0 74 20 48 8B 13 48 8B CB FF 52 10",
			"E8 ? ? ? ? 48 85 C0 74 1E 80 3B 01 74 03 C6 03 01 4D 8B 0E 4C 8B C3 48 8B D7 48 89 74 24 20 48 8B C8 E8 ? ? ? ? 48 8B 4B 18 48 85 C9 74 05 E8 ? ? ? ? 48 8B 4B 08 48 85 C9 74 05 E8 ? ? ? ? 48 8B 5C 24 40 48 8B 74 24 48 48 8B 7C 24 50 48 83 C4 30 41 5E C3 CC 8A E8",
			"E8 ? ? ? ? 48 85 C0 74 1E 80 3B 01 74 03 C6 03 01 4D 8B 0E 4C 8B C3 48 8B D7 48 89 74 24 20 48 8B C8 E8 ? ? ? ? 48 8B 4B 18 48 85 C9 74 05 E8 ? ? ? ? 48 8B 4B 08 48 85 C9 74 05 E8 ? ? ? ? 48 8B 5C 24 40 48 8B 74 24 48 48 8B 7C 24 50 48 83 C4 30 41 5E C3 90",
			"E8 ? ? ? ? 48 85 C0 74 1E 80 3B 01 74 03 C6 03 01 4D 8B 0E 4C 8B C3 48 8B D7 48 89 74 24 20 48 8B C8 E8 ? ? ? ? 48 8B 4B 18 48 85 C9 74 05 E8 ? ? ? ? 48 8B 4B 08 48 85 C9 74 05 E8 ? ? ? ? 48 8B 5C 24 40 48 8B 74 24 48 48 8B 7C 24 50 48 83 C4 30 41 5E C3 CC 48 8B 0D ? ? ? ?",
			"E8 ? ? ? ? 48 85 C0 74 1E 80 3B 01 74 03 C6 03 01 4D 8B 0E 4C 8B C3 48 8B D7 48 89 74 24 20 48 8B C8 E8 ? ? ? ? 48 8B 4B 18 48 85 C9 74 05 E8 ? ? ? ? 48 8B 4B 08 48 85 C9 74 05 E8 ? ? ? ? 48 8B 5C 24 40 48 8B 74 24 48 48 8B 7C 24 50 48 83 C4 30 41 5E C3 CC A8 44",
		};
		const char* ContextDirectorSitePatterns[] = {
			"E8 ? ? ? ? 48 85 C0 74 12 8B 88 E8 0D 00 00",
			"E8 ? ? ? ? 48 85 C0 0F 84 ? ? ? ? 48 8B D7 48 8B C8 E8 ? ? ? ? 84 C0",
			"E8 ? ? ? ? 48 8B B7 60 03 00 00 4C 8B F0 48 85 F6",
			"E8 ? ? ? ? 48 8B F8 48 85 C0 74 45 48 8B 53 08",
			"E8 ? ? ? ? 48 8B F0 48 85 C0 0F 84 ? ? ? ? 48 8B 53 08",
			"E8 ? ? ? ? 48 85 C0 74 11 F6 80 80 0C 00 00 02",
			"E8 ? ? ? ? 48 85 C0 74 08 48 8B C8 E8 ? ? ? ? C6 86 3C 08 00 00 00",
		};

		template <int N>
		int FindSites(const char* What, const char* (&Patterns)[N], uint64_t (&Out)[N])
		{
			int Found = 0;
			for (int i = 0; i < N; ++i)
			{
				Out[i] = Memcury::Scanner::FindPattern(Patterns[i], false).Get();
				Found += Out[i] ? 1 : 0;
			}
			LOG_INFO(LogDev, "ZoneFinder: {} {} of {} call sites found", What, Found, N);
			return N;
		}
	}

	int GoalManagerSites(const uint64_t*& Out)
	{
		static uint64_t Sites[7] = {};
		static int N = FindSites("goal manager", GoalManagerSitePatterns, Sites);
		Out = Sites;
		return N;
	}

	int ContextGoalManagerSites(const uint64_t*& Out)
	{
		static uint64_t Sites[7] = {};
		static int N = FindSites("context goal manager", ContextGoalManagerSitePatterns, Sites);
		Out = Sites;
		return N;
	}

	int ContextDirectorSites(const uint64_t*& Out)
	{
		static uint64_t Sites[7] = {};
		static int N = FindSites("context director", ContextDirectorSitePatterns, Sites);
		Out = Sites;
		return N;
	}

	uint64_t AIManagerLookupStub()
	{
		// the first goal manager site calls it
		static auto A = CallTarget("AIManagerLookupStub", Find("AIManagerLookupStub call", GoalManagerSitePatterns[0]));
		return A;
	}

	// ---- replication graph: the policy lookup's caller passes the graph's map with lea rcx, [rbx+map]
	namespace { uint64_t PolicyCaller() { static auto A = Find("ClassRepNodePolicies caller", "48 8D 8B ? ? ? ? 49 8B D2 E8 ? ? ? ?"); return A; } }
	uint64_t ClassRepNodePolicyLookup() { static auto A = CallTarget("ClassRepNodePolicyLookup", PolicyCaller() ? PolicyCaller() + 10 : 0); return A; }
	int ClassRepNodePoliciesOffset() { static int A = ReadDisplacement("ClassRepNodePolicies offset", PolicyCaller(), 3); return A; }

	// ---- curve warning verbosity: cmp byte ptr [rip+verbosity], 3 (ELogVerbosity::Warning) in FCurveTableRowHandle::Eval
	uint8_t* CurveTableWarningVerbosity()
	{
		static auto A = []() -> uint8_t*
		{
			auto Site = Find("curve table warning check", "80 3D ? ? ? ? 03 72 7C 48 8D 1D ? ? ? ?");
			if (!Site) return nullptr;
			auto Byte = (uint8_t*)Memcury::Scanner(Site).RelativeOffset(2, 1).Get();
			LOG_INFO(LogDev, "ZoneFinder: curve table warning verbosity byte at exe+0x{:x}", Rva((uint64_t)Byte));
			return Byte;
		}();
		return A;
	}

	// ---- navigation
	uint64_t PrepareBoundsAndUnlock()
	{
		// the function that logs "Auto generating navigation bounds: %s" (the same text on Xbox 3.5 and 7.30 and on the PC 7.30 exe), found by its string reference
		static uint64_t A = []() -> uint64_t
		{
			const uint64_t Ref = Memcury::Scanner::FindStringRef(L"Auto generating navigation bounds: %s", false).Get();
			if (!Ref)
			{
				LOG_WARN(LogDev, "ZoneFinder: PrepareBoundsAndUnlock: its log string was not found");
				return 0;
			}

			// the start of the function from the exception table; a cold chunk chains to its parent
			DWORD64 ImageBase = 0;
			auto Entry = RtlLookupFunctionEntry(Ref, &ImageBase, nullptr);

			for (int Hops = 0; Entry && Hops < 8; ++Hops)
			{
				auto Unwind = (const uint8_t*)(ImageBase + Entry->UnwindData);
				if (!(Unwind[0] & (4 << 3))) break; // UNW_FLAG_CHAININFO
				const int Codes = (Unwind[2] + 1) & ~1;
				Entry = (PRUNTIME_FUNCTION)(Unwind + 4 + Codes * 2);
			}

			if (!Entry)
			{
				LOG_WARN(LogDev, "ZoneFinder: PrepareBoundsAndUnlock: no exception table entry for exe+0x{:x}", Rva(Ref));
				return 0;
			}

			const uint64_t Start = ImageBase + Entry->BeginAddress;
			LOG_INFO(LogDev, "ZoneFinder: PrepareBoundsAndUnlock at exe+0x{:x} (by its log string at exe+0x{:x})", Rva(Start), Rva(Ref));
			return Start;
		}();
		return A;
	}
	int PrepareBoundsSlot(void** VTable)
	{
		const uint64_t Fn = PrepareBoundsAndUnlock();
		if (!Fn || !VTable) return -1;

		const uint64_t Base = (uint64_t)GetModuleHandleW(0);
		const uint64_t Size = ((PIMAGE_NT_HEADERS)(Base + ((PIMAGE_DOS_HEADER)Base)->e_lfanew))->OptionalHeader.SizeOfImage;

		for (int Slot = 0; Slot < MaxVirtualSlots; ++Slot)
		{
			const uint64_t Entry = (uint64_t)VTable[Slot];
			if (Entry == Fn) return Slot;

			// an override that is only "jmp rel32" to it (Athena's)
			if (Entry >= Base && Entry + 8 < Base + Size && *(const uint8_t*)Entry == 0xE9 && Entry + 5 + *(const int32_t*)(Entry + 1) == Fn)
				return Slot;
		}

		return -1;
	}
	int NavSystemBoundsOffset()
	{
		// the function's first store of the bounds' unique id: mov [reg+disp32], eax
		static int A = []() -> int
		{
			const uint64_t Fn = PrepareBoundsAndUnlock();
			if (!Fn) return -1;

			const uint8_t* Code = (const uint8_t*)Fn;
			for (int i = 0; i < 0x60 - 6; ++i)
			{
				const int Disp = *(const int32_t*)(Code + i + 2);
				if (Code[i] == 0x89 && Code[i + 1] >= 0x80 && Code[i + 1] <= 0x87 && Code[i + 1] != 0x84 && Disp >= 0x100 && Disp <= 0x2000)
					return ReadDisplacement("nav system bounds offset", Fn + i, 2);
			}

			LOG_WARN(LogDev, "ZoneFinder: nav system bounds offset: no store found at the start of PrepareBoundsAndUnlock");
			return -1;
		}();
		return A;
	}

	// ---- STW vtable slots
	namespace
	{
		// the index of Function in the vtable of a default object, or -1
		int SlotOfFunction(const wchar_t* DefaultObject, uint64_t Function, const char* Name)
		{
			if (!Function) return -1;

			auto Object = FindObject(DefaultObject);
			if (!Object || !Object->VFTable) { LOG_WARN(LogDev, "ZoneFinder: {}: its default object (or vtable) was not found", Name); return -1; }

			for (int Slot = 0; Slot < MaxVirtualSlots; ++Slot)
			{
				if ((uint64_t)Object->VFTable[Slot] == Function)
				{
					LOG_INFO(LogDev, "ZoneFinder: {} is vtable slot 0x{:x}", Name, Slot * 8);
					return Slot;
				}
			}

			LOG_WARN(LogDev, "ZoneFinder: {}: exe+0x{:x} is not in its default object's vtable", Name, Rva(Function));
			return -1;
		}

		// the slot of a real function neighbouring a stub, plus an offset (the stub shares one address with many others, so it cannot be matched itself)
		int SlotNextTo(const wchar_t* DefaultObject, uint64_t Anchor, int Delta, const char* Name)
		{
			const int At = SlotOfFunction(DefaultObject, Anchor, Name);
			return At < 0 ? -1 : At + Delta;
		}
	}

	void* VirtualAt(void** VTable, int Slot) { return VTable && Slot >= 0 && Slot < MaxVirtualSlots ? VTable[Slot] : nullptr; }

	int MissionObjectiveStatusChangedSlot()
	{
		static int A = SlotOfFunction(L"/Script/FortniteGame.Default__FortMission", Find("FortMission::OnObjectiveStatusChanged", "48 8B C4 48 81 EC A8 00 00 00 48 89 58 10 48 89 68 F8"), "OnObjectiveStatusChanged");
		return A;
	}

	int MissionManagerStartPlayingSlot()
	{
		static int A = SlotOfFunction(L"/Script/FortniteGame.Default__FortMissionManager", Find("FortMissionManager::StartPlayingMission thunk", "48 8B 02 48 8B CA 48 FF A0 30 06 00 00 CC 1A 59 40"), "FortMissionManager::StartPlayingMission");
		return A;
	}

	int GameStateLoadMissionManagerSlot()
	{
		static int A = SlotOfFunction(L"/Script/FortniteGame.Default__FortGameStateZone", Find("FortGameStateZone::LoadMissionManager", "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 48 83 EC 50 48 8B 01 48 8B F2"), "FortGameStateZone::LoadMissionManager");
		return A;
	}

	int PartyBeaconInitSlot()
	{
		static int A = SlotOfFunction(L"/Script/OnlineSubsystemUtils.Default__PartyBeaconHost", Find("PartyBeaconHost::InitHostBeacon", "48 89 74 24 20 41 54 41 56 41 57 48 83 EC 60 80 3D ? ? ? ? 06"), "PartyBeaconHost::InitHostBeacon");
		return A;
	}

	int LobbyBeaconInitSlot()
	{
		static int A = SlotOfFunction(L"/Script/Lobby.Default__LobbyBeaconHost", Find("LobbyBeaconHost::Init", "40 53 48 83 EC 30 48 89 91 58 03 00 00 48 8B D9"), "LobbyBeaconHost::Init");
		return A;
	}

	int LobbySetupLobbyStateSlot()
	{
		static int A = SlotOfFunction(L"/Script/Lobby.Default__LobbyBeaconHost", Find("LobbyBeaconHost::SetupLobbyState", "48 8B C4 55 48 83 EC 70 48 83 B9 88 03 00 00 00"), "LobbyBeaconHost::SetupLobbyState");
		return A;
	}

	int BeaconRegisterHostSlot()
	{
		static int A = SlotOfFunction(L"/Script/OnlineSubsystemUtils.Default__OnlineBeaconHost", Find("OnlineBeaconHost::RegisterHost", "40 55 56 41 56 48 83 EC 40 4C 8B F2 48 8B E9 48 81 C2 30 03 00 00"), "OnlineBeaconHost::RegisterHost");
		return A;
	}

	// the objective's three virtuals: its default vtable has a real function right before ActivateObjective and right after StartPlayingObjective, and one right before StopObjective
	int ObjectiveActivateSlot()
	{
		static int A = []() -> int
		{
			const int Before = SlotNextTo(L"/Script/FortniteGame.Default__FortObjectiveBase", Find("FortObjective neighbour before Activate", "48 89 5C 24 18 57 48 83 EC 30 80 B9 18 01 00 00 03 48 8B DA"), 1, "AFortObjectiveBase::ActivateObjective");
			const int After = SlotNextTo(L"/Script/FortniteGame.Default__FortObjectiveBase", Find("FortObjective neighbour after StartPlaying", "48 89 5C 24 10 57 48 83 EC 20 48 8B 59 10 48 8D 15 ? ? ? ?"), -2, "AFortObjectiveBase::ActivateObjective (from the next one)");
			if (Before >= 0 && Before == After) return Before;
			LOG_WARN(LogDev, "ZoneFinder: ActivateObjective slot: neighbours disagree ({} / {})", Before, After);
			return -1;
		}();
		return A;
	}

	int ObjectiveStartPlayingSlot() { const int At = ObjectiveActivateSlot(); return At < 0 ? -1 : At + 1; }

	int ObjectiveStopSlot()
	{
		static int A = SlotNextTo(L"/Script/FortniteGame.Default__FortObjectiveBase", Find("FortObjective neighbour before Stop", "80 B9 C0 03 00 00 00 74 0C C6 81 C0 03 00 00 00"), 1, "AFortObjectiveBase::StopObjective");
		return A;
	}

	namespace
	{
		int PropertySlot(uint64_t Function, const char* Name)
		{
			if (!Function) return -1;

			void* Property = FindPropertyStruct("/Script/CoreUObject.Vector", "X", false); // a float property
			void** VTable = Property ? *(void***)Property : nullptr;

			for (int Slot = 0; VTable && Slot < MaxVirtualSlots; ++Slot)
			{
				if ((uint64_t)VTable[Slot] == Function)
				{
					LOG_INFO(LogDev, "ZoneFinder: {} is vtable slot 0x{:x}", Name, Slot * 8);
					return Slot;
				}
			}

			LOG_WARN(LogDev, "ZoneFinder: {}: exe+0x{:x} is not in the float property's vtable", Name, Rva(Function));
			return -1;
		}
	}

	int PropertyExportTextItemSlot()
	{
		static int A = PropertySlot(Find("FloatProperty::ExportTextItem", "48 89 5C 24 08 57 48 83 EC 40 48 8B 84 24 80 00 00 00"), "UProperty::ExportTextItem");
		return A;
	}

	int PropertyImportTextSlot()
	{
		static int A = PropertySlot(Find("FloatProperty::ImportText", "48 89 5C 24 08 48 89 74 24 18 48 89 54 24 10 57 48 83 EC 20 49 8B F0"), "UProperty::ImportText_Internal");
		return A;
	}

	int64_t EnumValue(const char* EnumPath, const char* Member)
	{
		auto Enum = FindObject<UEnum>(EnumPath);
		if (!Enum)
		{
			LOG_WARN(LogDev, "ZoneFinder: enum {} not found", EnumPath);
			return -1;
		}

		auto Names = (TArray<TPair<FName, int64>>*)(__int64(Enum) + sizeof(UField) + sizeof(FString));
		const std::string Wanted = Member, Suffixed = std::string("::") + Member;

		for (int i = 0; i < Names->Num(); ++i)
		{
			auto& Pair = Names->At(i);
			if (!Pair.Key().ComparisonIndex.Value) continue;

			const std::string Name = Pair.Key().ToString();
			if (Name == Wanted || (Name.size() > Suffixed.size() && Name.compare(Name.size() - Suffixed.size(), Suffixed.size(), Suffixed) == 0))
				return Pair.Value();
		}

		LOG_WARN(LogDev, "ZoneFinder: enum {} has no member {}", EnumPath, Member);
		return -1;
	}

	PropertyLayout FindPropertyLayout()
	{
		static PropertyLayout Cached;
		static bool bDone = false;

		if (bDone)
			return Cached;

		void* Flag = FindPropertyStruct("/Script/CoreUObject.Box", "IsValid", false);
		void* Float = FindPropertyStruct("/Script/CoreUObject.Vector", "X", false);
		void* Vector = FindPropertyStruct("/Script/CoreUObject.Box", "Min", false);

		if (!Flag || !Float || !Vector)
			return Cached; // reflection not up yet: ask again later

		bDone = true;
		int Found = 0;

		for (int At = 0x20; At <= 0x80; At += 4)
		{
			auto Fits = [&](void* Property, int Size) { return *(int*)((uint8_t*)Property + At) == 1 && *(int*)((uint8_t*)Property + At + 4) == Size; };

			if (Fits(Flag, 1) && Fits(Float, 4) && Fits(Vector, 12) && !Found++)
			{
				Cached.ArrayDim = At;
				Cached.ElementSize = At + 4;
			}
		}

		if (Found != 1)
		{
			LOG_WARN(LogDev, "ZoneFinder: property layout: {} offsets fit the calibration properties, not using it", Found);
			Cached = PropertyLayout{};
			return Cached;
		}

		LOG_INFO(LogDev, "ZoneFinder: UProperty ArrayDim at +0x{:x}, ElementSize at +0x{:x}", Cached.ArrayDim, Cached.ElementSize);
		return Cached;
	}

	NavBoundsLayout FindNavBoundsLayout()
	{
		static NavBoundsLayout Cached;
		static bool bDone = false;

		const int Copy = NavSystemBoundsOffset();
		const uint64_t Function = PrepareBoundsAndUnlock();

		if (bDone || Copy <= 0 || !Function)
			return Cached;

		bDone = true;

		// from the reflected members: UniqueID (4 bytes), then the FBox, the agent selector and the weak level pointer (index, serial)
		static auto BoxStruct = FindObject<UStruct>("/Script/CoreUObject.Box");
		static auto AgentsStruct = FindObject<UStruct>("/Script/Engine.NavAgentSelector");
		const int Min = FindOffsetStruct("/Script/CoreUObject.Box", "Min", false), Max = FindOffsetStruct("/Script/CoreUObject.Box", "Max", false), Valid = FindOffsetStruct("/Script/CoreUObject.Box", "IsValid", false);

		if (!BoxStruct || !AgentsStruct || Min < 0 || Max < 0 || Valid < 0)
		{
			LOG_WARN(LogDev, "ZoneFinder: nav bounds layout: Box / NavAgentSelector not reflected ({} {} {} {} {})", BoxStruct != nullptr, AgentsStruct != nullptr, Min, Max, Valid);
			return Cached;
		}

		const int AreaBox = 4;
		const int Agents = AreaBox + BoxStruct->GetPropertiesSize();
		const int Level = Agents + AgentsStruct->GetPropertiesSize();
		const int Size = Level + 8;

		// the game's own code: the function copies its argument into the system's copy with 32-bit stores (mov [reg+disp32], eax); the last one ends the struct
		const uint8_t* Code = (const uint8_t*)Function;
		int CodeEnd = 0;

		for (int i = 0; i < 0x120 - 6; ++i)
		{
			const int Disp = *(const int32_t*)(Code + i + 2);
			if (Code[i] == 0x89 && (Code[i + 1] & 0xC0) == 0x80 && (Code[i + 1] & 7) != 4 && Disp >= Copy && Disp < Copy + 0x60)
				CodeEnd = (std::max)(CodeEnd, Disp + 4 - Copy);
		}

		if (CodeEnd != Size)
		{
			LOG_WARN(LogDev, "ZoneFinder: nav bounds layout: reflected size 0x{:x} but the game's function copies 0x{:x}: not using it", Size, CodeEnd);
			return Cached;
		}

		Cached.Size = Size;
		Cached.Min = AreaBox + Min;
		Cached.Max = AreaBox + Max;
		Cached.Valid = AreaBox + Valid;
		Cached.Level = Level;
		LOG_INFO(LogDev, "ZoneFinder: nav bounds layout: size 0x{:x}, min +0x{:x}, max +0x{:x}, valid +0x{:x}, level +0x{:x} (the game's function copies 0x{:x})", Cached.Size, Cached.Min, Cached.Max, Cached.Valid, Cached.Level, CodeEnd);
		return Cached;
	}

	NavLock FindNavLock(void** VTable)
	{
		static NavLock Cached;
		static bool bDone = false;

		if (bDone || !VTable)
			return Cached;

		bDone = true;
		const uint64_t Base = (uint64_t)GetModuleHandleW(0);
		const uint64_t Size = ((PIMAGE_NT_HEADERS)(Base + ((PIMAGE_DOS_HEADER)Base)->e_lfanew))->OptionalHeader.SizeOfImage;
		int Found = 0;

		// the override is a few instructions long and ends in the clear: and byte [rcx+disp32], 0xfb; ret
		for (int Slot = 0; Slot < MaxVirtualSlots; ++Slot)
		{
			const uint64_t Fn = (uint64_t)VTable[Slot];
			if (Fn < Base || Fn + 0x40 >= Base + Size) continue;

			const uint8_t* B = (const uint8_t*)Fn;

			for (int i = 0; i < 0x28; ++i)
			{
				const int Disp = *(const int32_t*)(B + i + 2);
				if (B[i] != 0x80 || B[i + 1] != 0xA1 || B[i + 6] != 0xFB || B[i + 7] != 0xC3 || Disp < 0x100 || Disp > 0x1000) continue;

				LOG_INFO(LogDev, "ZoneFinder: nav lock candidate: vtable slot 0x{:x} exe+0x{:x}, clears a bit at +0x{:x}", Slot * 8, Rva(Fn), Disp);

				if (!Found++)
				{
					Cached.Slot = Slot;
					Cached.FlagsOffset = Disp;
					Cached.KeepMask = B[i + 6];
				}

				break;
			}
		}

		LOG_INFO(LogDev, "ZoneFinder: ReleaseInitialBuildingLock {} ({} candidate(s), vtable slot 0x{:x}, lock flags offset 0x{:x}, keep mask 0x{:x})", Cached.Slot >= 0 ? "found" : "NOT found", Found, Cached.Slot * 8, Cached.FlagsOffset, Cached.KeepMask);
		return Cached;
	}

	// ---- net driver fallbacks
	uint64_t CreateChannelByName() { static auto A = Find("CreateChannelByName", "40 53 55 56 57 41 54 41 57 48 83 EC 68 48 8B 01"); return A; }
	uint64_t SetChannelActor() { static auto A = Find("SetChannelActor", "40 55 53 56 57 41 54 41 56 41 57 48 8D 6C 24 80 48 81 EC 80 01 00 00 45 33 E4"); return A; }
	uint64_t ReplicateActor() { static auto A = Find("ReplicateActor", "48 8B C4 48 89 48 08 55 53 48 8D A8 38 FE FF FF"); return A; }
}
