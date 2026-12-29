#pragma once
#include <cctype>
#include <cstddef>
#include <string>
#include <vector>
// Which level, foundation or start point belongs to the start island. No engine objects (Validation/apollo-warmup-test.cpp).
namespace ApolloWarmup {
    inline std::string Plain(const std::string& Value) {
        std::string Out;
        for (unsigned char C : Value) if (std::isalnum(C)) Out += char(std::tolower(C));
        return Out;
    }
    inline bool IsIsland(const std::string& Value, double Version) {
        const std::string Name = Plain(Value);
        auto Has = [&](const char* Part) { return Name.find(Part) != std::string::npos; };
        if (Version == 14.60 && Has("helicarrier")) return true;
        // The Chapter 2 maps call it Apollo_POI_LobbyIsland_a on Lobby_Foundation (seen in the 11.00 and 14.60 landmark lists).
        // 14.60 has two of those (the Helicarrier's and the old island), and its game assigns the start itself: left alone.
        if (Version == 13.40 && (Has("lobbyisland") || Has("lobbyfoundation"))) return true;
        return Has("spawnisland") || Has("warmupisland") || Has("startingisland") || Has("startisland");
    }
    // Chapter 2 Season 3 floods the island: the map's Apollo_WaterSetup takes the water level from the calendar, which a
    // hosted server never loads, so the level stayed -1. With it stayed the start island (Lobby_Foundation off) and the map
    // picture (one per level, chosen when the level reaches the players). 13.40 is the end of the season: level 0.
    // -1: this build has no water levels.
    inline int WaterLevel(double Version) { return Version == 13.40 ? 0 : -1; }
    // Lobby_Foundation has no LevelToStream (its level is in AdditionalWorlds), so its own name is enough.
    inline bool IsCandidate(const std::string& Foundation, const std::string& Level, bool HasLevel, double Version) {
        return IsIsland(Foundation, Version) ? HasLevel || Version == 13.40 : HasLevel && IsIsland(Level, Version);
    }
    // The one foundation to switch on, or -1. Several are only told apart when exactly one carries the island's own level.
    inline int Choose(const std::vector<std::string>& Levels) {
        if (Levels.size() == 1) return 0;
        int Found = -1;
        for (size_t I = 0; I < Levels.size(); ++I) if (Plain(Levels[I]).find("lobbyisland") != std::string::npos) {
            if (Found >= 0) return -1;
            Found = int(I);
        }
        return Found;
    }
    // 3 the start itself is named after the island, 2 it lies in the island's level, 1 (13.40) it is one of the game's warmup starts.
    inline int Rank(bool Named, bool InsideIsland, bool WarmupClass, double Version) {
        return Named ? 3 : InsideIsland ? 2 : WarmupClass && Version == 13.40 ? 1 : 0;
    }
}
