#pragma once
// Rules of the large-team limited modes (50v50, Teams of 20, Teams of 33, Team Rumble, ...). No engine types: tested in
// Validation/large-teams-test.cpp.
#include <algorithm>
#include <map>
#include <string>
namespace LargeTeams {
constexpr int FirstTeam=3;
// Builds before 3.5 have no large-team flag in their playlists.
inline bool ByName(const std::wstring& Playlist){return Playlist.find(L"Playlist_50v50")!=std::wstring::npos;}
struct Sizes {int Teams=2;int PerTeam=50;};
inline Sizes Read(int MaxPlayers,int MaxTeams,int MaxPerTeam){
    Sizes R;if(MaxPlayers<2 || MaxPlayers>255)MaxPlayers=100;
    if(MaxTeams>=2 && MaxTeams<=16)R.Teams=MaxTeams;
    else if(MaxPerTeam>=2 && MaxPerTeam<=MaxPlayers/2)R.Teams=(std::min)(16,(MaxPlayers+MaxPerTeam-1)/MaxPerTeam);
    R.PerTeam=(MaxPlayers+R.Teams-1)/R.Teams;
    return R;
}
// Players stay together; bots even the teams out.
inline int Pick(std::map<int,int>& Members,int& HumanTeam,const Sizes& Of,bool IsBot){
    int Team=0;
    if(!IsBot && HumanTeam && Members[HumanTeam]<Of.PerTeam)Team=HumanTeam;
    else for(int T=FirstTeam;T<FirstTeam+Of.Teams;++T)if(!Team || Members[T]<Members[Team])Team=T;
    ++Members[Team];if(!IsBot && !HumanTeam)HumanTeam=Team;
    return Team;
}
// The squad list shows four names, so a team is split into squads of four. Nth: how many of the team came before.
inline int Squad(int Team,int Nth,const Sizes& Of){return FirstTeam+(Team-FirstTeam)*((Of.PerTeam+3)/4)+Nth/4;}
// Slot of a team in the "players left per team" row. In 50v50 the game reads it last team first (seen on 4.5).
inline int HudSlot(int Team,const Sizes& Of){return Of.Teams-1-(Team-FirstTeam);}
// Team Rumble: the first team to this many eliminations wins, unless the build has its own number.
inline int EliminationGoal(const std::wstring& Playlist,int Own){
    if(Playlist.find(L"Playlist_Respawn_2")==std::wstring::npos)return 0;
    return Own>0 && Own<1000?Own:100;
}
}
