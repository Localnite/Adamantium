#pragma once

// Default names for spawned bots. The list is shuffled on init so a fresh server
// does not give bot #0 the same name every time (gui.h reads it for the name box).

#include <algorithm>
#include <ctime>
#include <random>
#include <string>
#include <vector>

#include "discord.h"
#include "log.h"

inline std::vector<FString> PlayerBotNames;

static inline void InitBotNames()
{
    static const wchar_t* Names[] = {
        L"qwertyouriop", L"willdey", L"Soggs", L"vxzty", L"Milxnor", L"max",
        L"Callum", L"Samicc", L"AidasP", L"danii", L"sizzy", L"penguin",
        L"Jagger", L"Jacobb", L"Zulu", L"kemo", L"Ender", L"karma",
        L"Samuel", L"Kyiro", L"Ahava", L"Spooky", L"Akos", L"ridecly",
        L"cardurr", L"android", L"Sync", L"GD", L"Jeremy", L"TeoVR",
        L"CuteLess", L"Trash Bot", L"Lawin", L"Adam", L"Ruby", L"Rythm",
        L"Fexor", L"Windermed", L"BIGGINS", L"Charles", L"Custox", L"Kaede",
        L"lintu", L"Baby", L"Mineluke", L"wiktorwiktor12", L"solo", L"HxD",
        L"Noggo", L"weyn", L"ralz", L"farex", L"Nam", L"AllyJax",
        L"secret_pommes", L"Twin1", L"Marvelco"
    };

    PlayerBotNames.clear();
    PlayerBotNames.reserve(sizeof(Names) / sizeof(Names[0]));

    for (const wchar_t* Name : Names)
        PlayerBotNames.emplace_back(Name);

    std::shuffle(PlayerBotNames.begin(), PlayerBotNames.end(), std::default_random_engine((unsigned int)time(0)));
}
