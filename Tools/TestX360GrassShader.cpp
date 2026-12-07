#include "../X360GrassShader.h"
#include "../X360ShaderCatalog.h"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iterator>
// SM3 arithmetic instructions must use a single constant register read port.
static void CheckConstantReads(const std::vector<uint32_t>& code){
    for(size_t i=1;i<code.size()-1;){uint32_t t=code[i];unsigned op=t&65535u;size_t n=op==65534u?(t>>16)&32767u:(t>>24)&15u;assert(n<=code.size()-i-1);
        if(op>=1&&op<=19&&n>=2){int reg=-1;for(size_t k=2;k<=n;++k){uint32_t a=code[i+k];if((a&0xf0001800u)!=0xa0000000u)continue;int index=a&2047u;if(index<180)continue;assert(reg<0||reg==index);reg=index;}}
        i+=n+1;
    }
}
int main(int argc,char** argv){
    assert(argc==2);std::ifstream in(argv[1],std::ios::binary);
    std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(in)),{});
    unsigned matched=0;
    X360ShaderCatalog::Scan(bytes.data(),bytes.size(),[&](const unsigned char* p,size_t n){
        std::vector<uint32_t> input(n/4),output;std::memcpy(input.data(),p,n);
        if(!X360GrassShader::BuildVertex(input,output))return;
        assert(X360GrassShader::KnownVertex(X360ShaderCatalog::InstructionHash(input.data(),input.size())));
        assert(X360ShaderCatalog::InstructionHash(output.data(),output.size()));
        std::vector<uint32_t> fallback;assert(X360GrassShader::Build(input,fallback));CheckConstantReads(fallback);
        assert(output.size()>input.size());++matched;
    });
    assert(matched==15);std::printf("Verified %u native grass vertex variants\n",matched);
    unsigned pixels=0;
    for(size_t offset=0;offset+8<=bytes.size();offset+=4){
        if(X360ShaderCatalog::Word(bytes.data()+offset)!=0xffff0300u)continue;
        size_t end=offset+4;
        for(;end+4<=bytes.size();){uint32_t t=X360ShaderCatalog::Word(bytes.data()+end);if(t==0xffffu)break;size_t n=(t&65535u)==65534u?(t>>16)&32767u:(t>>24)&15u;end+=(n+1)*4;}
        if(end+4>bytes.size())continue;
        std::vector<uint32_t> input((end+4-offset)/4),output;std::memcpy(input.data(),bytes.data()+offset,input.size()*4);
        if(!X360GrassShader::BuildPixel(input,output))continue;
        assert(X360Composite::Identify(output.data(),output.size()));
        CheckConstantReads(output);
        unsigned rgb=0,alpha=0;for(size_t i=1;i<output.size()-1;){uint32_t t=output[i];size_t n=(t&65535u)==65534u?(t>>16)&32767u:(t>>24)&15u;if((t&65535u)!=65534u&&n){rgb+=output[i+1]==0x80070800u;alpha+=output[i+1]==0x80080800u;}i+=n+1;}
        assert(rgb==1&&alpha==1);++pixels;
    }
    std::fprintf(stderr,"Verified %u native grass pixel variants\n",pixels);assert(pixels==15);
}
