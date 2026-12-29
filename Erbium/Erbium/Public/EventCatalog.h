#pragma once
// Live events by build: the update they were shown in, the playlist they ran in and its code name. Dates:
// fortnite.weirdgloop.org/w/Live_Events. The launcher's list (MultiplayerView.xaml.cs) must hold the same builds.
#include <algorithm>
#include <cctype>
#include <string>
#include <vector>
namespace EventCatalog {
struct Entry {double Version;const char* Title;const char* Playlist;}; // Playlist: exact name, or the start of it
inline const std::vector<Entry>& All(){
    static const std::vector<Entry> List={
        {4.5,"Rocket Launch",""},{5.30,"Cube",""},{6.21,"Butterfly",""},{7.10,"New Year",""},{7.20,"Ice Storm",""},{7.30,"Marshmello",""},
        {8.51,"Unvaulting",""},{9.40,"Final Showdown",""},{9.41,"Final Showdown",""},{10.40,"The End",""},{11.31,"New Year",""},
        {12.41,"Astronomical","Playlist_Music_High"},{12.61,"The Device","Playlist_Fritter_High"},{14.60,"Devourer of Worlds","Playlist_Junior_32"},
        {15.10,"New Year",""},{17.30,"Rift Tour","Playlist_Buffet"},{17.50,"Operation: Sky Fire","Playlist_Kiwi"},{18.40,"The End","Playlist_Guava"},
        {19.01,"New Year",""},{20.40,"Collision","Playlist_Armadillo"},{22.40,"Fracture","Playlist_Radish"},{27.11,"The Big Bang","Playlist_Durian"},
        {32.11,"Remix: The Finale",""}};
    return List;
}
inline const Entry* Find(double Version){for(auto& E:All())if(E.Version==Version)return &E;return nullptr;}
// The event's own playlist among the build's: the exact name, else the shortest that starts with it. Test copies are left out.
inline std::string Pick(const std::vector<std::string>& Names,const std::string& Wanted){
    auto Low=[](std::string S){for(auto& C:S)C=char(std::tolower((unsigned char)C));return S;};
    const auto Want=Low(Wanted);std::string Best;if(Want.empty())return Best;
    for(auto& Name:Names){const auto N=Low(Name);if(N==Want)return Name;
        if(N.rfind(Want,0)==0 && N.find("test")==std::string::npos && (Best.empty() || Name.size()<Best.size()))Best=Name;}
    return Best;
}
}
