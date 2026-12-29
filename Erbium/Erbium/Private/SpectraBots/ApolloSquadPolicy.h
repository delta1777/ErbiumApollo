#pragma once
#include <cstring>
namespace ApolloSquad {
    inline bool HumanMate(bool marked, bool apollo, bool teamMode, bool guard) {
        return !guard && (marked || (apollo && teamMode));
    }
    inline bool FollowNow(bool danger, bool safeDestination, bool fighting, double distance) {
        return !danger && safeDestination && distance > (fighting ? 3200. : 1250.);
    }
    // FUniqueNetIdRepl, 40 bytes: vtable, shared ID object, shared reference controller, cached bytes (data, num/max).
    // 48 bytes: the same with a kind before the cached bytes. The count of cached bytes is 8 before the end in both.
    // Points Dst at Src's ID without sharing the cached byte buffer. The caller adds the shared reference.
    enum class IdLink { Invalid, Same, Linked };
    inline IdLink LinkNetId(void* Dst, const void* Src, int Size=40) {
        void* D[3]; void* S[3];
        if(!Dst || !Src || Dst==Src || (Size!=40 && Size!=48))return IdLink::Invalid;
        std::memcpy(D,Dst,sizeof(D));std::memcpy(S,Src,sizeof(S));
        if(!S[0] || !S[1] || !S[2] || D[0]!=S[0])return IdLink::Invalid;
        if(D[1]==S[1])return IdLink::Same;
        std::memcpy((char*)Dst+8,&S[1],16);
        int None=0;std::memcpy((char*)Dst+Size-8,&None,4); // stale bytes of a previous ID must not be sent
        return IdLink::Linked;
    }
    // Every member of a squad gets a number that differs modulo 4. That was meant to give them different colours; a match
    // on 14.60 showed that the client does not choose the colour this way (its rule: see ShowTeammateAt). Kept: harmless.
    // Taken: bit N set = colour N already belongs to another member. Serial: a counter, unique per bot in the match.
    // The game colours a squad member by its place in the client's list of the squad: 0 blue, 1 red, 2 purple, 3 yellow,
    // white when it is not in the list. The client keeps that list sorted by the hash of the account ID (read from the 19.01
    // game, and the order seen in five 13.40 matches). The player is drawn blue at once, being alone, so a bot sorted before
    // the player came out blue too. A bot's ID is made up, so one is picked that sorts after the player's (IdHash).
    // The portraits need a teammate's row to appear after the player's game has loaded, one at a time (ShowTeammateAt:
    // when the next one may appear, in ms; -1 = not yet).
    // The hash covers the closing zero of the text too (FUniqueNetIdString::GetSize counts it). Without it half of the
    // matches still had two blue markers; with it the order of two 13.40 matches comes out exactly (see the test).
    inline unsigned IdHash(const wchar_t* Text) { // CityHash32 of the UTF-16 text and its closing zero
        int Chars=0;while(Text[Chars])++Chars;
        const char* S=(const char*)Text;const unsigned Len=unsigned(Chars+1)*2,C1=0xcc9e2d51u,C2=0x1b873593u,N=0xe6546b64u;
        if(Len<=24)return 0; // account IDs are 32 characters
        auto F=[&](size_t At){unsigned V;std::memcpy(&V,S+At,4);return V;};
        auto R=[](unsigned V,int By){return (V>>By)|(V<<(32-By));};
        auto K=[&](size_t At){return R(F(At)*C1,17)*C2;};
        auto Swap=[](unsigned V){return (V>>24)|((V>>8)&0xff00u)|((V<<8)&0xff0000u)|(V<<24);};
        unsigned H=Len,G=C1*Len,E=G;
        H=R(H^K(Len-4),19)*5+N;H=R(H^K(Len-16),19)*5+N;
        G=R(G^K(Len-8),19)*5+N;G=R(G^K(Len-12),19)*5+N;
        E=R(E+K(Len-20),19)*5+N;
        for(size_t Left=(Len-1)/20,At=0;Left;--Left,At+=20){
            const unsigned A0=K(At),A1=F(At+4),A2=K(At+8),A3=K(At+12),A4=F(At+16);
            H=R(H^A0,18)*5+N;E=R(E+A1,19)*C1;G=R(G+A2,18)*5+N;
            H=R(H^(A3+A1),19)*5+N;G=Swap(G^A4)*5;H=Swap(H+A4*5);E+=A0;
            const unsigned T=E;E=G;G=H;H=T; // PERMUTE3(f, h, g)
        }
        G=R(R(G,11)*C1,17)*C1;E=R(R(E,11)*C1,17)*C1;
        H=R(R(H+G,19)*5+N,17)*C1;H=R(R(H+E,19)*5+N,17)*C1;
        return H;
    }
    // 28.30 sorts by another hash: the engine's old text checksum, upper case, two bytes per letter. The order of one match
    // there comes out exactly with it, and with IdHash it does not. Which season changed over is not known.
    inline unsigned IdChecksum(const wchar_t* Text) {
        unsigned Hash=0;
        auto Byte=[&](unsigned B){
            unsigned V=((Hash^B)&0xff)<<24;
            for(int I=0;I<8;++I)V=V&0x80000000u?(V<<1)^0x04C11DB7u:V<<1;
            Hash=(Hash>>8)^V;
        };
        for(;*Text;++Text){const unsigned C=*Text>=L'a' && *Text<=L'z'?*Text-32u:*Text;Byte(C&0xff);Byte((C>>8)&0xff);}
        return Hash;
    }
    // Where the last real player of the squad list stands in both orders; a bot's ID must come after in both.
    struct IdPlace {
        unsigned Hash=0,Checksum=0;
        void Add(const wchar_t* Id) {
            const unsigned H=IdHash(Id),C=IdChecksum(Id);
            if(H>Hash)Hash=H;
            if(C>Checksum)Checksum=C;
        }
        bool Before(const wchar_t* Id) const { return (!Hash || IdHash(Id)>Hash) && (!Checksum || IdChecksum(Id)>Checksum); }
    };
    constexpr long long kSettleMs=3000, kApartMs=1000, kLongestMs=45000;
    constexpr long long ShowTeammateAt(long long now, long long connectedAt, long long readySince, long long lastShown) {
        const bool settled=readySince>0 && now-readySince>=kSettleMs;
        if(!settled && now-connectedAt<kLongestMs) return -1;
        return lastShown>0 && lastShown+kApartMs>now ? lastShown+kApartMs : now;
    }
    inline int ColorBit(int number) { return number<0 ? 0 : 1 << (number & 3); }
    inline int BotNumber(int serial, int taken) {
        int color=serial & 3;
        for(int i=0;i<4;++i)if(!(taken & (1<<i))){color=i;break;}
        return 1000 + (serial % 7000) * 4 + color; // fits the int16 WorldPlayerId
    }
    // A bot has no account, so its level is made up: 1 to 100, always the same for one number.
    inline int BotLevel(int number) { return 1 + int((unsigned(number) * 2654435761u >> 16) % 100u); }
    // 13.40: the match XP component writes its own level (0, then 1) over a bot's when the bus starts, so the squad
    // panel fell from 28/41/50 to 1/0/0. The shown level never goes below the made-up one.
    inline int ShownLevel(int current, int number) { return current<BotLevel(number) ? BotLevel(number) : current; }
    inline bool HudReady(bool pawn, bool aircraft, bool inFlight, bool alive, bool started) {
        return pawn && !aircraft && !inFlight && alive && started;
    }
}
