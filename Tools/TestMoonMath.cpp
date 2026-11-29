#include "../MoonMath.h"
#include <cassert>
#include <cmath>
int main(){
    using namespace MoonMath;
    assert(NightFactor(0)==1);
    assert(NightFactor(12.f/24)==0);
    assert(std::abs(NightFactor(19.5f/24)-.5f)<.0001f);
    assert(std::abs(NightFactor(5.5f/24)-.5f)<.0001f);
    float d[3];Direction(135,34,d);
    assert(std::abs(d[0]*d[0]+d[1]*d[1]+d[2]*d[2]-1)<.0001f&&d[2]>0);
    float m[16]{1,0,0,0,0,0,1,0,0,0,0,0,0,1,0,0};
    float x,y,a,b;assert(Project(m,d,x,y));
    m[3]=10000;m[7]=-8000;m[15]=3000;
    assert(Project(m,d,a,b)&&a==x&&b==y);
    float behind[]{0,-1,0};assert(!Project(m,behind,x,y));
    float tint[]{.65f,.78f,1.f},rgb[]{.06f,.06f,.06f},restore[3];
    AddEnvironmental(rgb,tint,.20f,0.f,restore);
    assert(rgb[0]==.06f&&rgb[1]==.06f&&rgb[2]==.06f);
    assert(restore[0]==1&&restore[1]==1&&restore[2]==1);
    AddEnvironmental(rgb,tint,.20f,.5f,restore);
    assert(std::abs(rgb[2]-.16f)<.0001f);
    for(int i=0;i<3;++i)assert(std::abs(rgb[i]*restore[i]-.06f)<.0001f);
    float bright[]{.95f,1.2f,0.f};
    AddEnvironmental(bright,tint,.2f,1.f,restore);
    assert(bright[0]==1.f&&bright[1]==1.2f&&bright[2]==.2f);
    assert(std::abs(bright[0]*restore[0]-.95f)<.0001f&&restore[1]==1.f&&restore[2]==0.f);
}
