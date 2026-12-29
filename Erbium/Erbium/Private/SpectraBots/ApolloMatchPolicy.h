#pragma once
#include <string_view>
#include <cstdint>
#include <cstring>
// Rules of the Chapter 2 squad match that need no engine objects (tested by Validation/apollo-match-test.cpp).
namespace ApolloMatch {
    // FortTeamPrivateInfo.RepData: the numbers behind the squad list's bars. Every player owns one run of entries:
    // kind 0 carries the player's ID, then kind 1 health, 2 max health, 3 shield, 4 max shield (some seasons add 5 and 6)
    // without an ID. The kind is a byte the game does not reflect; it follows the 40-byte ID. Decoded from the entries
    // the game itself writes for real players.
    struct TeamLayout { int Size=0, Value=0, Id=0, Kind=0; };
    inline bool KnownLayout(const TeamLayout& L) {
        return L.Size>0 && L.Size<=256 && L.Value>=12 && L.Id>=L.Value+4 && (L.Kind==L.Id+40 || L.Kind==L.Id+48) && L.Kind<L.Size;
    }
    inline const void* TeamKey(const uint8_t* Item,const TeamLayout& L) {
        const void* Key;std::memcpy(&Key,Item+L.Id+8,sizeof(Key));return Key;
    }
    // Entries in the run that starts at Index, or 0 when it is not a complete run.
    inline int TeamRun(const uint8_t* Items,int Count,int Index,const TeamLayout& L) {
        if(!Items || Index<0 || Index>=Count || !KnownLayout(L))return 0;
        auto At=[&](int I){return Items+size_t(I)*L.Size;};
        if(At(Index)[L.Kind]!=0 || !TeamKey(At(Index),L))return 0;
        int Length=1;
        while(Index+Length<Count && Length<16 && At(Index+Length)[L.Kind]==Length && !TeamKey(At(Index+Length),L))++Length;
        return Length>=5?Length:0;
    }
    inline int FindTeamRun(const uint8_t* Items,int Count,const void* Key,const TeamLayout& L) {
        if(!Key)return -1;
        for(int I=0;I<Count;++I)if(TeamRun(Items,Count,I,L) && TeamKey(Items+size_t(I)*L.Size,L)==Key)return I;
        return -1;
    }
    // The first complete run, the pattern for a player who has none. Every entry has to belong to a run of that length.
    inline int TeamTemplate(const uint8_t* Items,int Count,const TeamLayout& L) {
        const int Length=TeamRun(Items,Count,0,L);
        if(!Length || Count%Length)return 0;
        for(int I=0;I<Count;I+=Length)if(TeamRun(Items,Count,I,L)!=Length)return 0;
        return Length;
    }
    inline float TeamValue(int Kind,bool Alive,float Health,float Shield) {
        auto Bar=[&](float V){return !Alive || !(V>0)?0.f:V;};
        return Kind==1?Bar(Health):Kind==3?Bar(Shield):Kind==2 || Kind==4?100.f:0.f;
    }

    // A knocked player's item goes out of sight and comes back with the revive. 1 hide, -1 show again, 0 nothing.
    inline int HolsterStep(bool Alive,bool Knocked,bool Hidden) {
        return !Alive?0:Knocked && !Hidden?1:!Knocked && Hidden?-1:0;
    }

    // Robots, henchmen and bosses are not participants of the match, on whatever side they stand.
    inline bool Participant(bool Eliminated,bool Npc) { return !Eliminated && !Npc; }

    // "Squads left" on the map: every side that still has somebody in the match counts once.
    template<class Teams> inline int SidesLeft(const Teams& T) {
        int Count=0;
        for(auto I=T.begin();I!=T.end();++I){bool Seen=*I<0;for(auto J=T.begin();J!=I && !Seen;++J)Seen=*J==*I;Count+=!Seen;}
        return Count;
    }

