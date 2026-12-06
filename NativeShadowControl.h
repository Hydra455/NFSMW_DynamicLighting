#pragma once
#include "X360ShadowLayout.h"

namespace NativeShadows {
struct Variant {
    IDirect3DPixelShader9* replacement=nullptr;
    UINT strength=0;
    bool overlay=false;
    int x360Reg=-1;
    bool x360Screen=false;
};
std::unordered_map<IDirect3DPixelShader9*,Variant> variants;
std::unordered_set<uint32_t> overlayHashes;
uint32_t Hash(const DWORD* code,size_t n) {
    uint32_t hash=2166136261u;
    for(size_t i=0;i<n;++i) {hash^=code[i];hash*=16777619u;}
    return hash;
}
void DiscoverOverlays() {
    overlayHashes.clear();
    HMODULE module=GetModuleHandleW(nullptr);
    HRSRC resource=FindResourceW(module,L"IDI_SHADOW_CG_FX",RT_RCDATA);
    if(!resource)return;
    auto data=static_cast<const BYTE*>(LockResource(LoadResource(module,resource)));
    size_t bytes=SizeofResource(module,resource);
    if(!data)return;
    for(size_t i=0;i+8<=bytes;i+=4) {
        DWORD version=U32(data+i);
        if(version!=0xffff0101&&version!=0xffff0200&&version!=0xffff0300)continue;
        size_t j=i+4;
        bool ended=false;
        while(j+4<=bytes&&j-i<65536) {
            DWORD token=U32(data+j);
            if(token==0x0000ffff) {ended=true;break;}
            size_t words=0;
            DWORD op=token&0xffff;
            if(op==0xfffe)words=(token>>16)&0x7fff;
            else if(version!=0xffff0101)words=(token>>24)&15;
            else {
                switch(op) {
                    case 81:words=5;break;
                    case 66:words=1;break;
                    case 1:words=2;break;
                    case 2:case 3:case 5:case 8:case 9:words=3;break;
                    case 4:case 18:words=4;break;
                    default:words=bytes;break;
                }
            }
            if(words>(bytes-j-4)/4)break;
            j+=(1+words)*4;
        }
        if(!ended)continue;
        std::vector<DWORD> code((j-i)/4+1);
        memcpy(code.data(),data+i,code.size()*4);
        overlayHashes.insert(Hash(code.data(),code.size()));
    }
    Log("NightShadows: named shadow overlay shader candidates=%zu",overlayHashes.size());
}

bool Night() {
    if(!cfg.enabled)return false;
    if(cfg.disableShadowsAlways)return true;
    if(x360Active){
        if(NativeTOD::IsFrontend())return false;
        return cfg.disableShadowsAtNight&&(cfg.forceNight||
            (NativeTOD::clockValid?IsNightClock(NativeTOD::lastGameTime):shadowNight));
    }
    return cfg.disableShadowsAtNight&&(cfg.forceNight||shadowNight);
}

using SceneRenderFn=void (__cdecl*)();
SceneRenderFn originalSceneRender=nullptr;
int* nativeShadowDetail=nullptr;
unsigned nativeLevelScopes=0;
int lastConfiguredLevel=-1,lastEffectiveLevel=-1;

struct ScopedShadowLevel {
    int* level;
    int saved;
    ~ScopedShadowLevel() { *level=saved; }
};

void __cdecl RenderSceneWithNightShadows() {
    int configured=*nativeShadowDetail;
    lastConfiguredLevel=configured;
    lastEffectiveLevel=configured;
    if(!cfg.nativeNightShadowOverride||!Night()||configured<0||configured>4) {
        originalSceneRender();
        return;
    }
    int effective=std::min(configured,cfg.nightShadowLevel);
    lastEffectiveLevel=effective;
    if(effective==configured) { originalSceneRender(); return; }
    ScopedShadowLevel restore{nativeShadowDetail,configured};
    *nativeShadowDetail=effective;
    ++nativeLevelScopes;
    originalSceneRender();
}

void ReportNativeLevel() {
    Log("NightShadows: nativeLevelInstalled=%d configured=%d effective=%d scopedFrames=%u",originalSceneRender!=nullptr,lastConfiguredLevel,lastEffectiveLevel,nativeLevelScopes);
}

void InstallNativeLevel() {
    if(originalSceneRender)return;
    auto base=reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr));
    if(!base)return;
    auto dos=reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if(dos->e_magic!=IMAGE_DOS_SIGNATURE||dos->e_lfanew<=0||dos->e_lfanew>4096)return;
    auto nt=reinterpret_cast<const IMAGE_NT_HEADERS32*>(base+dos->e_lfanew);
    if(nt->Signature!=IMAGE_NT_SIGNATURE||nt->OptionalHeader.Magic!=IMAGE_NT_OPTIONAL_HDR32_MAGIC)return;
    auto inSection=[&](DWORD rva,DWORD length,DWORD flags) {
        if(rva>=nt->OptionalHeader.SizeOfImage||length>nt->OptionalHeader.SizeOfImage-rva)return false;
        auto section=IMAGE_FIRST_SECTION(nt);
        for(WORD n=0;n<nt->FileHeader.NumberOfSections;++n,++section) {
            DWORD size=std::max(section->Misc.VirtualSize,section->SizeOfRawData);
            if((section->Characteristics&flags)!=flags||rva<section->VirtualAddress)continue;
            DWORD offset=rva-section->VirtualAddress;
            if(offset<=size&&length<=size-offset)return true;
        }
        return false;
    };
    constexpr DWORD sceneRva=0x2de300,callRva=0x2e759c,registryRva=0x2c20fa,levelRva=0x501830,nameRva=0x4aea44;
    const BYTE prologue[]={0x55,0x8b,0xec,0x83,0xe4,0xf0,0x81,0xec,0xa4,0x0a,0,0};
    const BYTE context[]={0x75,0x05,0xe8,0x44,0x87,0xfe,0xff,0xe8,0x5f,0x6d,0xff,0xff,0xe8,0xca,0xc2,0xfd,0xff,0x57,0xe8,0x94,0xf8,0xff,0xff};
    const BYTE levelUse[]={0x33,0xc0,0x3b,0xf3,0x0f,0x94,0xc0,0xa3};
    if(!inSection(sceneRva,0xc2,IMAGE_SCN_MEM_EXECUTE)||!inSection(callRva-7,sizeof(context),IMAGE_SCN_MEM_EXECUTE)||
       !inSection(registryRva,19,IMAGE_SCN_MEM_EXECUTE)||!inSection(levelRva,4,IMAGE_SCN_MEM_WRITE)||!inSection(nameRva,15,IMAGE_SCN_MEM_READ)) {
        Log("NightShadows: native level layout unavailable");return;
    }
    BYTE* scene=base+sceneRva;
    BYTE* call=base+callRva;
    BYTE* registry=base+registryRva;
    auto levelAddress=static_cast<DWORD>(reinterpret_cast<uintptr_t>(base+levelRva));
    auto nameAddress=static_cast<DWORD>(reinterpret_cast<uintptr_t>(base+nameRva));
    const BYTE registryMiddle[]={0x6a,0x04,0x6a,0x00,0x68};
    if(memcmp(scene,prologue,sizeof(prologue))||memcmp(call-7,context,sizeof(context))||
       scene[0xb4]!=0x8b||scene[0xb5]!=0x35||U32(scene+0xb6)!=levelAddress||memcmp(scene+0xba,levelUse,sizeof(levelUse))||
       registry[0]!=0x6a||registry[1]!=4||registry[2]!=0x68||U32(registry+3)!=levelAddress||
       memcmp(registry+7,registryMiddle,sizeof(registryMiddle))||U32(registry+12)!=nameAddress||
       memcmp(base+nameRva,"g_ShadowDetail",15)) {
        Log("NightShadows: native level signature mismatch; receiver fallback retained");return;
    }
    DWORD protection=0;
    if(!VirtualProtect(call+1,4,PAGE_EXECUTE_READWRITE,&protection))return;
    nativeShadowDetail=reinterpret_cast<int*>(base+levelRva);
    originalSceneRender=reinterpret_cast<SceneRenderFn>(scene);
    DWORD relative=static_cast<DWORD>(reinterpret_cast<uintptr_t>(&RenderSceneWithNightShadows)-reinterpret_cast<uintptr_t>(call+5));
    memcpy(call+1,&relative,4);
    FlushInstructionCache(GetCurrentProcess(),call,5);
    DWORD ignored=0;VirtualProtect(call+1,4,protection,&ignored);
    Log("NightShadows: verified native Shadow Level scene adapter installed");
}

