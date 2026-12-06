#pragma once
#include "X360Composite.h"
namespace X360ShadowLayout {
struct Entry{uint64_t id;int reg;};
inline constexpr Entry layouts[]{
    {0xdee2bf7b5739d7eeull,13},{0xb035f91699943d46ull,4},
    {0x488e896542d9a033ull,26},{0x52f412e036651cc4ull,26},
    {0x6dd68c587ec4a033ull,26},{0x6df359d6a3241844ull,28},
    {0x7e7934aa439a358dull,26},{0x080f1012cf7373ecull,26},
    {0x08a50f102ae51cc4ull,26},{0x9049751cbc944603ull,26},
    {0xc0a910f6e275f36full,26},{0xd8b29f7cc528c53bull,30},
    {0xe429ac3d93251cc4ull,26},{0x719facda5f108ec4ull,4},
    {0x856dcc76d2ff49bdull,9},{0x65d2c7334df575d0ull,5},
    {0xbb29e0264417dbbfull,10},{0xbecc3582ddabf0c0ull,4},
    {0x677b7e1060e88ea3ull,10},{0x6aaf7331f3af6472ull,8}
};
template<class W> int Register(const W* code,size_t count){
    const uint64_t id=X360Composite::Identify(code,count);
    for(auto e:layouts)if(e.id==id)return e.reg;
    return -1;
}
}
