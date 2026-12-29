#pragma once
#include <Windows.h>
#include <cstdint>
#include <cstring>
#include <cwchar>

// Start of the only function that takes the address of this exact wide string (closing zero included), or 0.
// 0 as well when two different functions use it: calling the wrong one is worse than calling none.
inline uintptr_t FunctionUsingString(void* Module, const wchar_t* Text)
{
    auto Base = (uint8_t*)Module;
    auto Nt = (IMAGE_NT_HEADERS64*)(Base + ((IMAGE_DOS_HEADER*)Base)->e_lfanew);
    auto Sections = IMAGE_FIRST_SECTION(Nt);
    const size_t Length = (wcslen(Text) + 1) * sizeof(wchar_t);
    uintptr_t Found = 0;
    for (int S = 0; S < Nt->FileHeader.NumberOfSections; S++)
    {
        if (!(Sections[S].Characteristics & IMAGE_SCN_MEM_EXECUTE)) continue;
        auto Start = Base + Sections[S].VirtualAddress; const size_t Size = Sections[S].Misc.VirtualSize;
        for (size_t O = 0; O + 7 <= Size; O++)
        {
            if ((Start[O] & 0xFB) != 0x48 || Start[O + 1] != 0x8D || (Start[O + 2] & 0xC7) != 0x05) continue;
            int32_t Distance; memcpy(&Distance, Start + O + 3, 4);
            const auto Target = Start + O + 7 + Distance;
            bool Matches = false;
            for (int D = 0; D < Nt->FileHeader.NumberOfSections && !Matches; D++)
            {
                if ((Sections[D].Characteristics & IMAGE_SCN_MEM_EXECUTE) || !(Sections[D].Characteristics & IMAGE_SCN_MEM_READ)) continue;
                const auto From = Base + Sections[D].VirtualAddress;
                Matches = Target >= From && Target + Length <= From + Sections[D].Misc.VirtualSize && memcmp(Target, Text, Length) == 0;
            }
            if (!Matches) continue;
            DWORD64 ImageBase = 0; auto Function = RtlLookupFunctionEntry((DWORD64)(Start + O), &ImageBase, nullptr);
            if (!Function) continue;
            for (int Depth = 0; Depth < 8; Depth++)
            {
                auto Info = (uint8_t*)(ImageBase + Function->UnwindData);
                if (!((Info[0] >> 3) & 4)) break; // not a chained part of a longer function
                Function = (PRUNTIME_FUNCTION)(Info + 4 + ((Info[2] + 1) & ~1) * 2);
            }
            const uintptr_t Begin = (uintptr_t)(ImageBase + Function->BeginAddress);
            if (Found && Found != Begin) return 0;
            Found = Begin;
        }
    }
    return Found;
}
