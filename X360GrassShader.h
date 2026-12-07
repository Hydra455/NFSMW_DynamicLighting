#pragma once
#include <cstdint>
#include <vector>
#include <initializer_list>
#include <cstddef>
#include "X360Composite.h"
#include "X360ShaderCatalog.h"

namespace X360GrassShader {
inline constexpr unsigned Slots=6, First=220, Registers=Slots*3+1;
inline constexpr unsigned PixelFirst=180;
// Limit the RGB contribution, not the native grass color. Preserve hue and
// low-energy falloff; overlapping lights cannot exceed helper.w.
template<class Emit> void LimitEnergy(Emit emit){
    emit(11,{0x8001001bu,0x80000019u,0x80550019u});
    emit(11,{0x8001001bu,0x8000001bu,0x80aa0019u});
    emit(11,{0x8001001bu,0x8000001bu,0x80ff001du});
    emit(11,{0x8001001bu,0x8000001bu,0x80aa001du});
    emit(6,{0x8001001bu,0x8000001bu});
    emit(5,{0x8001001bu,0x8000001bu,0x80ff001du});
    emit(5,{0x80070019u,0x80e40019u,0x8000001bu});
}
inline bool KnownVertex(uint64_t id){
    switch(id){
        case 0xe7ddbccc5ec4b493ull:case 0x278fc8706984b493ull:case 0x5051a15284b53587ull:
        case 0xfe4581f074288f03ull:case 0x8c183fe7841a32d9ull:case 0x3f12f7007377f583ull:
        case 0x3503510d9d37f583ull:case 0x0eaa186a44925264ull:case 0x619422fc1da6dbd4ull:
        case 0x7e7551d436b4b87eull:return true;
        default:return false;
    }
}
// Only the verified grass COLOR1 calculation is modified; the native shell
// position, opacity, texture coordinates, fog and shadow instructions remain.
template<class W> bool Build(const std::vector<W>& original,std::vector<W>& output){
    if(original.size()<2||original[0]!=0xfffe0300u)return false;
    size_t match=0;unsigned matches=0;
    for(size_t i=1;i<original.size();){
        uint32_t t=original[i];if(t==0xffffu){if(i+1!=original.size())return false;break;}
        bool comment=(t&65535u)==65534u;size_t n=comment?(t>>16)&32767u:(t>>24)&15u;
        if(n>original.size()-i-1)return false;
        if(!comment){
            if(t==0x03000005u&&original[i+1]==0xe00f0002u&&original[i+3]==0xa0e4000du){match=i;++matches;}
            for(size_t j=1;j<=n;++j){if((t&65535u)==81u&&j>1)break;uint32_t a=original[i+j];if((a&0xf0000000u)==0x80000000u&&(a&2047u)>=24u)return false;if((a&0xf0000000u)==0xa0000000u&&(a&2047u)>=First)return false;}
        }
        i+=n+1;
    }
    if(matches!=1||original.back()!=0xffffu)return false;
    output.assign(original.begin(),original.begin()+match+4);output[match+1]=0x800f0018u;
    auto emit=[&](unsigned op,std::initializer_list<uint32_t> args){output.push_back((static_cast<W>(args.size())<<24)|op);for(auto a:args)output.push_back(a);};
    auto c=[](unsigned n,unsigned sw=0xe4){return 0xa0000000u|(sw<<16)|n;};
    constexpr unsigned helper=First+Slots*3;
    emit(1,{0x800f001du,c(helper)}); // helper in a temporary; one constant register per instruction
    emit(1,{0x80070019u,0x8055001du}); // sum = zero
    for(unsigned i=0;i<Slots;++i){
        unsigned p=First+i*3;
        emit(2,{0x8007001au,0x90e40000u,c(p)|0x01000000u}); // ray = vertex - light
        emit(8,{0x8001001bu,0x80e4001au,0x80e4001au});
        emit(11,{0x8002001bu,0x8000001bu,c(helper,0xaa)}); // max(d2, epsilon)
        emit(7,{0x8002001bu,0x8055001bu}); // rsq
        emit(5,{0x8001001bu,0x8000001bu,0x8055001bu}); // distance, as on the road
        emit(5,{0x8007001au,0x80e4001au,0x8055001bu});
        emit(8,{0x8004001bu,0x80e4001au,c(p+2)});
        emit(2,{0x8004001bu,0x80aa001bu,c(p+2,0xff)|0x01000000u});
        emit(5,{0x8014001bu,0x80aa001bu,c(p+1,0xff)}); // cone
        emit(5,{0x8004001bu,0x80aa001bu,0x80aa001bu}); // squared cone falloff
        emit(4,{0x8011001bu,0x8100001bu,c(p,0xff),0x8000001du}); // attenuation
        emit(5,{0x8001001bu,0x8000001bu,0x8000001bu});
        emit(5,{0x8001001bu,0x8000001bu,0x80aa001bu});
        emit(4,{0x80070019u,0x8000001bu,c(p+1),0x80e40019u});
    }
    LimitEnergy(emit);
    emit(2,{0xe0070002u,0x80e40018u,0x80e40019u});
    emit(1,{0xe0080002u,0x80e40018u});
    output.insert(output.end(),original.begin()+match+4,original.end());return true;
}
// Keep the native grass vertex shader, exporting the original unextruded
// position through an unused interpolator. This avoids lighting only the
// corners of large ground triangles and preserves native shell geometry.
template<class W> bool BuildVertex(const std::vector<W>& original,std::vector<W>& output){
    std::vector<W> validation;if(!Build(original,validation))return false;
    size_t after=0;
    for(size_t i=1;i<original.size()-1;){
        uint32_t t=original[i];bool comment=(t&65535u)==65534u;size_t n=comment?(t>>16)&32767u:(t>>24)&15u;
        if(!comment&&(t&65535u)==31u){if(n!=2||original[i+1]==0x80070005u||original[i+2]==0xe007000au||((original[i+2]&0xf00007ffu)==0xe000000au))return false;after=i+n+1;}
        i+=n+1;
    }
    if(!after)return false;
    output.assign(original.begin(),original.end()-1);
    output.insert(output.begin()+after,{0x0200001fu,0x80070005u,0xe007000au});
    output.insert(output.end(),{0x02000001u,0xe007000au,0x90e40000u,0xffffu});return true;
}
inline bool KnownPixel(uint64_t id){
    switch(id){
        case 0x080f1012cf7373ecull:case 0x6dd68c587ec4a033ull:case 0x488e896542d9a033ull:
        case 0x7e7934aa439a358dull:case 0x6df359d6a3241844ull:case 0xd8b29f7cc528c53bull:
        case 0x52f412e036651cc4ull:case 0xe429ac3d93251cc4ull:case 0x08a50f102ae51cc4ull:
        case 0xc0a910f6e275f36full:case 0x9049751cbc944603ull:return true;
        default:return false;
    }
}
template<class W> bool BuildPixel(const std::vector<W>& original,std::vector<W>& output){
    if(!KnownPixel(X360Composite::Identify(original.data(),original.size())))return false;
    size_t after=0,sample=0,rgb=0;unsigned writes=0,conditional=0;
    for(size_t i=1;i<original.size()-1;){
        uint32_t t=original[i];bool comment=(t&65535u)==65534u;size_t n=comment?(t>>16)&32767u:(t>>24)&15u;
        if(!comment){
            if((t&65535u)==31u){if(original[i+1]==0x80070005u||((original[i+2]&0xf00007ffu)==0x90000009u))return false;after=i+n+1;}
            if((t&65535u)==40u||(t&65535u)==41u)++conditional;
            if((t&65535u)==43u&&conditional)--conditional;
            if(!conditional&&!sample&&(t&65535u)==66u&&n==3&&original[i+3]==0xa0e40800u)sample=i;
            if(n&&original[i+1]==0x80070800u){rgb=i;++writes;}
        }
        i+=n+1;
    }
    if(!after||!sample||writes!=1||sample>=rgb)return false;
    output.assign(original.begin(),original.begin()+after);
    auto emit=[&](unsigned op,std::initializer_list<uint32_t> args){output.push_back((static_cast<W>(args.size())<<24)|op);for(auto a:args)output.push_back(a);};
    auto c=[](unsigned n,unsigned sw=0xe4){return 0xa0000000u|(sw<<16)|n;};
    emit(31,{0x80070005u,0x90070009u});
    output.insert(output.end(),original.begin()+after,original.begin()+sample+4);
    emit(1,{0x8007001cu,0x80e40000u|(original[sample+1]&2047u)}); // save diffuse texture RGB
    output.insert(output.end(),original.begin()+sample+4,original.end()-1);
    // Redirect only the native RGB output; its separate alpha write is untouched.
    output[rgb+1+3+3]=0x80070018u;
    constexpr unsigned helper=PixelFirst+Slots*3;
    emit(1,{0x800f001du,c(helper)});
    emit(1,{0x80070019u,0x8055001du});
    for(unsigned i=0;i<Slots;++i){
        unsigned p=PixelFirst+i*3;
        emit(2,{0x8007001au,0x90e40009u,c(p)|0x01000000u});
        emit(8,{0x8001001bu,0x80e4001au,0x80e4001au});
        emit(11,{0x8002001bu,0x8000001bu,c(helper,0xaa)});
        emit(7,{0x8002001bu,0x8055001bu});
        emit(5,{0x8001001bu,0x8000001bu,0x8055001bu});
        emit(5,{0x8007001au,0x80e4001au,0x8055001bu});
        emit(8,{0x8004001bu,0x80e4001au,c(p+2)});
        emit(2,{0x8004001bu,0x80aa001bu,c(p+2,0xff)|0x01000000u});
        emit(5,{0x8014001bu,0x80aa001bu,c(p+1,0xff)});
        emit(5,{0x8004001bu,0x80aa001bu,0x80aa001bu});
        emit(4,{0x8011001bu,0x8100001bu,c(p,0xff),0x8000001du});
        emit(5,{0x8001001bu,0x8000001bu,0x8000001bu});
        emit(5,{0x8001001bu,0x8000001bu,0x80aa001bu});
        emit(4,{0x80070019u,0x8000001bu,c(p+1),0x80e40019u});
    }
    emit(5,{0x80070019u,0x80e40019u,0x80e4001cu}); // preserve native grass albedo
    LimitEnergy(emit);
    emit(2,{0x80070800u,0x80e40019u,0x80e40018u});
    output.push_back(0xffffu);return true;
}
}
