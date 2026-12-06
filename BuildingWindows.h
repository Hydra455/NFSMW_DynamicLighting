#pragma once
#include "WindowTextures.h"
#include "WindowMasks.h"
#include "BuildingEmissiveTextures.h"

constexpr GUID windowClassificationKey={0x5dfe8c13,0xaf5f,0x47a2,{0x9e,0x50,0x71,0xc4,0x9a,0x1a,0x5e,0x12}};
constexpr size_t nightWindowCount=sizeof(windowMasks)/sizeof(windowMasks[0]);
constexpr size_t emissiveTextureCount=sizeof(emissiveTextures)/sizeof(emissiveTextures[0]);
IDirect3DTexture9* nightWindowArt[nightWindowCount]{};
bool nightWindowAttempted[nightWindowCount]{};

void ClearNightWindowArt() {
    for(size_t i=0;i<nightWindowCount;++i) {
        if(nightWindowArt[i])nightWindowArt[i]->Release();
        nightWindowArt[i]=nullptr;nightWindowAttempted[i]=false;
    }
}

IDirect3DTexture9* LoadNightWindowArt(IDirect3DDevice9* d,size_t i) {
    if(i>=nightWindowCount)return nullptr;
    if(nightWindowAttempted[i])return nightWindowArt[i];
    nightWindowAttempted[i]=true;
    wchar_t filename[32]{};
    swprintf_s(filename,32,L"%08X.dds",static_cast<unsigned>(windowMasks[i].hash));
    std::wstring path=shaderFolder+L"NightWindows\\"+filename;
    FILE* file=nullptr;
    if(_wfopen_s(&file,path.c_str(),L"rb")||!file) {Log("BuildingWindows: missing nighttime DDS %ls",filename);return nullptr;}
    BYTE h[128]{};
    bool valid=fread(h,1,sizeof(h),file)==sizeof(h)&&U32(h)==0x20534444&&U32(h+4)==124&&U32(h+76)==32&&
        U32(h+80)==0x41&&U32(h+88)==32&&U32(h+92)==0xff0000&&U32(h+96)==0xff00&&U32(h+100)==0xff&&U32(h+104)==0xff000000;
    UINT w=U32(h+16),height=U32(h+12),levels=U32(h+28);
    bool knownSize=false;
    for(const auto& record:windowTextures)if(record.hash==windowMasks[i].hash&&record.width==w&&record.height==height)knownSize=true;
    UINT expectedLevels=1;
    for(UINT a=w,b=height;a>1||b>1;a=std::max(1u,a/2),b=std::max(1u,b/2))++expectedLevels;
    valid=valid&&knownSize&&w<=2048&&height<=2048&&levels==expectedLevels;
    IDirect3DTexture9* texture=nullptr;
    if(valid)valid=SUCCEEDED(d->CreateTexture(w,height,levels,0,D3DFMT_A8R8G8B8,D3DPOOL_MANAGED,&texture,nullptr))&&texture;
    for(UINT level=0;valid&&level<levels;++level) {
        UINT a=std::max(1u,w>>level),b=std::max(1u,height>>level);
        D3DLOCKED_RECT lock{};
        if(FAILED(texture->LockRect(level,&lock,nullptr,0))) {valid=false;break;}
        if(!lock.pBits||lock.Pitch<static_cast<INT>(a*4))valid=false;
        for(UINT y=0;valid&&y<b;++y)valid=fread(static_cast<BYTE*>(lock.pBits)+static_cast<size_t>(lock.Pitch)*y,1,a*4,file)==a*4;
        texture->UnlockRect(level);
    }
    if(valid)valid=fgetc(file)==EOF&&!ferror(file);
    fclose(file);
    if(!valid) {if(texture)texture->Release();Log("BuildingWindows: invalid or unavailable nighttime DDS %ls",filename);return nullptr;}
    nightWindowArt[i]=texture;
    if(cfg.diagnostics)Log("BuildingWindows: nighttime DDS loaded %ls %ux%u levels=%u",filename,w,height,levels);
    return texture;
}

