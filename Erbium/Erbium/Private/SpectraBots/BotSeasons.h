#pragma once
// Which builds run the bot players (tested by Validation/bot-seasons-test.cpp).
namespace BotSeasons {
    // Chapters 3 to 5, the same rule as the backend's builds.cjs: of 19, 23 and 28 only the update that was checked.
    constexpr bool Later(double V) { return V==19.01 || V==23.20 || V==28.30 || (V>=20 && V<23) || (V>=24 && V<28) || (V>=29 && V<33); }
    // Later preview builds use the native bus and wait for a human before filling.
    constexpr bool NativeBus(double V) { return V==15.50 || V==16.50 || V==17.50 || V==18.40 || Later(V); }
    // Chapter 2 seasons whose match flow the server manages itself.
    constexpr bool Managed(double V) { return V==13.40 || V==14.60; }
    // The map keeps the names of places as "???" until the match reveals them through the player's own component.
    constexpr bool RevealsPlaceNames(double V) { return Managed(V) || NativeBus(V); }
    // The client marks every place undiscovered when it builds the map and clears the mark only when it hears about a
    // discovery. It stays silent for an entry that first arrives as "initially discovered", so later builds must not
    // send that flag or the name stays "???" (23.20 client, PoiDiscoverabilityDataEntry replication callback).
    constexpr bool AnnounceDiscovery(double V) { return NativeBus(V); }
    // A gameplay tag is one name: 8 bytes before build 20, 4 bytes from then on.
    constexpr int TagBytes(double V) { return V>=20 ? 4 : 8; }
    // The Season 5 bot behaviour. 13.40 was once left out here, so its matches had no bots at all.
    constexpr bool Modern(double V) { return (V>=6 && V<13) || Managed(V) || NativeBus(V); }
}
