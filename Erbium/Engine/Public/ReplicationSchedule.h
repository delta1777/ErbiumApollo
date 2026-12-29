#pragma once
#include <cstdint>
// When an actor is looked at again by the server's own replication loop.
namespace ReplicationSchedule
{
    // From this rate on an actor counts as fast and is looked at in every frame (bot pawns are set to 15).
    constexpr float Fast = 15.f;
    constexpr double Slow = 0.1;
    inline double Next(double Now, float Frequency, int32_t Index)
    {
        if (!(Frequency < Fast)) return 0;
        // Between 80 and 100 ms, different per actor: neighbours in the list drift into different frames.
        return Now + Slow - (uint32_t(Index) * 2654435761u >> 24) / 255.0 * 0.02;
    }
}
