#pragma once
#include <algorithm>
#include <cmath>

namespace MoonMath {
inline float NightFactor(float normalizedTime) {
    if(!std::isfinite(normalizedTime)||normalizedTime<0.f||normalizedTime>1.f)return 0.f;
    float h=normalizedTime*24.f;
    if(h<5.f||h>=20.f)return 1.f;
    if(h<6.f)return 6.f-h;
    if(h<19.f)return 0.f;
    return h-19.f;
}
// Add a bounded RGB contribution and return a per-channel inverse scale for
// brightness measurements. Never overwrite the daytime/native base.
inline void AddEnvironmental(float rgb[3],const float tint[3],float strength,float weight,float restore[3]) {
    for(int i=0;i<3;++i) {
        restore[i]=1.f;
        if(!std::isfinite(rgb[i])||rgb[i]<0.f||rgb[i]>4.f||weight<=0.f||strength<=0.f)continue;
        float before=rgb[i];
        float lift=std::max(0.f,tint[i])*strength*std::clamp(weight,0.f,1.f);
        rgb[i]=before+std::min(lift,std::max(0.f,1.f-before));
        if(rgb[i]>0.f)restore[i]=before/rgb[i];
    }
}
inline void Direction(float azimuth,float elevation,float out[3]) {
    constexpr float radians=.017453292519943295f;
    const float a=azimuth*radians,e=elevation*radians;
    out[0]=std::cos(e)*std::cos(a);out[1]=std::cos(e)*std::sin(a);out[2]=std::sin(e);
}
// Project a direction, never a finite world position: translation has no effect.
inline bool Project(const float vp[16],const float direction[3],float& x,float& y) {
    float w=vp[12]*direction[0]+vp[13]*direction[1]+vp[14]*direction[2];
    if(!std::isfinite(w)||w<=.0001f)return false;
    x=(vp[0]*direction[0]+vp[1]*direction[1]+vp[2]*direction[2])/w;
    y=(vp[4]*direction[0]+vp[5]*direction[1]+vp[6]*direction[2])/w;
    return std::isfinite(x)&&std::isfinite(y);
}
}
