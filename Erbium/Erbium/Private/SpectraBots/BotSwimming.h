#pragma once
// Which movement modes mean "in the water".
// Chapter 1 swims with the engine's own mode (MOVE_Swimming). Chapter 2 swims on the surface with a custom mode of
// Fortnite's: MovementMode = MOVE_Custom and CustomMovementMode = EFortCustomMovement::SurfaceSwimming. Flying from the
// bus, gliding and driving are custom modes too, so the custom mode has to be checked as well.
namespace BotSwimming
{
    inline constexpr int EngineSwimming = 4, EngineCustom = 6;
    // Surface: the value of SurfaceSwimming in this build (10 in 11.00-14.60, 11 in 19.01), -1 where it does not exist.
    inline constexpr bool InWater(int Mode, int Custom, long long Surface)
    {
        return Mode == EngineSwimming || (Mode == EngineCustom && Surface >= 0 && Custom == Surface);
    }
    // 13.40: the server knows which river or lake a bot is in, but a bot that walks into it stays in the walking mode and
    // crosses it on the bottom. Depth: from the water surface to the feet. Swimming starts where a person cannot stand.
    inline constexpr float SwimDepth = 120.f;
    inline constexpr bool StartSwimming(int Mode, bool InWaterBody, float Depth, long long Surface)
    {
        return Surface >= 0 && InWaterBody && (Mode == 1 || Mode == 3) && Depth >= SwimDepth;
    }
    // Up: height of the ground over the swimmer (the middle of the body, which floats a little under the surface). Ground
    // deeper than Standing is still under water that has to be swum: the bot arrived there, kept swimming and looked for the
    // next "shore", 90 seconds along a river bank (13.40, on the way to a reboot van).
    inline constexpr double Standing = -40., Cliff = 450.;
    inline constexpr bool IsShore(double Up) { return Up >= Standing && Up <= Cliff; }
    // How good a shore is, lower is better. Toward: 1 = straight at the place the bot was going to, -1 = straight back.
    // Without it a bot swam back to the bank it came from, and walked in again.
    // Up: how far above the swimmer the ground is. A swimmer jumps onto a low bank; a dock or a pool wall higher than that
    // is only for want of anything else.
    inline constexpr double ClimbOut = 150.;
    inline constexpr double Blocked = 6000.; // something stands between the swimmer and that shore
    inline constexpr double ShoreScore(double Range, double Toward, double Up = 0) { return Range - Toward * 2500. + (Up > ClimbOut ? 8000. : 0.); }
    // On the way to a reboot card or van the shortest way there counts: the swim and what is left to walk from that shore.
    // A van on the island of a lake (13.40, The Authority) was never reached: the near bank behind always won, and the
    // teammates waded in and swam back out for minutes.
    inline constexpr double ErrandScore(double Range, double Left, double Up = 0) { return Range + Left * 1.1 + (Up > ClimbOut ? 8000. : 0.); }
}
