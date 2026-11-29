#pragma once
#include <cmath>

inline float BuildingEmissionClock(float normalizedTime,float fallback) {
    if(!std::isfinite(normalizedTime)||normalizedTime<0.f||normalizedTime>1.f)return fallback;
    const float hour=normalizedTime*24.f;
    if(hour<5.f||hour>=20.f)return 1.f;
    if(hour<7.f)return (7.f-hour)*.5f;
    if(hour<17.5f)return 0.f;
    return (hour-17.5f)/2.5f;
}
