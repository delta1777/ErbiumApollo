#pragma once
// Where a bot with nothing better to do goes next. It used to take any of the places around it at random, so it came back
// to the same few houses again and again. Now it remembers where it has been and goes where it has not.
// Pure logic, tested in Validation/bot-explore-test.cpp.
#include <algorithm>
#include <cmath>
#include <vector>
namespace BotExplore {
    inline constexpr double Cell = 1500., Memory = 240., Near = 1200., Far = 9000., Farther = 20000.;
    struct Been {
        struct Place { double X, Y, At; };
        std::vector<Place> Places; double Next = 0;
        void Note(double X, double Y, double Now) {
            if (Now < Next) return;
            Next = Now + 1.;
            std::erase_if(Places, [&](const Place& P) { return Now - P.At > Memory || Now < P.At; });
            for (auto& P : Places) if (std::hypot(P.X - X, P.Y - Y) < Cell * .5) { P.At = Now; return; }
            if (Places.size() >= 48) Places.erase(Places.begin());
            Places.push_back({ X, Y, Now });
        }
        // 1 = just been there, 0 = never or long ago.
        double Fresh(double X, double Y, double Now) const {
            double Most = 0;
            for (auto& P : Places) if (Now >= P.At && std::hypot(P.X - X, P.Y - Y) < Cell) Most = (std::max)(Most, 1. - (Now - P.At) / Memory);
            return (std::max)(0., Most);
        }
    };
    // Going after loot in one place and getting none of it: guns on another floor, chests behind a wall, two guns it turns
    // between. In five 13.40 matches 4-9 % of all the time went into this. After Limit seconds without any gain the bot leaves
    // the place alone for a while; what lies at its feet it still takes.
    struct Fruitless {
        double X = 0, Y = 0, OffX = 0, OffY = 0, Until = -1, Off = Rest; float Time = 0; int Gains = -1;
        static constexpr double Around = 2500., Wide = 3500., Rest = 75., MostRest = 300.; static constexpr float Limit = 22.f;
        // True once: give up here. Gained: everything the bot has collected so far.
        bool Update(double PX, double PY, float DT, int Gained, double Now) {
            if (Gained != Gains || std::hypot(PX - X, PY - Y) > Around) { Gains = Gained; X = PX; Y = PY; Time = 0; return false; }
            if ((Time += DT) < Limit) return false;
            // The circle goes where the bot gives up, not where the count began: that can be 25 m off, and the next target was
            // in the same building (R122). Giving up again at the same place keeps the bot away for longer.
            Off = Until >= 0 && std::hypot(PX - OffX, PY - OffY) < Wide ? (std::min)(Off * 2., MostRest) : Rest;
            OffX = PX; OffY = PY; Until = Now + Off; Time = 0; return true;
        }
        bool Leaves(double LX, double LY, double Distance, double Height, double Now) const {
            return Now < Until && std::hypot(LX - OffX, LY - OffY) < Wide && !(Distance < 300. && std::fabs(Height) < 120.);
        }
    };
    // One gun, several bots running round it: somebody nearer is after it already, so look for another.
    inline double Claimed(double Mine, double Theirs) { return Theirs < Mine ? 6000. : Theirs < Mine * 1.5 ? 800. : 0.; }
    // Bots of one squad went back to each other in the middle of taking a gun, and then back to the gun. Unarmed ones arm
    // themselves first; the others finish the loot they are at unless the squad is really far.
    inline bool KeepsLooting(bool Armed, bool HasLoot, double ToLoot, double ToSquad) {
        return !Armed ? ToSquad < 12000. : HasLoot && ToLoot < 1500. && ToSquad < 6000.;
    }
    // Lower is better. Distance: how far it is. Roll 0..1 keeps bots of one squad from all making the same choice.
    inline double Score(double Distance, double Fresh, double Roll) {
        return Fresh * 20000. + (std::max)(0., Distance - 3000.) * .6 + Roll * 2500.;
    }
}
