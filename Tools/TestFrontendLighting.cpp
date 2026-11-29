#include "../FrontendLightingMath.h"
#include <cassert>
#include <limits>
int main(){
    using namespace FrontendMath;
    assert(Advance(0.f,.1f,.4f)==.25f);
    assert(Advance(.75f,.2f,.4f)==1.f);
    assert(Advance(0.f,0.f,0.f)==1.f);
    assert(Gain(.1f,.9f,.65f,0.f)==1.f);
    assert(Gain(.9f,.9f,.65f,1.f)==1.f);
    assert(Gain(.1f,.9f,.65f,1.f)>.35f);
    assert(Gain(.1f,.9f,.65f,1.f)<Gain(.4f,.9f,.65f,1.f));
    assert(Gain(100.f,.9f,1.f,1.f)==1.25f);
    const float good[]{.1f,.2f,.4f},bad[]{0.f,-1.f,1.f};
    assert(ValidRGB(good)&&!ValidRGB(bad));
    assert(Gain(std::numeric_limits<float>::quiet_NaN(),1.f,1.f,1.f)==1.f);
}