void Clear() {
    for(auto& p:variants) {
        if(p.second.replacement)p.second.replacement->Release();
        p.first->Release();
    }
    variants.clear();
}

Variant Build(IDirect3DDevice9* d,IDirect3DPixelShader9* shader) {
    UINT bytes=0;
    if(FAILED(shader->GetFunction(nullptr,&bytes))||bytes<16||bytes>262144||bytes%4)return {};
    std::vector<DWORD> code(bytes/4);
    if(FAILED(shader->GetFunction(code.data(),&bytes)))return {};
    if(x360Active){
        const int reg=X360ShadowLayout::Register(code.data(),code.size());
        if(reg>=0){Variant result{};result.x360Reg=reg;return result;}
        if(code.size()==45&&Hash(code.data(),code.size())==0x458bc77eu){
            Variant result{};result.x360Screen=true;return result;
        }
    }
    if(overlayHashes.count(Hash(code.data(),code.size()))) {
        Variant result{};result.overlay=true;return result;
    }
    if(code[0]!=0xffff0200&&code[0]!=0xffff0300)return {};
    int strength=-1;
    bool shadowSampler=false;
    for(size_t i=1;i+2<code.size();++i) {
        if((code[i]&0xffff)!=0xfffe||code[i+1]!=0x42415443)continue;
        size_t words=(code[i]>>16)&0x7fff;
        if(words<8||i+1+words>code.size())return {};
        const BYTE* table=reinterpret_cast<const BYTE*>(&code[i+2]);
        size_t length=(words-1)*4;
        if(U32(table)!=28)return {};
        uint32_t count=U32(table+12),offset=U32(table+16);
        if(offset>length||count>(length-offset)/20)return {};
        for(uint32_t n=0;n<count;++n) {
            const BYTE* entry=table+offset+n*20;
            uint32_t name=U32(entry);
            if(name>=length||!memchr(table+name,0,length-name))continue;
            const char* label=reinterpret_cast<const char*>(table+name);
            if(!_stricmp(label,"InvShadowStrength")&&U16(entry+4)==2&&U16(entry+8)==1&&U16(entry+6)<32)strength=U16(entry+6);
            if(!_stricmp(label,"shadow_sampler")&&U16(entry+4)==3)shadowSampler=true;
        }
        break;
    }
    if(strength<0||!shadowSampler)return {};
    const DWORD source=0xa0000000u|static_cast<DWORD>(strength);
    size_t replace=0;
    bool end=false;
    for(size_t i=1;i<code.size();) {
        DWORD token=code[i],op=token&0xffff;
        if(op==0xffff) {end=true;break;}
        if(op==0xfffe) {
            size_t words=(token>>16)&0x7fff;
            if(words>code.size()-i-1)return {};
            i+=1+words;continue;
        }
        size_t words=(token>>24)&15;
        if(words>code.size()-i-1)return {};
        if(op==81) {
            if(words!=5)return {};
            if((code[i+1]&0x7ff)==static_cast<DWORD>(strength))return {};
        } else if(op!=31) {
            for(size_t j=1;j<=words;++j) {
                DWORD operand=code[i+j];
                unsigned type=((operand>>28)&7)|((operand>>8)&0x18);
                if(type!=2||(operand&0x7ff)!=static_cast<DWORD>(strength))continue;
                if(replace||token!=0x03000002||j!=3||operand!=source)return {};
                DWORD dest=code[i+1];
                if(((dest>>28)&7)!=0||(dest&0x000f0000)!=0x00080000)return {};
                replace=i;
            }
        }
        i+=1+words;
    }
    if(!end||!replace)return {};
    code[replace]=0x02000001;
    code[replace+2]=source;
    code.erase(code.begin()+replace+3);
    Variant result{};
    result.strength=static_cast<UINT>(strength);
    HRESULT hr=d->CreatePixelShader(code.data(),&result.replacement);
    if(FAILED(hr)) {++shadowBypassFailures;result.replacement=nullptr;}
    Log("NightShadows: verified receiver variant c%u create=%08X",result.strength,static_cast<unsigned>(hr));
    return result;
}

