#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>
#include <cstring>

namespace X360ShaderCatalog {
inline uint32_t Word(const unsigned char* p){uint32_t v;std::memcpy(&v,p,4);return v;}
inline bool VertexVersion(uint32_t v){return v==0xfffe0200u||v==0xfffe0300u;}
inline size_t End(const unsigned char* p,size_t bytes){
    if(bytes<8||!VertexVersion(Word(p)))return 0;
    for(size_t i=4;i+4<=bytes&&i<65536;){
        uint32_t token=Word(p+i);
        if(token==0x0000ffffu)return i+4;
        size_t args=(token&65535u)==65534u?(token>>16)&32767u:(token>>24)&15u;
        if(args>(bytes-i-4)/4)return 0;
        i+=(args+1)*4;
    }
    return 0;
}
template<class Accept> void Scan(const unsigned char* p,size_t bytes,Accept&& accept){
    for(size_t i=0;i+12<=bytes;i+=4){
        if(!VertexVersion(Word(p+i))||(Word(p+i+4)&65535u)!=65534u||Word(p+i+8)!=0x42415443u)continue;
        size_t n=End(p+i,bytes-i);
        if(n)accept(p+i,n);
    }
}
template<class W> uint64_t InstructionHash(const W* p,size_t n){
    if(n<2||!VertexVersion(p[0]))return 0;
    uint64_t h=(14695981039346656037ull^p[0])*1099511628211ull;
    for(size_t i=1;i<n;){
        uint32_t token=p[i];
        if(token==0xffffu)return i+1==n?(h^token)*1099511628211ull:0;
        bool comment=(token&65535u)==65534u;
        size_t args=comment?(token>>16)&32767u:(token>>24)&15u;
        if(args>n-i-1)return 0;
        if(!comment)for(size_t j=0;j<=args;++j)h=(h^p[i+j])*1099511628211ull;
        i+=args+1;
    }
    return 0;
}
}
