#include "../BuildingEmissionClock.h"
#include <cassert>
#include <cmath>
#include <limits>

int main(){
    auto test=[](float hour,float expected){assert(std::fabs(BuildingEmissionClock(hour/24.f,.42f)-expected)<.00001f);};
    test(0.f,1.f);test(5.f,1.f);test(6.f,.5f);test(7.f,0.f);test(12.f,0.f);
    test(17.5f,0.f);test(18.75f,.5f);test(20.f,1.f);test(24.f,1.f);
    assert(BuildingEmissionClock(std::numeric_limits<float>::quiet_NaN(),.42f)==.42f);
    assert(BuildingEmissionClock(-1.f,.42f)==.42f);
    for(int i=0;i<=1440;++i){float value=BuildingEmissionClock(i/1440.f,0.f);assert(value>=0.f&&value<=1.f);}
}