template<class Call> HRESULT Draw(IDirect3DDevice9* d,Call call) {
    if(d!=owner||!Night())return call();
    IDirect3DPixelShader9* original=nullptr;
    if(FAILED(d->GetPixelShader(&original))||!original)return call();
    auto found=variants.find(original);
    if(found==variants.end()) {
        if(variants.size()>=1024) {original->Release();return call();}
        auto variant=Build(d,original);
        original->AddRef();
        found=variants.emplace(original,variant).first;
    }
    const Variant& variant=found->second;
    if(variant.x360Screen&&cfg.disableShadowOverlays&&backWidth&&backHeight&&targetWidth==backWidth&&targetHeight==backHeight){
        DWORD stencil=0,depth=1,write=0;
        if(SUCCEEDED(d->GetRenderState(D3DRS_STENCILENABLE,&stencil))&&stencil&&
           SUCCEEDED(d->GetRenderState(D3DRS_ZWRITEENABLE,&depth))&&!depth&&
           SUCCEEDED(d->GetRenderState(D3DRS_COLORWRITEENABLE,&write))&&
           SUCCEEDED(d->SetRenderState(D3DRS_COLORWRITEENABLE,0))){
            const HRESULT hr=call();
            d->SetRenderState(D3DRS_COLORWRITEENABLE,write);original->Release();
            if(SUCCEEDED(hr))++shadowOverlaySuppressed;
            return hr;
        }
    }
    if(variant.x360Reg>=0){
        float saved[4]{},disabled[4]{};
        const UINT reg=static_cast<UINT>(variant.x360Reg);
        if(FAILED(d->GetPixelShaderConstantF(reg,saved,1))){original->Release();return call();}
        memcpy(disabled,saved,sizeof(disabled));disabled[0]=0.f;
        if(FAILED(d->SetPixelShaderConstantF(reg,disabled,1))){original->Release();return call();}
        const HRESULT hr=call();
        d->SetPixelShaderConstantF(reg,saved,1);original->Release();
        if(SUCCEEDED(hr))++shadowBypassed;
        return hr;
    }
    if(variant.overlay&&cfg.disableShadowOverlays) {
        ++shadowOverlaySuppressed;original->Release();return D3D_OK;
    }
    if(!variant.replacement) {original->Release();return call();}
    float old[4]{},one[4]{1.f,1.f,1.f,1.f};
    if(FAILED(d->GetPixelShaderConstantF(variant.strength,old,1))) {
        ++shadowBypassFailures;original->Release();return call();
    }
    if(FAILED(d->SetPixelShader(variant.replacement))) {
        ++shadowBypassFailures;original->Release();return call();
    }
    if(FAILED(d->SetPixelShaderConstantF(variant.strength,one,1))) {
        d->SetPixelShader(original);++shadowBypassFailures;original->Release();return call();
    }
    HRESULT hr=call();
    d->SetPixelShader(original);
    d->SetPixelShaderConstantF(variant.strength,old,1);
    original->Release();
    if(SUCCEEDED(hr))++shadowBypassed;
    return hr;
}
}
