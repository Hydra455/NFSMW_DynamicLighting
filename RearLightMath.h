#pragma once
#include <algorithm>
#include <cmath>

namespace RearLightMath {
inline int Kind(unsigned type){return type==1||type==2?0:type==3||type==4?1:-1;}
inline float Step(float level,float target,float dt,float seconds){
    if(seconds<=0.f)return target;
    const float delta=std::max(0.f,dt)/seconds;
    return level+std::clamp(target-level,-delta,delta);
}
inline float Fade(float distance,float edge,float width){
    return width>0.f?std::clamp((edge-distance)/width,0.f,1.f):float(distance<edge);
}
inline unsigned Available(unsigned reserved,unsigned used){return reserved>used?reserved-used:0u;}
}
