#pragma once
#include <string_view>
#include <string>
#include <utility>
#include <vector>

namespace LateKit {
enum class Slot { Skip, Rifle, Shotgun, Sidearm, Movement, Health, Shield };
struct Choice { Slot slot; int count=1; };
inline int WeaponTier(std::string_view name){
    for(auto [key, tier] : {std::pair<std::string_view,int>{"_SR",4},{"_VR",3},{"_UC",1},{"_R",2}}){
        if(name.ends_with(key) || name.find(std::string(key)+"_")!=name.npos)return tier;
    }
    return 0;
}
inline Choice Classify(std::string_view name){
    if(name=="Athena_ShockGrenade")return {Slot::Movement,4};
    if(name=="WID_Athena_AppleSun")return {Slot::Movement,3};
    if(name=="Athena_ShieldSmall")return {Slot::Shield,6};
    if(name=="Athena_Shields")return {Slot::Shield,3};
    if(name=="Athena_ChillBronco")return {Slot::Shield,6};
    if(name=="Athena_Medkit")return {Slot::Health,2};
    if(name=="Athena_Bandage")return {Slot::Health,10};
    if(name=="WID_Athena_HappyGhost" || name=="WID_Athena_SMG_SR" || name=="WID_Athena_SMG_VR")return {Slot::Sidearm};
    if(WeaponTier(name)<2)return {Slot::Skip};
    if(name.starts_with("WID_SMG_"))return {Slot::Sidearm};
    if(name.starts_with("WID_Assault_"))return {Slot::Rifle};
    if(name.starts_with("WID_Shotgun_"))return {Slot::Shotgun};
    if(name.starts_with("WID_Sniper_") || name.starts_with("WID_Pistol_"))return {Slot::Sidearm};
    return {Slot::Skip};
}
template<class Item> struct Pool {
    struct Entry { Item item; Choice choice; };
    std::vector<Entry> entries;
    void add(Item item,Choice choice){
        if(!item || choice.slot==Slot::Skip)return;
        for(auto& e:entries)if(e.item==item)return;
        entries.push_back({item,choice});
    }
    template<class Random>
    Entry pick(std::initializer_list<Slot> priorities,Item exclude,Random random,Item secondExclude={})const{
        for(auto slot:priorities){
            int n=0;
            Entry result{};
            for(auto& e:entries)
                if(e.choice.slot==slot && e.item!=exclude && e.item!=secondExclude && random(++n)==0)result=e;
            if(n)return result;
        }
        return {};
    }
    struct Kit { Entry rifle,shotgun,third,fourth,heal; };
    template<class Random>
    Kit draw(Random random)const{
        Kit k{};
        k.rifle=pick({Slot::Rifle},{},random);
        k.shotgun=pick({Slot::Shotgun},{},random);
        k.heal=pick({Slot::Shield,Slot::Health},{},random);
        k.third=random(100)<55 ? pick({Slot::Sidearm,Slot::Health,Slot::Shield},k.heal.item,random)
                               : pick({Slot::Health,Slot::Shield,Slot::Sidearm},k.heal.item,random);
        k.fourth=pick({Slot::Movement,Slot::Sidearm,Slot::Health,Slot::Shield},k.third.item,random,k.heal.item);
        return k;
    }
};
}