    // Reboot vans came with 8.30. Before that, and in solo, an elimination is final.
    // The server knocks a player down itself before a lethal bot hit and times the revive. Left to the game (12.41, 13.40,
    // 19.01, 23.20), the kill ended without a knock while the server waited for one: no elimination, no reboot card.
    inline bool KnocksFirst(float Version) { return Version>=3.5f && Version<29.f; }
    // The same for bots, from Chapter 2 on. Before that the native kill leaves them crawling by itself.
    inline bool BotKnocksFirst(float Version) { return Version>=11.f && KnocksFirst(Version); }
    // The bar of a knocked player while a teammate revives them: the game's own bleeding (a point or two at a time) is
    // put back, a hit counts. Never so low that the next bleeding step kills before it can be put back.
    inline float HeldWhileRevived(float Held,float Now) {
        if(Now<=0)return Now;
        if(Now<Held && Held-Now>5.f)return Now;
        const float Best=Now>Held?Now:Held;return Best<5.f?5.f:Best;
    }
    inline bool WideVectors(float Version) { return Version>=20.f; }
    // A bot about to revive stands on the teammate's building tile, so walls can close around both; it never waits long.
    inline bool StepOntoTile(bool OutsideTile,float Progress,float Stall) { return OutsideTile && Progress<=0.f && Stall<2.5f; }
    inline bool CardSeason(float Version) { return Version>8.29f; }
    // The game state's own "who is in which team" list, one row per team, each row with its used/free bit. It has no name,
    // but its shape is known: teams, squads and two maps follow each other (17.50, 19.01, 23.20), before GameMemberInfoArray.
    struct TeamRow { void* Data; int Num, Max; };
    struct TeamTable {
        TeamRow* Data; int Num, Max;
        unsigned Used[4]; unsigned* More; int Bits, MaxBits;
        int FirstFree, NumFree;
        bool Fits() const {
            return Num>=0 && Num<=1024 && Max>=Num && Max<=4096 && Bits==Num && MaxBits>=128 && MaxBits>=Bits && MaxBits<=4096 &&
                NumFree>=0 && NumFree<=Num && FirstFree>=-1 && FirstFree<=1024 && (Data!=nullptr || Num==0);
        }
    };
    static_assert(sizeof(TeamTable)==0x38,"the game's layout");
    // Machine code of "return Owner ? Owner->Same() : nullptr": loads Owner first and jumps or calls through its own slot.
    inline bool AsksOwnerThroughSlot(const unsigned char* Code,int Length,unsigned Owner,unsigned Slot) {
        auto Value=[&](int At) { return unsigned(Code[At])|unsigned(Code[At+1])<<8|unsigned(Code[At+2])<<16|unsigned(Code[At+3])<<24; };
        int At=Code[0]==0x48 && Code[1]==0x83 && Code[2]==0xEC ? 4 : 0; // sub rsp first
        if (Length<At+16 || Code[At]!=0x48 || Code[At+1]!=0x8B || Code[At+2]!=0x89 || Value(At+3)!=Owner) return false;
        for (At+=7; At+6<=Length; ++At) if (Code[At]==0xFF && (Code[At+1]==0xA0 || Code[At+1]==0x90)) return Value(At+2)==Slot;
        return false;
    }
    // Offset of the team table in the game state, or 0 when nothing before Roster has the shape.
    inline unsigned FindTeamTable(const unsigned char* GameState,unsigned Roster) {
        for (unsigned Back=0x110; Back<=0x400 && Back<Roster; Back+=8) {
            auto At=GameState+Roster-Back; bool All=true;
            for (unsigned Next : {0x0u,0x38u,0x70u,0xC0u}) All=All && ((const TeamTable*)(At+Next))->Fits();
            if (All) return Roster-Back;
        }
        return 0;
    }
    inline bool DropsCard(float Version,bool TeamMode,bool Npc,bool MateLeft) {
        return CardSeason(Version) && TeamMode && !Npc && MateLeft;
    }
    // Which van to carry a card to: one inside the next circle, else one the storm has not reached yet, else any.
    // OutsideNow / OutsideNext: how far beyond the current and the next circle it stands (0 or less = inside).
    inline double VanScore(double Distance,double OutsideNow,double OutsideNext) {
        return Distance+(OutsideNext>0?40000+OutsideNext:0)+(OutsideNow>0?80000:0);
    }
    // In the storm a bot has one job: get out. It comes before the squad, cards and vans, loot, healing, building and
    // fighting, for opponents and teammates alike. InStorm: outside the current circle. Outside: distance from the next circle.
    inline constexpr bool LeaveStormFirst(bool InStorm,bool Landed,bool Knocked) { return InStorm && Landed && !Knocked; }
    // Nothing that lies in the storm is worth going for (OutsideNow > 0: outside the current circle).
    // Close enough to use the card or the van. A card can lie on a low wall or a fence: it is taken from the foot of it, as
    // a player does (19.01: a bot stood exactly 200 from the card, on the same wall, and never got it).
    inline constexpr bool InReach(double Flat, double Height, bool Van) {
        return Flat<=(Van?400.:300.) && Height<=300. && Height>=-300.;
    }
    inline constexpr bool GoalInStorm(double OutsideNow) { return OutsideNow>0; }
    // Seconds since the teammate on the way to the card or the van last got nearer. After this long another one goes: in
    // 13.40 one hopped at a river bank for a minute, 65 m from the card, while two others stood by and the card ran out.
    inline constexpr bool PassCardOn(double WithoutGain) { return WithoutGain>10; }
    // So many runners in a row got nowhere: this van cannot be reached from here, look for another.
    inline constexpr bool GiveUpVan(int Runners) { return Runners>=3; }
    // From 13.00 parts of the island come from game feature plugins (/Lager, /Hoagie...), mounted 10-16 s after the map.
    // A player who joins earlier names one of their levels, the server does not know the path yet and drops the
    // connection ("Network Connection Lost"); in 13.40 that hit the second match, which starts with a loaded client.
    inline constexpr bool FeatureLevel(std::string_view Path) { return !Path.empty() && Path[0]=='/' && !Path.starts_with("/Game/") && !Path.starts_with("/Temp/") && !Path.starts_with("/Engine/"); }
    inline constexpr bool MayAdmit(double Version,bool FeaturesUp,double SecondsUp) { return Version<13 || FeaturesUp || SecondsUp>=30; }
    // Where a card comes to rest. Around: ground heights on a ring about the spot. When the spot itself is far above its
    // surroundings (a treetop, a mast), nobody gets up there: the ring point closest to the usual height is taken.
    // -1: the spot itself is fine.
    template<class Heights> inline int CardSpot(double Under,const Heights& Around,int Count) {
        if(Count<3)return -1;
        int Best=-1;double Middle=0;
        for(int I=0;I<Count;++I){int Below=0,Same=0;for(int J=0;J<Count;++J){Below+=Around[J]<Around[I];Same+=Around[J]==Around[I];}
            if(Below<=Count/2 && Below+Same>Count/2){Best=I;Middle=Around[I];break;}}
        return Best>=0 && Under-Middle>400?Best:-1;
    }
    // The card was on the ground and is gone, or hides itself (it stays on the server for a moment then), before its time ran
    // out: the game let a teammate take it.
    inline bool TakenByGame(bool HadChip,bool HasChip,double Now,double Expires,bool Hiding=false) { return HadChip && (!HasChip || Hiding) && Now<Expires-3; }
    // The squad list shows a collected card (instead of the red cross) while it is not used.
    inline bool CarriesCard(bool Collected,bool Done) { return Collected && !Done; }
    // The carrier held the interact key at a van that was free and the game started it (state 2 and up): it only plays the van's
    // own show for a bot's card, so the server has to bring the teammate back. Not for a van somebody else used before.
    inline bool GameStartedVan(int State,bool SameCarrier,bool WasFree) { return State>=2 && SameCarrier && WasFree; }

