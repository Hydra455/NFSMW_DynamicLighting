#include "../VehicleMaterial.h"
#include <cassert>
#include <cmath>
#include <iostream>

int main() {
    const VehicleMaterial night{.85f,.90f,40.f,.23f};
    const VehicleMaterial sunny{1.1f,1.f,24.f,.35f};
    const VehicleMaterial overcast{.8f,.6f,24.f,.25f};
    const auto close=[](float a,float b){return std::fabs(a-b)<0.00001f;};
    const auto midpoint=BlendVehicleMaterial(night,sunny,.5f);
    assert(close(midpoint.diffuse,.975f));
    assert(close(midpoint.specular,.95f));
    assert(close(midpoint.power,32.f));
    assert(close(midpoint.total,.29f));
    assert(close(BlendVehicleMaterial(sunny,overcast,.5f).total,.30f));
    assert(close(BlendVehicleMaterial(night,sunny,-1.f).total,night.total));
    assert(close(BlendVehicleMaterial(night,sunny,2.f).total,sunny.total));
    for(float street:{0.f,.08f,.24f,3.f}) {
        for(float head:{0.f,.08f,.24f,1.f}) {
            for(int i=0;i<=100;++i) {
                const float t=static_cast<float>(i)*.01f;
                const auto material=BlendVehicleMaterial(night,sunny,t);
                const auto limits=VehicleContributionLimits(street,head,material.total);
                assert(limits[0]>=0.f&&limits[0]<=street+.00001f);
                assert(limits[1]>=0.f&&limits[1]<=head+.00001f);
                assert(limits[0]+limits[1]<=material.total+.00001f);
            }
        }
    }
    const auto limits=VehicleContributionLimits(.24f,.24f,night.total);
    assert(close(limits[0],.115f)&&close(limits[1],.115f));
    std::cout<<"Vehicle material blend and cap tests passed\n";
}
