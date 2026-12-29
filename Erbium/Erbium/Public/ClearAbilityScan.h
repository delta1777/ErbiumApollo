#pragma once
#include <cstdint>

// The call of ClearAbility inside GiveAbilityAndActivateOnce: mov rcx, <component> / call / jmp.
// The register matters. 19.01 has an earlier look-alike in the "not allowed" message, mov rcx, rax / call FName::ToString /
// jmp. Taking that one wrote an FString over the ability handles of every weapon put away (up to the data pointer of
// EquippedAbilityHandles), and the server crashed when the garbage collector destroyed the weapon.
inline bool IsClearAbilityCall(const uint8_t* Code)
{
    return Code[0] == 0x48 && Code[1] == 0x8B && Code[2] != 0xC8 && Code[3] == 0xE8 && (Code[8] == 0xE9 || Code[8] == 0xEB);
}
