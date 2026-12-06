#include "../X360ShadowLayout.h"
#include <cassert>
#include <cstring>
#include <fstream>
#include <iterator>
#include <set>
#include <iostream>
int main(int argc,char** argv){
    const uint32_t unknown[]{0xffff0300u,0xffffu};
    assert(X360ShadowLayout::Register(unknown,2)==-1);
    if(argc==1)return 0;
    std::set<uint64_t> seen;
    for(int file=1;file<argc;++file){
        std::ifstream f(argv[file],std::ios::binary);
        std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(f)),{});
        for(size_t offset=0;offset+12<=bytes.size();offset+=4){
            uint32_t v=0;std::memcpy(&v,bytes.data()+offset,4);if(v!=0xffff0300u)continue;
            std::vector<uint32_t> code((bytes.size()-offset)/4);std::memcpy(code.data(),bytes.data()+offset,code.size()*4);
            size_t i=1;
            for(;i<code.size()&&code[i]!=0xffffu;){
                uint32_t t=code[i];size_t args=(t&65535u)==65534u?(t>>16)&32767u:(t>>24)&15u;
                if(args>code.size()-i-1){i=code.size();break;}i+=args+1;
            }
            if(i==code.size())continue;code.resize(i+1);
            int reg=X360ShadowLayout::Register(code.data(),code.size());if(reg<0)continue;
            unsigned reads=0;
            for(size_t j=1;j+1<code.size();){
                uint32_t t=code[j];size_t n=(t&65535u)==65534u?(t>>16)&32767u:(t>>24)&15u;
                if(t==0x02000023u&&code[j+2]==(0xa0000000u|static_cast<unsigned>(reg)))++reads;
                j+=n+1;
            }
            assert(reads==1);seen.insert(X360Composite::Identify(code.data(),code.size()));
        }
    }
    assert(seen.size()==sizeof(X360ShadowLayout::layouts)/sizeof(X360ShadowLayout::layouts[0]));
    std::cout<<"Verified "<<seen.size()<<" X360 shadow receiver variants\n";
}