    // Marks through walls (Shakedown). The game's own values: 0 only the player who asked, 1 the squad, 2 the whole team.
    inline bool SeesMark(int Share,bool Asked,bool SameTeam) { return Asked || (Share>0 && SameTeam); }
    inline bool MarkOver(bool ActorHere,float Now,float End) { return !ActorHere || Now>=End; }

    struct Robot { bool Npc=false, Boss=false, Stark=false, Knocked=false, Owned=false; };
    inline bool CanRecruit(const Robot& R,bool PlayerStanding,int PlayerRobots,double Distance) {
        return R.Npc && R.Stark && !R.Boss && R.Knocked && !R.Owned && PlayerStanding && PlayerRobots<1 && Distance<=300;
    }

    // Tony Stark's suit: the emote puts it on in the workshop; the same emote takes it off anywhere.
    enum class Suit { Keep, On, Off };
    inline Suit SuitStep(bool SuitEmote,bool TonyOutfit,bool Workshop,bool Wearing) {
        if(!SuitEmote || !TonyOutfit)return Suit::Keep;
        return Wearing?Suit::Off:Workshop?Suit::On:Suit::Keep;
    }
// A player's new mark takes the place of their old one of that kind; the server's van mark only of an older van mark.
// The van to mark: the nearest; the marked one keeps its mark until another is clearly nearer.
inline bool ReplacesMark(bool SameOwner,bool SameType,bool OldIsOurs,bool NewIsOurs){return SameOwner && (OldIsOurs?NewIsOurs:SameType && !NewIsOurs);}
inline double MarkScore(double Distance,bool Marked){return Marked?Distance*.8:Distance;}
}
