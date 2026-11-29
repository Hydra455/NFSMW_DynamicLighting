#include "../SunVisibility.h"
#include <cassert>
#include <limits>

int main(){
    assert(!ShouldHideSun(false,true,true,true,0.f));
    assert(ShouldHideSun(true,true,false,false,.5f));
    assert(!ShouldHideSun(true,false,true,false,0.f));
    assert(!ShouldHideSun(true,false,false,true,0.f));
    for(int minute=0;minute<1440;++minute) {
        const float time=static_cast<float>(minute)/1440.f;
        assert(ShouldHideSun(true,false,true,true,time)==(minute<360||minute>=1080));
        assert(!ShouldHideSun(true,false,false,true,time));
    }
    float last=0.f;bool valid=false;
    const float nan=std::numeric_limits<float>::quiet_NaN();
    assert(!UpdateSunClock(nan,last,valid)&&!valid);
    assert(UpdateSunClock(.5f,last,valid)&&valid);
    assert(!UpdateSunClock(nan,last,valid)&&valid&&last==.5f);
    assert(!ShouldHideSun(true,false,true,valid,last));
    assert(UpdateSunClock(.875f,last,valid));
    assert(!UpdateSunClock(-1.f,last,valid));
    assert(ShouldHideSun(true,false,true,valid,last));
    assert(UpdateSunClock(.25f,last,valid));
    assert(!ShouldHideSun(true,false,true,valid,last));
    assert(!IsNightClock(std::numeric_limits<float>::quiet_NaN()));
    assert(!IsNightClock(-1.f));
    assert(!IsNightClock(1.1f));
    assert(IsNightClock(1.f));
}
