#include "../RearLightMath.h"
#include <cassert>
#include <cmath>
int main(){
    using namespace RearLightMath;
    assert(Kind(0)==-1&&Kind(1)==0&&Kind(2)==0&&Kind(3)==1&&Kind(4)==1&&Kind(5)==-1);
    assert(std::abs(Step(0.f,1.f,.06f,.12f)-.5f)<.0001f);
    assert(std::abs(Step(1.f,0.f,.06f,.12f)-.5f)<.0001f);
    assert(Step(.5f,0.f,.2f,.12f)==0.f);
    assert(Step(0.f,1.f,0.f,0.f)==1.f);
    assert(Fade(4.f,5.f,2.f)==.5f&&Fade(5.f,5.f,2.f)==0.f);
    for(unsigned limit=0;limit<=32;++limit){
        const unsigned reserve=std::min(4u,limit/2);
        for(unsigned sirens=0;sirens<=reserve;++sirens)
            assert(sirens+Available(reserve,sirens)+limit-reserve==limit);
    }
}
