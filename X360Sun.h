#pragma once
namespace X360Sun {
inline constexpr GUID tag{0x49fb5312,0xbc8b,0x4ab1,{0xb7,0xf5,0x13,0x44,0xd3,0x20,0x66,0x0e}};
inline constexpr uint64_t hashes[]{0x3f9fc8aadde4ca7eull,0xb893621a50310c8eull,0x22ba4b3a77627d1eull,0xf3ceb108192a83d3ull,0x434d918d5c66f7a6ull};
inline unsigned active=0;
inline IDirect3DTexture9* blank=nullptr;
inline bool Matches(IDirect3DBaseTexture9* base){
    if(!base||base->GetType()!=D3DRTYPE_TEXTURE)return false;
    auto* tex=static_cast<IDirect3DTexture9*>(base);
    DWORD yes=0,bytes=sizeof(yes);
    if(SUCCEEDED(tex->GetPrivateData(tag,&yes,&bytes))&&bytes==sizeof(yes))return yes!=0;
    D3DSURFACE_DESC d{};
    if(SUCCEEDED(tex->GetLevelDesc(0,&d))&&d.Width==d.Height&&(d.Width==128||d.Width==256)&&d.Format==D3DFMT_A8R8G8B8&&
       !(d.Usage&(D3DUSAGE_RENDERTARGET|D3DUSAGE_DYNAMIC))){
        D3DLOCKED_RECT lock{};
        if(SUCCEEDED(tex->LockRect(0,&lock,nullptr,D3DLOCK_READONLY))){
            if(lock.pBits&&lock.Pitch>=static_cast<INT>(d.Width*4)){
                uint64_t h=14695981039346656037ull;
                for(UINT y=0;y<d.Height;++y){
                    const auto* p=static_cast<const BYTE*>(lock.pBits)+size_t(y)*lock.Pitch;
                    for(UINT x=0;x<d.Width*4;++x)h=(h^p[x])*1099511628211ull;
                }
                h=(h^((uint64_t(d.Width)<<32)|d.Height))*1099511628211ull;h^=d.Format;
                for(auto key:hashes)if(h==key){yes=1;break;}
            }
            tex->UnlockRect(0);
        }
    }
    tex->SetPrivateData(tag,&yes,sizeof(yes),0);
    return yes!=0;
}
inline void Observe(DWORD stage,IDirect3DBaseTexture9* texture){
    if(!x360Active||stage>=16)return;
    if(Matches(texture))active|=1u<<stage;else active&=~(1u<<stage);
}
inline void Clear(){active=0;if(blank)blank->Release();blank=nullptr;}
inline bool Ensure(IDirect3DDevice9* d){
    if(blank)return true;
    IDirect3DTexture9* t=nullptr;
    if(FAILED(d->CreateTexture(1,1,1,0,D3DFMT_A8R8G8B8,D3DPOOL_MANAGED,&t,nullptr))||!t)return false;
    D3DLOCKED_RECT lock{};
    if(FAILED(t->LockRect(0,&lock,nullptr,0))){t->Release();return false;}
    bool ok=lock.pBits&&lock.Pitch>=4;
    if(ok)memset(lock.pBits,0,4);
    if(FAILED(t->UnlockRect(0)))ok=false;
    if(!ok){t->Release();return false;}
    blank=t;return true;
}
struct Scope{
    IDirect3DDevice9* device;
    unsigned changed=0;
    IDirect3DBaseTexture9* saved[16]{};
    explicit Scope(IDirect3DDevice9* d):device(d){
        if(!x360Active||!active||!NativeHeadlights::SunHidden()||!Ensure(d))return;
        unsigned bits=active;
        for(unsigned i=0;bits&&i<16;++i){
            if(!(bits&(1u<<i)))continue;bits&=~(1u<<i);
            IDirect3DBaseTexture9* tex=nullptr;
            if(FAILED(d->GetTexture(i,&tex))||!tex)continue;
            if(Matches(tex)&&SUCCEEDED(d->SetTexture(i,blank))){saved[i]=tex;changed|=1u<<i;}
            else tex->Release();
        }
    }
    ~Scope(){for(unsigned i=0;changed&&i<16;++i)if(changed&(1u<<i)){device->SetTexture(i,saved[i]);saved[i]->Release();changed&=~(1u<<i);}}
    Scope(const Scope&)=delete;
    Scope& operator=(const Scope&)=delete;
};
}