DWORD IsWindowTexture(IDirect3DDevice9* d) {
    IDirect3DBaseTexture9* base=nullptr;
    if(FAILED(d->GetTexture(0,&base))||!base)return false;
    if(base->GetType()!=D3DRTYPE_TEXTURE) {base->Release();return false;}
    auto texture=static_cast<IDirect3DTexture9*>(base);
    DWORD value=0,bytes=sizeof(value);
    if(SUCCEEDED(texture->GetPrivateData(windowClassificationKey,&value,&bytes))&&bytes==sizeof(value)) {
        texture->Release();return value;
    }
    D3DSURFACE_DESC desc{};
    if(FAILED(texture->GetLevelDesc(0,&desc))) {texture->Release();return false;}
    bool possible=false;
    for(const auto& record:windowTextures) if(record.width==desc.Width&&record.height==desc.Height&&record.format==desc.Format) {possible=true;break;}
    if(!possible)for(const auto& record:emissiveTextures)if(record.width==desc.Width&&record.height==desc.Height&&record.format==desc.Format){possible=true;break;}
    if(possible&&(desc.Pool==D3DPOOL_MANAGED||desc.Pool==D3DPOOL_SYSTEMMEM)&&!(desc.Usage&(D3DUSAGE_DYNAMIC|D3DUSAGE_RENDERTARGET))) {
        ++windowChecks;
        D3DLOCKED_RECT lock{};
        const UINT rowBytes=((desc.Width+3)/4)*(desc.Format==D3DFMT_DXT1?8u:16u);
        const UINT rows=(desc.Height+3)/4;
        HRESULT hr=texture->LockRect(0,&lock,nullptr,D3DLOCK_READONLY);
        if(SUCCEEDED(hr)) {
            if(lock.pBits&&lock.Pitch>=static_cast<INT>(rowBytes)) {
                uint32_t hash=2166136261u;
                for(UINT y=0;y<rows;++y) {
                    const BYTE* row=static_cast<const BYTE*>(lock.pBits)+static_cast<size_t>(y)*lock.Pitch;
                    for(UINT x=0;x<rowBytes;++x)hash=(hash^row[x])*16777619u;
                }
                for(const auto& record:windowTextures) {
                    if(record.width==desc.Width&&record.height==desc.Height&&record.format==desc.Format&&record.hash==hash) {
                        for(UINT i=0;i<sizeof(windowMasks)/sizeof(windowMasks[0]);++i) if(windowMasks[i].hash==hash) {value=i+1;break;}
                        if(value) {++windowMatches;if(cfg.diagnostics)Log("BuildingWindows: matched %s %08X",record.name,hash);}
                        break;
                    }
                }
                if(!value)for(size_t i=0;i<emissiveTextureCount;++i){
                    const auto& record=emissiveTextures[i];
                    if(record.width==desc.Width&&record.height==desc.Height&&record.format==desc.Format&&record.hash==hash){
                        value=static_cast<DWORD>(nightWindowCount+i+1);++emissiveMatches;
                        if(cfg.diagnostics)Log("BuildingEmissive: matched %s %08X",record.name,hash);
                        break;
                    }
                }
            }
            texture->UnlockRect(0);
        } else {++windowLockFailures;texture->Release();return false;}
    }
    texture->SetPrivateData(windowClassificationKey,&value,sizeof(value),0);
    texture->Release();
    return value;
}

bool EmissiveVertexLayout(IDirect3DDevice9* d,bool& color) {
    IDirect3DVertexDeclaration9* decl=nullptr;
    if(FAILED(d->GetVertexDeclaration(&decl))||!decl)return false;
    D3DVERTEXELEMENT9 elements[MAXD3DDECLLENGTH+1]{};UINT count=MAXD3DDECLLENGTH+1;
    const HRESULT hr=decl->GetDeclaration(elements,&count);decl->Release();
    if(FAILED(hr))return false;
    color=false;bool position=false,uv=false;
    for(UINT i=0;i<count;++i){
        const auto& e=elements[i];if(e.Stream==0xff||e.UsageIndex!=0)continue;
        if(e.Usage==D3DDECLUSAGE_POSITION)position=e.Type==D3DDECLTYPE_FLOAT3||e.Type==D3DDECLTYPE_FLOAT4;
        if(e.Usage==D3DDECLUSAGE_TEXCOORD)uv=e.Type==D3DDECLTYPE_FLOAT2;
        if(e.Usage==D3DDECLUSAGE_COLOR)color=e.Type==D3DDECLTYPE_D3DCOLOR||e.Type==D3DDECLTYPE_UBYTE4N||e.Type==D3DDECLTYPE_FLOAT4;
    }
    return position&&uv;
}

