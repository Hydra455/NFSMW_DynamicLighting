#pragma once
#include <cstdint>
#include <cstddef>
#include <vector>
namespace X360Composite {
inline constexpr uint64_t HDR=0x0d18112afc985090ull,Combined=0xb4680a6338448e19ull;
template<class W> uint64_t Identify(const W* p,size_t n,size_t* last=nullptr){
    if(n<2||p[0]!=0xffff0300u)return 0;
    uint64_t h=(14695981039346656037ull^p[0])*1099511628211ull;
    for(size_t i=1;i<n;){
        uint32_t t=p[i];if(t==0xffffu)return i+1==n?(h^t)*1099511628211ull:0;
        bool comment=(t&65535u)==65534u;
        size_t args=comment?(t>>16)&32767u:(t>>24)&15u;
        if(args>n-i-1)return 0;
        if(!comment){if(last)*last=i;for(size_t j=0;j<=args;++j)h=(h^p[i+j])*1099511628211ull;}
        i+=args+1;
    }
    return 0;
}
template<class W> bool Extend(const W* p,size_t n,std::vector<W>& out){
    size_t last=0;uint64_t id=Identify(p,n,&last);
    if(id!=HDR&&id!=Combined)return false;
    const bool alpha=id==HDR;
    const uint32_t expected=alpha?0x800f0800u:0x80070800u;
    if(last+2>=n||p[last+1]!=expected||p[last]!=(alpha?0x02000001u:0x04000004u))return false;
    // Both verified programs end with a single RGB write; r31 and c31 are unused.
    out.assign(p,p+n-1);
    out[last+1]=static_cast<W>(alpha?0x800f001fu:0x8007001fu);
    out.insert(out.end(),{0x03000005u,0x80070800u,0x80e4001fu,0xa0e4001fu});
    if(alpha)out.insert(out.end(),{0x02000001u,0x80080800u,0x80e4001fu});
    out.push_back(0xffffu);return true;
}
}
