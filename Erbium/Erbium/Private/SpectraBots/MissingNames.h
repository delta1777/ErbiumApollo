#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>
// Classes, enums and structs the bots asked for by name and the game does not have (yet: it may load them later).
// Asking again walks every object of the game, which took a whole frame per name. Instead one walk is shared by all
// missing names and spread over many frames, a fixed number of objects each.
namespace NeodymiumMissing
{
    template<typename Name,typename Object> class Search
    {
        struct Item{Name Wanted;uint64_t Kind;const Object** Slot;};
        std::vector<Item> Items;uint8_t Filter[512]{};int Next=0;
        static uint32_t Bit(uint32_t Hash){return Hash&4095;}
        void Mark(uint32_t H){Filter[Bit(H)>>3]|=uint8_t(1<<(Bit(H)&7));}
        bool Maybe(uint32_t H)const{return (Filter[Bit(H)>>3]>>(Bit(H)&7))&1;}
    public:
        size_t Left()const{return Items.size();}
        // Slot is filled once an object with this name and kind appears; it has to stay where it is until then.
        void Add(const Name& Wanted,uint32_t Hash,uint64_t Kind,const Object** Slot){Items.push_back({Wanted,Kind,Slot});Mark(Hash);}
        // Count: objects now. At(i): object or null. HashOf(o, hash): false when it cannot be read. Matches(o, name, kind).
        template<class At_,class HashOf_,class Matches_>
        void Step(int Count,int Budget,At_&& At,HashOf_&& HashOf,Matches_&& Matches)
        {
            if(Items.empty() || Count<=0)return;
            if(Budget>Count)Budget=Count;
            for(;Budget>0;--Budget)
            {
                if(Next>=Count)Next=0;
                const Object* O=At(Next++);uint32_t H=0;
                if(!O || !HashOf(O,H) || !Maybe(H))continue;
                for(size_t I=0;I<Items.size();)
                    if(Matches(O,Items[I].Wanted,Items[I].Kind)){*Items[I].Slot=O;Items[I]=Items.back();Items.pop_back();}
                    else ++I;
                if(Items.empty())return;
            }
        }
    };
}
