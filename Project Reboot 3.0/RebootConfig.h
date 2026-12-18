#pragma once

// reboot.ini: the settings of our additions to Reboot (the bots and Save the World), kept out of the code so each can be switched off.
//
// The file lives next to the game exe (FortniteGame/Binaries/Win64/reboot.ini, where reboot.log is too). -REBOOT_INI=<path> names another one. When it does not exist yet it is
// written with the defaults below, so there is something to edit. A command line flag of the same setting (-BOT_COUNT=5 ...) wins over the file.
// Read once, when the DLL starts.
//
// Servers that run the same build share one reboot.ini, so every setting can also be given on the command line of the server that needs it differently:
//   -reboot.<Section>.<Key>=<value>      e.g.  -reboot.Bots.Enabled=false  -reboot.SaveTheWorld.Map=Zone_Onboarding_FarmsteadFort  -reboot.Bots.Playlist="a b"
// (case does not matter; a value with spaces goes in quotes). These win over the file and over the older -BOT_* flags' defaults from the file.

#include <Windows.h>
#include <shellapi.h>
#include <string>
#include <vector>
#include <fstream>
#include <cwctype>
#include <cstdlib>
#include <algorithm>

namespace RebootConfig
{
	struct Bots
	{
		bool bEnabled = true;       // master switch: false = no bot is spawned, filled or ticked
		int Count = 1;              // bots added at match start when nobody asks for more (the "Amount of bots to spawn" field of the window)
		int Fill = -1;              // add bots just before the bus up to this many players in all (like a real match), -1 = off
		float SpawnBudgetMs = 0.0f; // time a server frame may spend spawning bots (at least one a frame), 0 = all in one frame (spreading them breaks the names on clients)
		float Skill = -1.0f;        // aim skill of every bot, -1 = each bot rolls its own
		bool bTest = false;         // bots-only match: the bus starts on its own
		float BusDelay = 20.0f;     // test: seconds between the bots appearing and the bus
		float MaxSeconds = 900.0f;  // test: it ends after this long
		bool bExit = false;         // test: close the server when it ends
		bool bWatch = false;        // watch mode: bots leave human players alone (autoimprove/watch.sh), so the person can walk among them and watch
		bool bNavBuild = false;     // explore the navigation map, save it and close
		bool bStopControllerTick = true; // a bot's player controller does not tick: the engine would run its whole player-input evaluation for every bot every frame (about a fifth of a 99-bot server's CPU, measured with a code sampler on 2026-12-18) and the bots never use it
		bool bNavMesh = true;       // the engine navigation mesh next to the bots' own grid; building it freezes the server for a few seconds once
		std::string Playlist;       // playlist to play, empty = the default
		std::string NameMode = "csv";        // where bot names come from: csv = the NameFile below, autogen = made up from two word lists (Shadow Wolf42)
		std::string NameFile = "bot_names.csv"; // the csv names: one per line, first column, # starts a comment; a relative path is next to reboot.ini

		// Overnight-search knobs (defaults are the shipped values; -reboot.Bots.<Key>=<value> overrides each).
		float FleeRatio = 0.18f;      // human flee ratio (survival / aggression)
		float HurtRatio = 0.5f;       // badly-hurt flee ratio
		float PreferredGain = 0.35f;  // how strongly combat biases pull the preferred range
		float PushGain = 0.6f;        // ramp-push odds multiplier from PushBias
		float BuildGain = 0.7f;       // build-under-fire odds multiplier from BuildBias
		float ModelGain = 0.12f;      // per-step increase of the modelled enemy aggression
		float AmbushBase = 0.55f;     // aggression under which a bot holds a sightline/ambushes
		float ChestDist = 170.0f;     // max distance to open a chest without a visibility trace
		float PieceGap = 0.35f;       // seconds between placed building pieces
		float StuckAccum = 0.6f;      // no-progress seconds before a blocked event
	};

