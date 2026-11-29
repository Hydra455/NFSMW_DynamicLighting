#pragma once
#include <algorithm>
#include <array>

struct VehicleMaterial {
    float diffuse=.85f, specular=.90f, power=40.f, total=.23f;
};

inline VehicleMaterial BlendVehicleMaterial(const VehicleMaterial& a,const VehicleMaterial& b,float t) {
    t=std::clamp(t,0.f,1.f);
    return {a.diffuse+(b.diffuse-a.diffuse)*t,a.specular+(b.specular-a.specular)*t,
            a.power+(b.power-a.power)*t,a.total+(b.total-a.total)*t};
}

inline std::array<float,2> VehicleContributionLimits(float street,float headlight,float total) {
    const float combined=street+headlight;
    const float scale=combined>0.f?std::min(1.f,total/combined):0.f;
    return {street*scale,headlight*scale};
}
