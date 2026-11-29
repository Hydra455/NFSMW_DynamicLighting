#pragma once
#include <algorithm>
#include <cstdint>
#include <vector>
#include <unordered_map>
#include <unordered_set>

namespace LightSelection {
inline unsigned EffectiveCapacity(unsigned configured,bool compact) {
    return std::min(configured,compact?8u:32u);
}
inline float LinearFade(float distance,float end,float width) {
    return std::clamp((end-distance)/std::max(width,.001f),0.f,1.f);
}
inline float Score(float base,float visibility,float rankWidth) {
    return base+(1.f-visibility)*rankWidth/std::max(visibility,.00001f);
}
inline float RankWeight(float score,float cutoff,float rankWidth,float visibility) {
    return std::min(visibility,LinearFade(score,cutoff,rankWidth));
}
inline float PoseDistance(const float* p,const float* d,const float* refP,const float* refD) {
    float score=0;
    for(unsigned i=0;i<3;++i){float dp=p[i]-refP[i],dd=d[i]-refD[i];score+=dp*dp+16.f*dd*dd;}
    return score;
}
inline float MissingWeight(float age,float hold,float fade) {
    return LinearFade(age,hold+fade,fade);
}
inline float PredictionTime(float age,float frameDelay) {
    return std::clamp(age+frameDelay,0.f,.12f);
}
inline float FlareDepthOffset(float distance) {
    return std::clamp(distance*.002f,.035f,.15f);
}
struct Candidate { uint64_t id; float score; };
struct Slot { uint64_t id; float level; };
// Stable, bounded slots: an outgoing source relinquishes its slot only at zero.
// Sources no longer eligible (out of range/occluded/destroyed) cannot be replayed.
class StableSlots {
    std::vector<Slot> slots;
    bool initialized=false;
public:
    const std::vector<Slot>& Update(const std::vector<Candidate>& candidates,unsigned limit,
                                    float dt,float fadeSeconds,float hysteresis) {
        std::unordered_map<uint64_t,float> scores;
        scores.reserve(candidates.size());
        for(const auto& c:candidates) scores.emplace(c.id,c.score);
        slots.erase(std::remove_if(slots.begin(),slots.end(),[&](const Slot& s){return !scores.count(s.id);}),slots.end());
        if(slots.size()>limit)slots.resize(limit);
        std::unordered_set<uint64_t> incumbent;
        for(const auto& s:slots)incumbent.insert(s.id);
        auto ranked=candidates;
        for(auto& c:ranked)if(incumbent.count(c.id))c.score-=hysteresis;
        auto less=[](const Candidate& a,const Candidate& b){return a.score==b.score?a.id<b.id:a.score<b.score;};
        if(ranked.size()>limit){std::nth_element(ranked.begin(),ranked.begin()+limit,ranked.end(),less);ranked.resize(limit);}
        std::sort(ranked.begin(),ranked.end(),less);
        std::unordered_set<uint64_t> target;
        for(const auto& c:ranked)target.insert(c.id);
        const float step=std::clamp(dt/std::max(fadeSeconds,.001f),0.f,1.f);
        for(auto& s:slots)s.level=std::clamp(s.level+(target.count(s.id)?step:-step),0.f,1.f);
        slots.erase(std::remove_if(slots.begin(),slots.end(),[&](const Slot& s){return s.level<=0&&!target.count(s.id);}),slots.end());
        incumbent.clear();for(const auto& s:slots)incumbent.insert(s.id);
        for(const auto& c:ranked)if(slots.size()<limit&&incumbent.insert(c.id).second)slots.push_back({c.id,initialized?0.f:1.f});
        initialized=true;
        return slots;
    }
};
}