	struct SaveTheWorld
	{
		bool bEnabled = true;       // false = Reboot ignores the Zone (STW) game mode completely
		std::string Map;            // Zone map the server opens at start instead of the Battle Royale island, e.g. Zone_Onboarding_FarmsteadFort (empty = Athena_Terrain)
		std::string GameMode = "/Game/Blueprints/GameModeZone.GameModeZone_C";
		std::string Options;        // more URL options for that map, without the leading ?, e.g. worldId=...?theaterId=...
		std::string ZoneTheme;      // the zone theme class put into the new world record, e.g. /Game/World/ZoneThemes/Outposts/BP_ZT_TheOutpost_PvE_01.BP_ZT_TheOutpost_PvE_01_C (not a URL option: zoneThemeClass in the URL makes the Zone ask the backend for the theater, a request this server has no permission to send)
		std::string Mission;        // the primary FortMissionInfo the Zone loads, e.g. /Game/Missions/Primary/Outpost/MissionInfo_Outpost_PvE_01.MissionInfo_Outpost_PvE_01 (empty = the tutorial's on the tutorial map, none elsewhere)
		int ListenDelayFrames = 150; // frames after a Zone map is up before the server starts listening
		int TravelDelayFrames = 400; // frames after the island is up before the server travels to Map
		bool bMcp = true;           // fetch the players' profiles from the backend as dedicated server commands (needed for STW)
		bool bHuskFallback = true;  // when the game's own encounter spawns no husk after the husk objective starts, place the tutorial husks by hand
		int HuskFallbackSeconds = 20; // how long to wait for the game's own husks before the fallback spawn
		std::string Replication = "graph"; // how the Zone world replicates: graph = the replication graph is switched on and Reboot drives it, native = the game's own setting and the engine replicates (Reboot does not), reboot = Reboot's own port of ServerReplicateActors without the graph
		bool bMatchmaking = true;   // open the party reservation beacon and register this Zone server with the backend, so the game's own matchmaking finds it (ZoneMatchmaking.cpp)
		int GamePort = 7777;        // the port the Zone world listens on, as told to the backend (players connect to it after the reservation)
		int BeaconPort = 15000;     // the party reservation beacon (the client reserves here before it connects)
		int MaxPlayers = 4;         // one party per mission
		std::string Backend = "http://127.0.0.1:5000"; // the backend this server registers with (LawinServerV2)
	};

	struct Config
	{
		std::wstring Path;
		bool bLoaded = false;
		Bots Bots;
		SaveTheWorld Stw;
	};

	inline const char* DefaultText()
	{
		return
			"; Settings of the additions to Project Reboot (bots, Save the World). Read when the DLL starts.\r\n"
			"; A command line flag of the same name (-BOT_COUNT=5, -BOT_TEST ...) overrides the file.\r\n"
			"\r\n"
			"[Bots]\r\n"
			"; false = no bots at all (none spawned, none filled, none ticked)\r\n"
			"Enabled=true\r\n"
			"; time a server frame may spend spawning bots (ms, at least one bot a frame), 0 = all in one frame. Above 0 clients show one name for every bot\r\n"
			"SpawnBudgetMs=0\r\n"
			"; false = no engine navigation mesh: no one-off freeze of some seconds after the bots appear, routes come from the bots' own grid only\r\n"
			"NavMesh=true\r\n"
			"; bots added at match start (the 'Amount of bots to spawn' field of the window)\r\n"
			"Count=1\r\n"
			"; fill the match with bots just before the bus up to this many players in all, -1 = off\r\n"
			"Fill=-1\r\n"
			"; aim skill of every bot, -1 = every bot rolls its own\r\n"
			"Skill=-1\r\n"
			"; bots-only test match: the bus leaves on its own\r\n"
			"Test=false\r\n"
			"BusDelay=20\r\n"
			"MaxSeconds=900\r\n"
			"Exit=false\r\n"
			"NavBuild=false\r\n"
			"; true = a bot's player controller does not tick (saves a fifth of the server's CPU with 99 bots); false = it ticks like a player's\r\n"
			"StopControllerTick=true\r\n"
			"; playlist to play, empty = the default\r\n"
			"Playlist=\r\n"
			"; where bot names come from: csv = the NameFile (one name per line), autogen = made-up names\r\n"
			"NameMode=csv\r\n"
			"; the csv names file, a relative path is next to reboot.ini\r\n"
			"NameFile=bot_names.csv\r\n"
			"\r\n"
			"[SaveTheWorld]\r\n"
			"; false = Reboot leaves the Zone (Save the World) game mode alone\r\n"
			"Enabled=true\r\n"
			"; Zone map to open at start instead of Athena_Terrain, e.g. Zone_Onboarding_FarmsteadFort. Empty = Battle Royale.\r\n"
			"Map=\r\n"
			"GameMode=/Game/Blueprints/GameModeZone.GameModeZone_C\r\n"
			"; more URL options for the map, without the leading ?  (worldId=...?theaterId=...?theaterMissionId=...?zoneThemeClass=...)\r\n"
			"Options=\r\n"
			"; the primary mission (FortMissionInfo path) the Zone loads; empty = the tutorial's on the tutorial map\r\n"
			"Mission=\r\n"
			"; the zone theme class (BP_ZT_..._C path) put into the new world record; it brings the mission's player spawn pad\r\n"
			"ZoneTheme=\r\n"
			"; frames after the Zone map is up before the server listens\r\n"
			"ListenDelayFrames=150\r\n"
			"; frames after the island is up before the server travels to Map\r\n"
			"TravelDelayFrames=400\r\n"
			"; fetch the players' profiles from the backend as dedicated server commands\r\n"
			"Mcp=true\r\n"
			"; open the party reservation beacon and register with the backend, so the game's matchmaking finds this Zone server\r\n"
			"Matchmaking=true\r\n"
			"GamePort=7777\r\n"
			"BeaconPort=15000\r\n"
			"MaxPlayers=4\r\n"
			"Backend=http://127.0.0.1:5000\r\n";
	}

