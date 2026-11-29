#pragma once
#include <algorithm>
#include <cmath>

namespace FrontendMath {
inline float Advance(float weight,float dt,float seconds) {
    return seconds<=0.f?1.f:std::min(1.f,weight+std::max(0.f,dt)/seconds);
}
inline float Gain(float value,float reference,float strength,float weight) {
    if(!std::isfinite(value)||value<0.f||reference<=0.f)return 1.f;
    const float target=std::clamp(value/reference,.15f,1.25f);
    return 1.f+(target-1.f)*std::clamp(strength*weight,0.f,1.f);
}
inline bool ValidRGB(const float* rgb) {
    for(int i=0;i<3;++i)if(!std::isfinite(rgb[i])||rgb[i]<0.f||rgb[i]>4.f)return false;
    return true;
}
}
