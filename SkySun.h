#pragma once

namespace SkySun {
constexpr uint64_t TargetHash=0x9F8FE782CAEFCBB0ull;
constexpr UINT Side=256;
bool enabled=false,loaded=false,attempted=false,customDay=false;
std::vector<BYTE> day,night;
std::vector<IDirect3DBaseTexture9*> originals;
IDirect3DTexture9* blended=nullptr;
UINT levels=1;
int blendStep=-1;
unsigned replacedDraws=0;
void Clear(){
    for(auto* t:originals)t->Release();
    originals.clear();
    if(blended)blended->Release();
    blended=nullptr;blendStep=-1;attempted=false;
}
bool Load(const wchar_t* name,std::vector<BYTE>& pixels){
    FILE* f=nullptr;
    std::wstring path=shaderFolder+L"SkySun\\"+name;
    if(_wfopen_s(&f,path.c_str(),L"rb")||!f)return false;
    BYTE h[128]{};
    bool ok=fread(h,1,sizeof(h),f)==sizeof(h)&&U32(h)==0x20534444&&U32(h+4)==124&&
        U32(h+12)==Side&&U32(h+16)==Side&&U32(h+76)==32&&U32(h+80)==0x41&&
        U32(h+84)==0&&U32(h+88)==32&&U32(h+92)==0xff0000&&U32(h+96)==0xff00&&
        U32(h+100)==0xff&&U32(h+104)==0xff000000;
    if(ok){
        pixels.resize(Side*Side*4);
        ok=fread(pixels.data(),1,pixels.size(),f)==pixels.size()&&fgetc(f)==EOF&&!ferror(f);
    }
    fclose(f);
    if(!ok)pixels.clear();
    return ok;
}
void Init(){
    enabled=NativeTOD::skySunEnabled;
    if(!enabled)return;
    loaded=Load(L"Sun_Day.dds",day)&&Load(L"Sun_Night.dds",night);
    if(!loaded){enabled=false;Log("SkySun: missing or invalid DDS; original sky retained");return;}
    uint64_t hash=14695981039346656037ull;
    for(BYTE b:day){hash^=b;hash*=1099511628211ull;}
    hash^=static_cast<uint64_t>(Side)<<32|Side;hash*=1099511628211ull;hash^=D3DFMT_A8R8G8B8;
    customDay=hash!=TargetHash;
    Log("SkySun: day/night textures loaded; matching captured sky texture %016llX",static_cast<unsigned long long>(TargetHash));
}
bool CandidateSize(const D3DSURFACE_DESC& desc){
    return enabled&&loaded&&desc.Width==Side&&desc.Height==Side&&desc.Format==D3DFMT_A8R8G8B8;
}
void Accept(IDirect3DBaseTexture9* base,IDirect3DTexture9* texture,uint64_t hash){
    if(!enabled||!loaded||hash!=TargetHash||!base||!texture||originals.size()>=8)return;
    if(std::find(originals.begin(),originals.end(),base)!=originals.end())return;
    UINT n=texture->GetLevelCount();
    if(!n||n>9||(!originals.empty()&&n!=levels))return;
    if(originals.empty())levels=n;
    base->AddRef();originals.push_back(base);
    Log("SkySun: matched captured texture; mip levels=%u",levels);
}
void Update(IDirect3DDevice9* d){
    if(!enabled||!loaded||originals.empty()||!NativeTOD::AppearanceReady())return;
    int step=static_cast<int>(std::clamp(NativeTOD::appearance.skySunBlend,0.f,1.f)*255.f+.5f);
    if(!step&&!customDay){blendStep=0;return;}
    if(step==blendStep&&blended)return;
    if(!blended){
        if(attempted)return;
        attempted=true;
        if(FAILED(d->CreateTexture(Side,Side,levels,0,D3DFMT_A8R8G8B8,D3DPOOL_MANAGED,&blended,nullptr))||!blended){
            Log("SkySun: replacement texture allocation failed; original retained");return;
        }
    }
    std::vector<BYTE> pixels(day.size());
    for(size_t i=0;i<pixels.size();++i)pixels[i]=static_cast<BYTE>((day[i]*(255-step)+night[i]*step+127)/255);
    UINT w=Side,h=Side;
    bool valid=true;
    for(UINT level=0;level<levels&&valid;++level){
        D3DLOCKED_RECT lock{};
        if(FAILED(blended->LockRect(level,&lock,nullptr,0))){valid=false;break;}
        valid=lock.pBits&&lock.Pitch>=static_cast<INT>(w*4);
        if(valid)for(UINT y=0;y<h;++y)memcpy(static_cast<BYTE*>(lock.pBits)+static_cast<size_t>(lock.Pitch)*y,pixels.data()+static_cast<size_t>(w)*y*4,w*4);
        if(FAILED(blended->UnlockRect(level)))valid=false;
        if(!valid||level+1>=levels)break;
        UINT nw=std::max(1u,w/2),nh=std::max(1u,h/2);
        std::vector<BYTE> next(static_cast<size_t>(nw)*nh*4);
        for(UINT y=0;y<nh;++y)for(UINT x=0;x<nw;++x)for(UINT c=0;c<4;++c){
            unsigned sum=0;
            for(UINT dy=0;dy<2;++dy)for(UINT dx=0;dx<2;++dx)sum+=pixels[(static_cast<size_t>(std::min(h-1,y*2+dy))*w+std::min(w-1,x*2+dx))*4+c];
            next[(static_cast<size_t>(y)*nw+x)*4+c]=static_cast<BYTE>((sum+2)/4);
        }
        pixels.swap(next);w=nw;h=nh;
    }
    if(!valid){blendStep=-1;blended->Release();blended=nullptr;Log("SkySun: replacement update failed; original retained");return;}
    if(blendStep<0||step==255||step/32!=blendStep/32)Log("SkySun: texture blend %.3f",step/255.f);
    blendStep=step;
}
template<class Call> HRESULT Draw(IDirect3DDevice9* d,bool sky,uint32_t mask,Call&& call){
    if(!sky||!enabled||!blended||blendStep<0||(!blendStep&&!customDay)||!NativeTOD::AppearanceReady()||originals.empty())return call();
    IDirect3DBaseTexture9* saved[8]{};
    bool swapped=false;
    for(DWORD stage=0;stage<8;++stage){
        if(!(mask&(1u<<stage)))continue;
        IDirect3DBaseTexture9* base=nullptr;
        if(FAILED(d->GetTexture(stage,&base))||!base)continue;
        if(std::find(originals.begin(),originals.end(),base)!=originals.end()&&SUCCEEDED(d->SetTexture(stage,blended))){
            saved[stage]=base;swapped=true;
        }else base->Release();
    }
    HRESULT hr=call();
    for(DWORD stage=0;stage<8;++stage)if(saved[stage]){d->SetTexture(stage,saved[stage]);saved[stage]->Release();}
    if(swapped&&SUCCEEDED(hr)){
        if(replacedDraws++==0)Log("SkySun: first matched sky draw replaced");
    }
    return hr;
}
}