template<class Call> void ReplayBuildingEmissive(IDirect3DDevice9* d,const ShaderInfo& shader,Call call,DWORD& classification) {
    if(!cfg.buildingEmissive||cfg.testTint||!MainTarget())return;
    float factor=NativeTOD::BuildingEmissionFactor();if(factor<.005f)return;
    DWORD match=classification=IsWindowTexture(d);
    if(match<=nightWindowCount||match>nightWindowCount+emissiveTextureCount)return;
    ++emissiveCandidates;
    const auto& record=emissiveTextures[match-nightWindowCount-1];
    bool color=false;if(!EmissiveVertexLayout(d,color)){++emissiveLayoutRejected;return;}
    const bool vertexNeon=record.mode==EmissiveMode::VertexNeon;
    const bool shop=record.mode==EmissiveMode::ShopSign;
    const bool concession=record.mode==EmissiveMode::ConcessionSign;
    const bool advertisement=record.mode==EmissiveMode::Advertisement||shop||concession;
    const bool park=record.mode==EmissiveMode::WheelTrim||record.mode==EmissiveMode::CoasterTrim||concession;
    if(vertexNeon&&!color){++emissiveLayoutRejected;return;}
    const float strength=(shop?cfg.shopEmission:park?cfg.parkEmission:advertisement?cfg.billboardEmission:vertexNeon?cfg.neonEmission:cfg.animatedEmission)*X360Gain(x360EmissionGain);
    if(strength<.005f)return;
    DWORD depth=0,write=0,channels=0,alphaTest=0,stencil=0;
    if(FAILED(d->GetRenderState(D3DRS_ZENABLE,&depth))||depth!=D3DZB_TRUE||
       FAILED(d->GetRenderState(D3DRS_ZWRITEENABLE,&write))||FAILED(d->GetRenderState(D3DRS_COLORWRITEENABLE,&channels))||(channels&7)!=7||
       FAILED(d->GetRenderState(D3DRS_ALPHATESTENABLE,&alphaTest))||FAILED(d->GetRenderState(D3DRS_STENCILENABLE,&stencil))){++emissiveStateRejected;return;}
    Compile(d);
    IDirect3DVertexShader9* vs=vertexNeon?emissiveColorVS:emissiveVS;
    if(!vs||!emissivePS){++emissiveShaderRejected;return;}
    float wvp[16]{};if(!Matrix(d,shader.wvp,wvp)){++emissiveMatrixRejected;return;}
    ReplayState state(d,cfg.fastState,false,1);if(!state.Capture()){++emissiveStateRejected;return;}
    struct RestoreAlpha {
        IDirect3DDevice9* device;DWORD value;
        ~RestoreAlpha(){device->SetRenderState(D3DRS_ALPHATESTENABLE,value);}
    } restore{d,alphaTest};
    const float emission[4]{std::max(1.f,strength),factor*std::min(1.f,strength),static_cast<float>(record.mode),0.f};
    bool ok=SUCCEEDED(d->SetVertexShader(vs))&&SUCCEEDED(d->SetPixelShader(emissivePS))&&
        SUCCEEDED(d->SetVertexShaderConstantF(0,wvp,4))&&SUCCEEDED(d->SetPixelShaderConstantF(0,emission,1));
    auto rs=[&](D3DRENDERSTATETYPE type,DWORD value){if(FAILED(d->SetRenderState(type,value)))ok=false;};
    if(stencil)rs(D3DRS_STENCILWRITEMASK,0);
    rs(D3DRS_ZWRITEENABLE,FALSE);rs(D3DRS_ZFUNC,write&&!cfg.relaxedReplayDepth?D3DCMP_EQUAL:D3DCMP_LESSEQUAL);
    rs(D3DRS_ALPHATESTENABLE,FALSE);rs(D3DRS_ALPHABLENDENABLE,TRUE);rs(D3DRS_SEPARATEALPHABLENDENABLE,FALSE);
    rs(D3DRS_SRCBLEND,D3DBLEND_SRCALPHA);rs(D3DRS_DESTBLEND,advertisement?D3DBLEND_INVSRCALPHA:D3DBLEND_ONE);
    rs(D3DRS_BLENDOP,D3DBLENDOP_ADD);rs(D3DRS_COLORWRITEENABLE,7);
    if(ok){++emissiveDraws;if(SUCCEEDED(call()))++emissiveReplays;else ++emissiveDrawFailed;}else ++emissiveDrawFailed;
}

