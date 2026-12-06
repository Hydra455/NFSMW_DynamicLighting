#include "../X360Composite.h"
#include <cassert>
#include <cstring>
#include <fstream>
#include <iterator>
#include <iostream>
int main(int argc,char** argv){
    if(argc!=2)return 0;
    std::ifstream f(argv[1],std::ios::binary);
    std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(f)),{});
    unsigned matched=0;
    for(size_t offset=0;offset+12<=bytes.size();offset+=4){
        uint32_t v=0;std::memcpy(&v,bytes.data()+offset,4);
        if(v!=0xffff0300u)continue;
        std::vector<uint32_t> code((bytes.size()-offset)/4);std::memcpy(code.data(),bytes.data()+offset,code.size()*4);
        size_t i=1;
        for(;i<code.size()&&code[i]!=0xffffu;){
            uint32_t t=code[i];size_t args=(t&65535u)==65534u?(t>>16)&32767u:(t>>24)&15u;
            if(args>code.size()-i-1){i=code.size();break;}i+=args+1;
        }
        if(i==code.size())continue;
        code.resize(i+1);
        const auto id=X360Composite::Identify(code.data(),code.size());
        if(id!=X360Composite::HDR&&id!=X360Composite::Combined)continue;
        std::vector<uint32_t> out;
        assert(X360Composite::Extend(code.data(),code.size(),out));
        assert(out.back()==0xffffu);
        assert(out.size()==code.size()+(id==X360Composite::HDR?7:4));
        ++matched;
    }
    assert(matched==2);std::cout<<"Both X360 composite variants verified\n";
}
