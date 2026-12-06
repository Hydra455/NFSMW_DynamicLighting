#include "../X360ShaderCatalog.h"
#include <cassert>
#include <fstream>
#include <iterator>
#include <iostream>
int main(int argc,char** argv){
    using namespace X360ShaderCatalog;
    const uint32_t plain[]{0xfffe0300,0x02000001,0x800f0000,0x90e40000,0x0000ffff};
    const uint32_t withComment[]{0xfffe0300,0x0002fffe,0x42415443,0x0000ffff,0x02000001,0x800f0000,0x90e40000,0x0000ffff};
    assert(InstructionHash(plain,5)==InstructionHash(withComment,8));
    assert(!InstructionHash(withComment,7));
    assert(End(reinterpret_cast<const unsigned char*>(withComment),sizeof(withComment))==sizeof(withComment));
    for(int i=1;i<argc;++i){
        std::ifstream f(argv[i],std::ios::binary);
        std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(f)),{});
        unsigned count=0;
        Scan(bytes.data(),bytes.size(),[&](const unsigned char* p,size_t n){
            std::vector<uint32_t> code(n/4);std::memcpy(code.data(),p,n);
            assert(InstructionHash(code.data(),code.size()));
            ++count;
        });
        assert(count);std::cout<<argv[i]<<": "<<count<<" vertex shaders\n";
    }
}
