#pragma once
#include <cmath>

inline bool IsValidSunClock(float normalizedTime) {
    return std::isfinite(normalizedTime)&&normalizedTime>=0.f&&normalizedTime<=1.f;
}

inline bool IsNightClock(float normalizedTime) {
    return IsValidSunClock(normalizedTime)&&(normalizedTime<.25f||normalizedTime>=.75f);
}

inline bool UpdateSunClock(float sample,float& lastTime,bool& valid) {
    if(!IsValidSunClock(sample))return false;
    lastTime=sample;
    valid=true;
    return true;
}

inline bool ShouldHideSun(bool enabled,bool always,bool atNight,bool clockValid,float clock) {
    if(!enabled)return false;
    if(always)return true;
    return atNight&&clockValid&&IsNightClock(clock);
}