	inline std::wstring Widen(const std::string& In) { return std::wstring(In.begin(), In.end()); }

	inline std::string Narrow(const std::wstring& In)
	{
		std::string Out;
		for (auto Letter : In) Out += (char)Letter;
		return Out;
	}

	// the arguments, split once the way Windows does it (quotes handled), kept until exit
	inline const std::vector<std::wstring>& CommandLineArgs()
	{
		static const std::vector<std::wstring> Args = []
		{
			int Count = 0;
			wchar_t** Raw = CommandLineToArgvW(GetCommandLineW(), &Count);
			std::vector<std::wstring> Out;
			for (int i = 1; i < Count; ++i) Out.emplace_back(Raw[i]);
			LocalFree(Raw);
			return Out;
		}();

		return Args;
	}

	// the value of a "-name=value" argument, ignoring case; nullptr if it is not there
	inline const wchar_t* CommandArg(const std::wstring& Prefix)
	{
		for (const auto& Arg : CommandLineArgs())
			if (_wcsnicmp(Arg.c_str(), Prefix.c_str(), Prefix.size()) == 0)
				return Arg.c_str() + Prefix.size();

		return nullptr;
	}

	// true if "-name" is there on its own, ignoring case
	inline bool HasFlag(const wchar_t* Name)
	{
		for (const auto& Arg : CommandLineArgs())
			if (_wcsicmp(Arg.c_str(), Name) == 0)
				return true;

		return false;
	}