template<class Call> void ReplayBuildingWindow(IDirect3DDevice9* d,const ShaderInfo& shader,bool plainUV,bool cutout,bool nativeStencil,bool isolateStencil,Call call,DWORD classification=0xffffffffu) {
    if(!cfg.buildingWindows||cfg.testTint||!plainUV||windowFactor<.005f||cfg.windowIntensity<.005f||!MainTarget())return;
    if(!HasDiffuseSampler0(d))return;
    DWORD match=classification==0xffffffffu?IsWindowTexture(d):classification;
    if(!match||match>nightWindowCount)return;
    Compile(d);
    if(!windowPS||!texturedVS)return;
    float wvp[16]{};
    if(!Matrix(d,shader.wvp,wvp))return;
    auto art=LoadNightWindowArt(d,match-1);
    if(!art)return;
    float gain=std::max(1.f,cfg.windowIntensity);
    const float color[4]{cfg.windowColor[0]*gain,cfg.windowColor[1]*gain,cfg.windowColor[2]*gain,windowFactor*std::min(1.f,cfg.windowIntensity)*X360Gain(x360EmissionGain)};
    const float clipBias[4]{cfg.relaxedReplayDepth&&cfg.clipReplayBias?cfg.worldDepthBias:0.f,0,0,0};
    ReplayState state(d,cfg.fastState,false,1);
    if(!state.Capture())return;
    IDirect3DBaseTexture9* original=nullptr;
    if(FAILED(d->GetTexture(0,&original))||!original)return;
    struct RestoreTexture {
        IDirect3DDevice9* device;IDirect3DBaseTexture9* original;
        ~RestoreTexture() {device->SetTexture(0,original);original->Release();}
    } restore{d,original};
    bool ok=SUCCEEDED(d->SetVertexShader(texturedVS))&&SUCCEEDED(d->SetPixelShader(windowPS))&&
        SUCCEEDED(d->SetVertexShaderConstantF(0,wvp,4))&&SUCCEEDED(d->SetVertexShaderConstantF(8,clipBias,1))&&SUCCEEDED(d->SetPixelShaderConstantF(0,color,1))&&SUCCEEDED(d->SetTexture(0,art));
    auto rs=[&](D3DRENDERSTATETYPE type,DWORD value){if(FAILED(d->SetRenderState(type,value)))ok=false;};
    if(nativeStencil)rs(D3DRS_STENCILWRITEMASK,0);
    if(isolateStencil)rs(D3DRS_STENCILENABLE,FALSE);
    rs(D3DRS_ZWRITEENABLE,FALSE);rs(D3DRS_ZFUNC,cfg.relaxedReplayDepth?D3DCMP_LESSEQUAL:D3DCMP_EQUAL);
    rs(D3DRS_ALPHABLENDENABLE,TRUE);rs(D3DRS_SEPARATEALPHABLENDENABLE,FALSE);
    rs(D3DRS_SRCBLEND,D3DBLEND_SRCALPHA);rs(D3DRS_DESTBLEND,D3DBLEND_INVSRCALPHA);rs(D3DRS_BLENDOP,D3DBLENDOP_ADD);rs(D3DRS_COLORWRITEENABLE,7);
    if(ok&&SUCCEEDED(call())) {++windowDraws;++windowReplays;}
}
