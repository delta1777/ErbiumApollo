#pragma once
#include <string>
namespace SpectraBots {
    constexpr int PostCount(bool season14,bool late,bool largeTeam,bool studio) {
        return season14 && !late && !largeTeam && !studio ? 11 : 0;
    }
    constexpr bool CitadelHasBoss(double version,bool late,bool largeTeam,bool studio) {
        return version>=23 && version<24 && !late && !largeTeam && !studio;
    }
    struct PostPlan {int Team;bool Boss;int Index;};
    constexpr PostPlan PostFor(int assigned) {
        return assigned<3 ? PostPlan{assigned+1,true,0} : PostPlan{1+(assigned-3)%2,false,1+(assigned-3)/2};
    }
    // Roles index the five native 14.60 power pickups. Never synthesize a replacement item.
    inline int PowerIndex(std::wstring Name) {
        for(auto& C:Name) if(C>=L'A' && C<=L'Z') C+=L'a'-L'A';
        auto Has=[&](const wchar_t* S){return Name.find(S)!=std::wstring::npos;};
        if(Has(L"placeholder")||Has(L"_npc")||Has(L"_ai")||Has(L"_test")||Has(L"knockout"))return -1;
        if(Has(L"tomato")||Has(L"ironman")){
            if(Has(L"unibeam")||Has(L"uni_beam")||Has(L"chestbeam"))return 1;
            if(Has(L"repuls")||Has(L"gauntlet"))return 0;
        }
        if(Has(L"hightowerdate")||Has(L"_date_")||Has(L"doom")){
            if(Has(L"balllightning")||Has(L"ball_lightning")||Has(L"bomb"))return 3;
            if(Has(L"gauntlet")||Has(L"lightning"))return 2;
        }
        if((Has(L"wasabi")||Has(L"wolverine")) && Has(L"claw"))return 4;
        return -1;
    }
}
