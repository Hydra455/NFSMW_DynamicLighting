#pragma once

namespace SkyDiagnostics {
struct ShaderInfo { bool sky=false; uint32_t hash=0; uint32_t samplers=0; };
std::unordered_map<IDirect3DPixelShader9*,ShaderInfo> pixelShaders;
std::unordered_map<IDirect3DVertexShader9*,ShaderInfo> vertexShaders;
ShaderInfo pixel,vertex;
IDirect3DPixelShader9* selectedPixel=nullptr;
IDirect3DVertexShader9* selectedVertex=nullptr;
bool enabled=false,captureEnabled=false,additive=false,readback=true,finished=false;
unsigned maxSky=32,maxAdditive=48,skyCount=0,additiveCount=0,attemptFrame=~0u,skyAttempts=0,additiveAttempts=0;
unsigned captureSeconds=90;
ULONGLONG started=0;
std::wstring folder;
std::unordered_set<uint64_t> savedSky,savedAdditive;
struct Candidate { IDirect3DBaseTexture9* texture; DWORD stage; bool sky; uint32_t ps,vs; unsigned frame; };
std::vector<Candidate> pending,observed;

template<class Shader> ShaderInfo Inspect(Shader* shader) {
    ShaderInfo out;
    UINT bytes=0;
    if(FAILED(shader->GetFunction(nullptr,&bytes))||bytes<8||bytes>262144||bytes%4)return out;
    std::vector<DWORD> code(bytes/4);
    if(FAILED(shader->GetFunction(code.data(),&bytes)))return out;
    out.hash=2166136261u;
    for(DWORD word:code){out.hash^=word;out.hash*=16777619u;}
    for(size_t i=1;i+2<code.size();++i){
        if((code[i]&0xffff)!=0xfffe||code[i+1]!=0x42415443)continue;
        size_t words=(code[i]>>16)&0x7fff;
        if(words<8||i+1+words>code.size())continue;
        const BYTE* table=reinterpret_cast<const BYTE*>(&code[i+2]);
        size_t length=(words-1)*4;
        if(U32(table)!=28)continue;
        uint32_t count=U32(table+12),offset=U32(table+16);
        if(offset>length||count>(length-offset)/20)continue;
        for(uint32_t n=0;n<count;++n){
            const BYTE* entry=table+offset+n*20;
            uint32_t nameOff=U32(entry);
            if(nameOff>=length||!memchr(table+nameOff,0,length-nameOff))continue;
            const char* name=reinterpret_cast<const char*>(table+nameOff);
            if(!_strnicmp(name,"SKY_TEXTURE_MISC_",17)||!_strnicmp(name,"SkyTextureMisc",14)||
               !_stricmp(name,"ffSkyColor")||!_stricmp(name,"ffSkyBlendFactor")||
               !_stricmp(name,"CloudIntensity")||!_stricmp(name,"SKYRGBA")||
               !_stricmp(name,"SKY_DIFFUSESCALE")||!_stricmp(name,"SKYMORPHALPHA"))out.sky=true;
            if(U16(entry+4)==3&&U16(entry+6)<16)out.samplers|=1u<<U16(entry+6);
        }
        break;
    }
    return out;
}
template<class Shader> ShaderInfo Select(Shader* shader,std::unordered_map<Shader*,ShaderInfo>& cache) {
    if(!enabled||!shader)return {};
    auto it=cache.find(shader);
    if(it!=cache.end())return it->second;
    if(cache.size()>=1024)return {};
    shader->AddRef();
    ShaderInfo info=Inspect(shader);
    cache.emplace(shader,info);
    if(info.sky)Log("SkyDiagnostics: found sky shader %08X samplers=%04X",info.hash,info.samplers);
    return info;
}
void Pixel(IDirect3DPixelShader9* s){selectedPixel=s;pixel=Select(s,pixelShaders);}
void Vertex(IDirect3DVertexShader9* s){selectedVertex=s;vertex=Select(s,vertexShaders);}
void Clear(){
    for(auto& item:pixelShaders)item.first->Release();
    for(auto& item:vertexShaders)item.first->Release();
    pixelShaders.clear();vertexShaders.clear();
    selectedPixel=nullptr;selectedVertex=nullptr;pixel={};vertex={};
    for(auto& item:pending)item.texture->Release();
    for(auto& item:observed)item.texture->Release();
    pending.clear();observed.clear();
}
void Init(){
    SkySun::Init();
    captureEnabled=GetPrivateProfileIntW(L"SkyDiagnostics",L"Enabled",0,iniPath.c_str())!=0;
    enabled=captureEnabled||SkySun::enabled;
    additive=GetPrivateProfileIntW(L"SkyDiagnostics",L"CaptureAdditive",0,iniPath.c_str())!=0;
    readback=GetPrivateProfileIntW(L"SkyDiagnostics",L"Readback",1,iniPath.c_str())!=0;
    maxSky=std::clamp(GetPrivateProfileIntW(L"SkyDiagnostics",L"MaxSkyTextures",32,iniPath.c_str()),1u,64u);
    maxAdditive=std::clamp(GetPrivateProfileIntW(L"SkyDiagnostics",L"MaxAdditiveTextures",48,iniPath.c_str()),1u,96u);
    captureSeconds=std::clamp(GetPrivateProfileIntW(L"SkyDiagnostics",L"CaptureSeconds",90,iniPath.c_str()),5u,180u);
    folder=shaderFolder+L"SkyCapture";
    if(captureEnabled&&!CreateDirectoryW(folder.c_str(),nullptr)&&GetLastError()!=ERROR_ALREADY_EXISTS)captureEnabled=false;
    enabled=captureEnabled||SkySun::enabled;
    if(captureEnabled)Log("SkyDiagnostics: automatic capture enabled; output %ls",folder.c_str());
}
struct Format { UINT bits=0,block=0; DWORD flags=0,fourcc=0,r=0,g=0,b=0,a=0; };
Format Describe(D3DFORMAT f){
    switch(f){
        case D3DFMT_DXT1:return {0,8,4,static_cast<DWORD>(f)};
        case D3DFMT_DXT3:case D3DFMT_DXT5:return {0,16,4,static_cast<DWORD>(f)};
        case D3DFMT_A8R8G8B8:return {32,0,0x41,0,0xff0000,0xff00,0xff,0xff000000};
        case D3DFMT_X8R8G8B8:return {32,0,0x40,0,0xff0000,0xff00,0xff,0};
        case D3DFMT_R8G8B8:return {24,0,0x40,0,0xff0000,0xff00,0xff,0};
        case D3DFMT_A8B8G8R8:return {32,0,0x41,0,0xff,0xff00,0xff0000,0xff000000};
        case D3DFMT_X8B8G8R8:return {32,0,0x40,0,0xff,0xff00,0xff0000,0};
        case D3DFMT_R5G6B5:return {16,0,0x40,0,0xf800,0x7e0,0x1f,0};
        case D3DFMT_A1R5G5B5:return {16,0,0x41,0,0x7c00,0x3e0,0x1f,0x8000};
        case D3DFMT_A4R4G4B4:return {16,0,0x41,0,0xf00,0xf0,0xf,0xf000};
        case D3DFMT_A8:return {8,0,2,0,0,0,0,0xff};
        case D3DFMT_L8:return {8,0,0x20000,0,0xff};
        case D3DFMT_A8L8:return {16,0,0x20001,0,0xff,0,0,0xff00};
        default:return {};
    }
}
bool Dump(IDirect3DTexture9* texture,const Candidate& candidate){
    const bool isSky=candidate.sky;
    const DWORD stage=candidate.stage;
    unsigned& count=isSky?skyCount:additiveCount;
    auto& saved=isSky?savedSky:savedAdditive;
    D3DSURFACE_DESC desc{};
    if(FAILED(texture->GetLevelDesc(0,&desc)))return false;
    bool matchCandidate=isSky&&SkySun::CandidateSize(desc);
    bool dumpCandidate=captureEnabled&&readback&&count<(isSky?maxSky:maxAdditive);
    if(!matchCandidate&&!captureEnabled)return false;
    Log("SkyDiagnostics: candidate %s PS=%08X VS=%08X stage=%u %ux%u format=%08X pool=%u usage=%08X frame=%u",isSky?"sky":"additive",candidate.ps,candidate.vs,stage,desc.Width,desc.Height,static_cast<unsigned>(desc.Format),static_cast<unsigned>(desc.Pool),desc.Usage,candidate.frame);
    if((!matchCandidate&&!dumpCandidate)||!desc.Width||!desc.Height||desc.Width>2048||desc.Height>2048||
       (desc.Pool!=D3DPOOL_MANAGED&&desc.Pool!=D3DPOOL_SYSTEMMEM)||
       (desc.Usage&(D3DUSAGE_DYNAMIC|D3DUSAGE_RENDERTARGET|D3DUSAGE_DEPTHSTENCIL)))return false;
    if(!isSky&&(desc.Width<16||desc.Height<16||desc.Width>512||desc.Height>512))return false;
    Format fmt=Describe(desc.Format);
    if(!fmt.bits&&!fmt.block)return false;
    UINT row=fmt.block?((desc.Width+3)/4)*fmt.block:desc.Width*(fmt.bits/8);
    UINT rows=fmt.block?(desc.Height+3)/4:desc.Height;
    D3DLOCKED_RECT lock{};
    HRESULT lockResult=texture->LockRect(0,&lock,nullptr,D3DLOCK_READONLY);
    if(FAILED(lockResult)){
        Log("SkyDiagnostics: %s texture stage=%u %ux%u format=%08X pool=%u lock failed=%08X",isSky?"sky":"additive",stage,desc.Width,desc.Height,static_cast<unsigned>(desc.Format),static_cast<unsigned>(desc.Pool),static_cast<unsigned>(lockResult));
        return false;
    }
    bool valid=lock.pBits&&lock.Pitch>=static_cast<INT>(row);
    std::vector<BYTE> data;
    if(valid){
        data.resize(static_cast<size_t>(row)*rows);
        for(UINT y=0;y<rows;++y)memcpy(data.data()+static_cast<size_t>(y)*row,static_cast<const BYTE*>(lock.pBits)+static_cast<size_t>(y)*lock.Pitch,row);
    }
    texture->UnlockRect(0);
    if(!valid)return false;
    uint64_t hash=14695981039346656037ull;
    for(BYTE byte:data){hash^=byte;hash*=1099511628211ull;}
    hash^=static_cast<uint64_t>(desc.Width)<<32|desc.Height;hash*=1099511628211ull;hash^=static_cast<DWORD>(desc.Format);
    if(matchCandidate)SkySun::Accept(candidate.texture,texture,hash);
    if(!dumpCandidate)return false;
    if(!saved.insert(hash).second)return false;
    DWORD h[32]{};
    h[0]=0x20534444;h[1]=124;h[2]=fmt.block?0x81007:0x100f;h[3]=desc.Height;h[4]=desc.Width;
    h[5]=fmt.block?row*rows:row;h[7]=1;h[19]=32;h[20]=fmt.flags;h[21]=fmt.fourcc;
    h[22]=fmt.bits;h[23]=fmt.r;h[24]=fmt.g;h[25]=fmt.b;h[26]=fmt.a;h[27]=0x1000;
    wchar_t filename[128]{};
    swprintf_s(filename,128,L"%ls_%016llX_%ux%u.dds",isSky?L"sky":L"additive",static_cast<unsigned long long>(hash),desc.Width,desc.Height);
    std::wstring path=folder+L"\\"+filename;
    FILE* f=nullptr;
    if(_wfopen_s(&f,path.c_str(),L"wb")||!f)return false;
    bool ok=fwrite(h,1,sizeof(h),f)==sizeof(h)&&fwrite(data.data(),1,data.size(),f)==data.size();
    if(fclose(f)!=0)ok=false;
    if(!ok){DeleteFileW(path.c_str());return false;}
    ++count;
    Log("SkyDiagnostics: %ls PS=%08X VS=%08X stage=%u format=%08X frame=%u",filename,candidate.ps,candidate.vs,stage,static_cast<unsigned>(desc.Format),candidate.frame);
    return true;
}
void Queue(IDirect3DBaseTexture9* base,DWORD stage,bool sky){
    if(!base)return;
    auto same=[&](const Candidate& c){return c.texture==base&&c.sky==sky;};
    if(pending.size()+observed.size()>=128||std::any_of(pending.begin(),pending.end(),same)||std::any_of(observed.begin(),observed.end(),same)){
        base->Release();return;
    }
    pending.push_back({base,stage,sky,pixel.hash,vertex.hash,frameIndex});
}
void Process(IDirect3DDevice9* device){
    if(!enabled)return;
    if(!pending.empty()){
        auto it=std::find_if(pending.begin(),pending.end(),[](const Candidate& c){return c.sky;});
        if(it==pending.end())it=pending.begin();
        Candidate c=*it;pending.erase(it);
        IDirect3DTexture9* texture=nullptr;
        if(SUCCEEDED(c.texture->QueryInterface(IID_IDirect3DTexture9,reinterpret_cast<void**>(&texture)))&&texture){
            Dump(texture,c);texture->Release();
        }
        observed.push_back(c);
    }
    if(finished&&pending.empty()){
        Log("SkyDiagnostics: capture finished; sky=%u additive=%u",skyCount,additiveCount);
        captureEnabled=false;
        if(!SkySun::enabled){enabled=false;Clear();}
        else finished=false;
    }
    SkySun::Update(device);
}
bool SkyActive(IDirect3DDevice9* d){
    bool matched=false;
    if(pixel.sky){
        IDirect3DPixelShader9* actual=nullptr;
        if(SUCCEEDED(d->GetPixelShader(&actual))&&actual){matched=actual==selectedPixel;actual->Release();}
    }
    if(!matched&&vertex.sky){
        IDirect3DVertexShader9* actual=nullptr;
        if(SUCCEEDED(d->GetVertexShader(&actual))&&actual){matched=actual==selectedVertex;actual->Release();}
    }
    return matched;
}
void Observe(IDirect3DDevice9* d,UINT primitives){
    if(!enabled||(!SkySun::enabled&&finished)||!cfg.enabled)return;
    if(!started){
        if(!MainTarget()||!nativeValid)return;
        started=GetTickCount64();
        Log("SkyDiagnostics: capture started during scene rendering");
    }
    if(captureEnabled&&GetTickCount64()-started>=captureSeconds*1000ull){
        finished=true;
        if(!SkySun::enabled)return;
        captureEnabled=false;
    }
    bool sky=(pixel.sky||vertex.sky)&&(SkySun::enabled||skyCount<maxSky)&&SkyActive(d);
    bool flare=!sky&&captureEnabled&&additive&&additiveCount<maxAdditive&&primitives<=512&&MainTarget();
    if(!sky&&!flare)return;
    if(flare){
        DWORD blend=0,dst=0,src=0,zwrite=0;
        if(FAILED(d->GetRenderState(D3DRS_ALPHABLENDENABLE,&blend))||!blend||
           FAILED(d->GetRenderState(D3DRS_DESTBLEND,&dst))||dst!=D3DBLEND_ONE||
           FAILED(d->GetRenderState(D3DRS_SRCBLEND,&src))||(src!=D3DBLEND_ONE&&src!=D3DBLEND_SRCALPHA)||
           FAILED(d->GetRenderState(D3DRS_ZWRITEENABLE,&zwrite))||zwrite)return;
    }
    if(attemptFrame!=frameIndex){attemptFrame=frameIndex;skyAttempts=additiveAttempts=0;}
    unsigned& attempts=sky?skyAttempts:additiveAttempts;
    if(attempts>=3)return;
    ++attempts;
    UINT mask=sky?(pixel.samplers|0x0fu):1u;
    for(DWORD stage=0;stage<8;++stage){
        if(!(mask&(1u<<stage)))continue;
        IDirect3DBaseTexture9* base=nullptr;
        if(FAILED(d->GetTexture(stage,&base))||!base)continue;
        Queue(base,stage,sky);
    }
}
template<class Call> HRESULT Draw(IDirect3DDevice9* d,UINT primitives,Call&& call){
    Observe(d,primitives);
    if(SkySun::enabled&&SkySun::blended&&(pixel.sky||vertex.sky)&&SkyActive(d))
        return SkySun::Draw(d,true,pixel.samplers|0x0fu,std::forward<Call>(call));
    return call();
}
}
