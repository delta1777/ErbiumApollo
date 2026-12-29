#pragma once
#include <string_view>

namespace NeodymiumSeasonTraps
{
// Applies only to generated Battle Royale loadouts. Native playlist loot can
// carry vaulted items as part of a limited-time mode.
constexpr bool AllowsGrant(std::wstring_view path, double version, bool competitive)
{
    const auto slash = path.find_last_of(L'/');
    const auto file = path.substr(slash == path.npos ? 0 : slash + 1);
    const auto name = file.substr(0, file.find(L'.'));
    const bool beforeDamageTrap = version == 1.10 || (version >= 1.70 && version < 2.00);
    if (name == L"TID_Floor_Spikes_Athena_R_T03")
        return !beforeDamageTrap && version >= 1.11 && version < 12.00;
    if (name == L"TID_Floor_Player_Jump_Pad_Athena" ||
        name == L"TID_Floor_Player_Jump_Pad_Free_Direction_Athena")
        return version >= 1.70 && version < 1.90;
    if (name == L"TID_Context_BouncePad_Athena")
        return (version >= 4.30 && version < 6.00) || (version >= 10.40 && version < 11.00);
    if (name == L"TID_Floor_Player_Launch_Pad_Athena")
        return (version == 1.10 || (version >= 1.90 && version < 11.00) ||
                (version >= 1.11 && version < 1.70)) ||
               (version >= 11.50 && version < 12.00 && !competitive);
    return true;
}
}