	inline Config Load()
	{
		Config Out;

		wchar_t Module[MAX_PATH] = {};
		GetModuleFileNameW(nullptr, Module, MAX_PATH);
		std::wstring Dir = Module;
		Dir = Dir.substr(0, Dir.find_last_of(L"\\/") + 1);
		Out.Path = Dir + L"reboot.ini";

		// -REBOOT_INI=<path>
		if (const wchar_t* Path = CommandArg(L"-reboot_ini=")) Out.Path = Path;

		if (GetFileAttributesW(Out.Path.c_str()) == INVALID_FILE_ATTRIBUTES)
		{
			std::ofstream File(Out.Path, std::ios::binary);
			if (File) File << DefaultText();
		}

		auto Text = [&](const wchar_t* Section, const wchar_t* Key, const std::string& Default) -> std::string
		{
			// -reboot.<section>.<key>=value on the command line
			if (const wchar_t* Value = CommandArg(std::wstring(L"-reboot.") + Section + L"." + Key + L"="))
				return Narrow(Value);

			wchar_t Buffer[1024] = {};
			GetPrivateProfileStringW(Section, Key, Widen(Default).c_str(), Buffer, 1024, Out.Path.c_str());

			std::wstring Value = Buffer;
			// trailing "; comment" and spaces
			if (const size_t Semi = Value.find(L" ;"); Semi != std::wstring::npos) Value = Value.substr(0, Semi);
			while (!Value.empty() && iswspace(Value.back())) Value.pop_back();

			return Narrow(Value);
		};
		auto Number = [&](const wchar_t* Section, const wchar_t* Key, double Default) -> double
		{
			const auto Raw = Text(Section, Key, "");
			if (Raw.empty()) return Default;
			char* EndPtr = nullptr;
			const double Parsed = strtod(Raw.c_str(), &EndPtr);
			return EndPtr != Raw.c_str() ? Parsed : Default;
		};
		auto Flag = [&](const wchar_t* Section, const wchar_t* Key, bool Default) -> bool
		{
			auto Raw = Text(Section, Key, "");
			if (Raw.empty()) return Default;
			for (auto& Letter : Raw) Letter = (char)tolower(Letter);
			return Raw == "1" || Raw == "true" || Raw == "yes" || Raw == "on";
		};

		Out.Bots.bEnabled = Flag(L"Bots", L"Enabled", Out.Bots.bEnabled);
		Out.Bots.Count = (int)Number(L"Bots", L"Count", Out.Bots.Count);
		Out.Bots.Fill = (int)Number(L"Bots", L"Fill", Out.Bots.Fill);
		Out.Bots.Skill = (float)Number(L"Bots", L"Skill", Out.Bots.Skill);
		Out.Bots.bTest = Flag(L"Bots", L"Test", Out.Bots.bTest);
		Out.Bots.BusDelay = (float)Number(L"Bots", L"BusDelay", Out.Bots.BusDelay);
		Out.Bots.MaxSeconds = (float)Number(L"Bots", L"MaxSeconds", Out.Bots.MaxSeconds);
		Out.Bots.bExit = Flag(L"Bots", L"Exit", Out.Bots.bExit);
		Out.Bots.SpawnBudgetMs = (float)Number(L"Bots", L"SpawnBudgetMs", Out.Bots.SpawnBudgetMs);
		Out.Bots.bWatch = Flag(L"Bots", L"Watch", Out.Bots.bWatch);
		Out.Bots.bNavBuild = Flag(L"Bots", L"NavBuild", Out.Bots.bNavBuild);
		Out.Bots.bStopControllerTick = Flag(L"Bots", L"StopControllerTick", Out.Bots.bStopControllerTick);
		Out.Bots.bNavMesh = Flag(L"Bots", L"NavMesh", Out.Bots.bNavMesh);
		Out.Bots.Playlist = Text(L"Bots", L"Playlist", "");
		Out.Bots.NameMode = Text(L"Bots", L"NameMode", "csv");
		Out.Bots.NameFile = Text(L"Bots", L"NameFile", "bot_names.csv");
		Out.Bots.FleeRatio = (float)Number(L"Bots", L"FleeRatio", Out.Bots.FleeRatio);
		Out.Bots.HurtRatio = (float)Number(L"Bots", L"HurtRatio", Out.Bots.HurtRatio);
		Out.Bots.PreferredGain = (float)Number(L"Bots", L"PreferredGain", Out.Bots.PreferredGain);
		Out.Bots.PushGain = (float)Number(L"Bots", L"PushGain", Out.Bots.PushGain);
		Out.Bots.BuildGain = (float)Number(L"Bots", L"BuildGain", Out.Bots.BuildGain);
		Out.Bots.ModelGain = (float)Number(L"Bots", L"ModelGain", Out.Bots.ModelGain);
		Out.Bots.AmbushBase = (float)Number(L"Bots", L"AmbushBase", Out.Bots.AmbushBase);
		Out.Bots.ChestDist = (float)Number(L"Bots", L"ChestDist", Out.Bots.ChestDist);
		Out.Bots.PieceGap = (float)Number(L"Bots", L"PieceGap", Out.Bots.PieceGap);
		Out.Bots.StuckAccum = (float)Number(L"Bots", L"StuckAccum", Out.Bots.StuckAccum);

		Out.Stw.bEnabled = Flag(L"SaveTheWorld", L"Enabled", Out.Stw.bEnabled);
		Out.Stw.Map = Text(L"SaveTheWorld", L"Map", "");
		Out.Stw.GameMode = Text(L"SaveTheWorld", L"GameMode", Out.Stw.GameMode);
		Out.Stw.Options = Text(L"SaveTheWorld", L"Options", "");
		Out.Stw.Mission = Text(L"SaveTheWorld", L"Mission", "");
		Out.Stw.ZoneTheme = Text(L"SaveTheWorld", L"ZoneTheme", "");
		Out.Stw.ListenDelayFrames = (std::max)(1, (int)Number(L"SaveTheWorld", L"ListenDelayFrames", Out.Stw.ListenDelayFrames));
		Out.Stw.TravelDelayFrames = (std::max)(1, (int)Number(L"SaveTheWorld", L"TravelDelayFrames", Out.Stw.TravelDelayFrames));
		Out.Stw.bMcp = Flag(L"SaveTheWorld", L"Mcp", Out.Stw.bMcp);
		Out.Stw.bHuskFallback = Flag(L"SaveTheWorld", L"HuskFallback", Out.Stw.bHuskFallback);
		Out.Stw.HuskFallbackSeconds = (std::max)(1, (int)Number(L"SaveTheWorld", L"HuskFallbackSeconds", Out.Stw.HuskFallbackSeconds));
		Out.Stw.Replication = Text(L"SaveTheWorld", L"Replication", Out.Stw.Replication);
		for (auto& Letter : Out.Stw.Replication) Letter = (char)tolower(Letter);
		Out.Stw.bMatchmaking = Flag(L"SaveTheWorld", L"Matchmaking", Out.Stw.bMatchmaking);
		Out.Stw.GamePort = (int)Number(L"SaveTheWorld", L"GamePort", Out.Stw.GamePort);
		Out.Stw.BeaconPort = (int)Number(L"SaveTheWorld", L"BeaconPort", Out.Stw.BeaconPort);
		Out.Stw.MaxPlayers = (std::max)(1, (int)Number(L"SaveTheWorld", L"MaxPlayers", Out.Stw.MaxPlayers));
		Out.Stw.Backend = Text(L"SaveTheWorld", L"Backend", Out.Stw.Backend);

		Out.bLoaded = true;
		return Out;
	}

	inline const Config& Get()
	{
		static const Config Cached = Load();
		return Cached;
	}
}
