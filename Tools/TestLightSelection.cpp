#include "../LightSelection.h"
#include <cassert>
#include <cmath>

int main() {
    using namespace LightSelection;
    assert(LinearFade(180,240,60)==1);
    assert(LinearFade(210,240,60)==.5f);
    assert(LinearFade(240,240,60)==0);
    assert(RankWeight(100,100,8,1)==0);
    assert(RankWeight(96,100,8,1)==.5f);
    assert(RankWeight(92,100,8,.3f)==.3f);
    assert(Score(100,.01f,8)>Score(100,.1f,8));
    assert(Score(100,1,8)==100);
    // Both lights converge to zero at a rank crossover before changing slots.
    for(float t=-.01f;t<=.01f;t+=.001f) {
        float a=100+t,b=100-t;
        float visible=RankWeight(std::min(a,b),std::max(a,b),8,1);
        assert(visible<.003f);
    }
    StableSlots slots;
    auto a=slots.Update({{1,10},{2,20}},1,.05f,.2f,4);
    assert(a.size()==1&&a[0].id==1&&a[0].level==1);
    a=slots.Update({{1,12},{2,10}},1,.05f,.2f,4);
    assert(a[0].id==1&&a[0].level==1);
    for(int i=0;i<3;++i){
        a=slots.Update({{1,30},{2,10}},1,.05f,.2f,4);
        assert(a.size()==1&&a[0].id==1&&std::abs(a[0].level-(.75f-i*.25f))<.001f);
    }
    a=slots.Update({{1,30},{2,10}},1,.05f,.2f,4);
    assert(a.size()==1&&a[0].id==2&&a[0].level==0);
    a=slots.Update({{1,30},{2,10}},1,.05f,.2f,4);
    assert(a[0].id==2&&a[0].level==.25f);
    a=slots.Update({},1,.05f,.2f,4);assert(a.empty());
    float p[]{10,20,30},d[]{1,0,0},nearP[]{10.1f,20,30},wrongD[]{-1,0,0};
    assert(PoseDistance(nearP,d,p,d)<PoseDistance(p,wrongD,p,d));
    assert(PoseDistance(p,d,p,d)==0);
    assert(MissingWeight(.1f,.22f,.35f)==1.f);
    assert(std::abs(MissingWeight(.395f,.22f,.35f)-.5f)<.001f);
    assert(MissingWeight(.6f,.22f,.35f)==0.f);
    assert(PredictionTime(.2f,.016f)==.12f);
    assert(std::abs(PredictionTime(0.f,.008f)-.008f)<.0001f);
    assert(FlareDepthOffset(1.f)==.035f);
    assert(FlareDepthOffset(100.f)==.15f);
    StableSlots crossing;
    crossing.Update({{1,10},{2,20}},2,.016f,.18f,4.f);
    const auto& kept=crossing.Update({{1,10},{2,20},{3,15}},2,.016f,.18f,4.f);
    assert(kept.size()==2&&kept[0].id==1&&kept[1].id==2&&kept[1].level<1.f);
    assert(EffectiveCapacity(24,false)==24);
    assert(EffectiveCapacity(24,true)==8);
    assert(EffectiveCapacity(4,true)==4);
    StableSlots camera;
    std::vector<Candidate> dense;
    for(unsigned i=0;i<30;++i)dense.push_back({i,10.f+i*.01f});
    auto initial=camera.Update(dense,24,.016f,.18f,4.f);
    for(unsigned frame=0;frame<120;++frame){
        std::reverse(dense.begin(),dense.end());
        for(auto& c:dense)c.score=10.f+float((c.id+frame)%30)*.01f;
        auto current=camera.Update(dense,24,.016f,.18f,4.f);
        assert(current.size()==24);
        for(unsigned i=0;i<24;++i)assert(current[i].id==initial[i].id&&current[i].level==1.f);
    }
}
