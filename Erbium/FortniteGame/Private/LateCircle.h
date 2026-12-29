#pragma once
#include <cmath>
#include <vector>
#include <random>
namespace LateCircle {
inline constexpr bool SafePass(double v){ return (v>=11 && v<12) || v==12.50 || v==13.40 || v==14.60 || v==15.50 || v==16.50 || v==17.50 || v==18.40 || v==19.01; }
struct Town { float x,y; };
inline bool Nearby(Town a,Town b){
    return std::hypot(a.x-b.x,a.y-b.y)<25000.f;
}
// History is newest first. Relax the oldest exclusion only for small maps.
template<class Generator>
int PickTown(const std::vector<Town>& towns,const std::vector<Town>& history,Generator& rng){
    std::vector<int> pool;
    for(int i=0;i<int(towns.size());++i){
        bool duplicate=false;
        for(int j:pool)if(Nearby(towns[i],towns[j])){duplicate=true;break;}
        if(!duplicate)pool.push_back(i);
    }
    if(pool.empty())return -1;
    for(auto last:history){
        std::vector<int> fresh;
        for(int i:pool)if(!Nearby(towns[i],last))fresh.push_back(i);
        if(fresh.empty())break;
        pool.swap(fresh);
    }
    return pool[std::uniform_int_distribution<int>(0,int(pool.size())-1)(rng)];
}
// Start 144 m out. Doors open 48 m before the center and close 48 m beyond it.
inline constexpr float Speed=2400.f, Open=4.f, Cross=6.f, End=8.f;
template<class Point>
Point Reachable(Point from, Point target, float oldRadius, float newRadius)
{
    // Keep the next circle inside its predecessor. Coordinates are cm.
    float limit = (oldRadius - newRadius) * .55f;
    if (limit > 3500.f) limit = 3500.f;
    const float dx = float(target.X-from.X), dy = float(target.Y-from.Y);
    const float distance = std::sqrt(dx*dx + dy*dy);
    if (!std::isfinite(distance) || !(limit > 0)) return from;
    if (distance > limit) {
        target.X = from.X + dx * limit / distance;
        target.Y = from.Y + dy * limit / distance;
    }
    return target;
}
}
