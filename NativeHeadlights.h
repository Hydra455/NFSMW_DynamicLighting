#pragma once

namespace NativeHeadlights {
using SunFn=void (__cdecl*)();
SunFn originalSun=nullptr;
bool SunHidden() {
    return ShouldHideSun(cfg.enabled,cfg.hideSunAlways,cfg.hideSunAtNight,NativeTOD::clockValid,NativeTOD::lastGameTime);
}
bool SunAppearanceActive() {
    return NativeTOD::sunEnabled&&NativeTOD::AppearanceReady()&&!SunHidden();
}
void __cdecl RenderSun() {
    ++sunCalls;
    const bool hidden=SunHidden();
    static int previous=-1;
    if(previous!=static_cast<int>(hidden)) {
        previous=hidden;
        if(cfg.diagnostics)Log("Sun suppression: hidden=%d always=%d night=%d clockValid=%d clockFresh=%d gameTime=%.5f hours=%.2f",hidden,cfg.hideSunAlways,cfg.hideSunAtNight,NativeTOD::clockValid,NativeTOD::ClockReady(),NativeTOD::lastGameTime,NativeTOD::lastGameTime*24.f);
    }
    if(hidden) {
        ++sunSuppressed;return;
    }
    originalSun();
}
using SunLayerFn=void (__cdecl*)(void*,void*,int);
SunLayerFn originalSunLayer=nullptr;
void __cdecl RenderSunLayer(void* quad,void* texture,int flags) {
    ++sunLayerCalls;
    if(SunHidden()) {++sunLayerSuppressed;return;}
    originalSunLayer(quad,texture,flags);
}
void InstallSunLayers(BYTE* text,size_t size) {
    const BYTE rendererPrefix[]{0x55,0x8b,0xec,0x83,0xe4,0xf0,0x81,0xec,0x24,0x01,0x00,0x00,0x53,0x56,0x57,0x8b,0x3d};
    const BYTE layerLoop[]{0x6a,0x00,0x8d,0x8c,0x24,0x84,0x00,0x00,0x00,0x57,0x51,0xe8};
    const BYTE loopTail[]{0x83,0xc4,0x0c,0x8b,0x44,0x24,0x10,0x83,0xc6,0x24,0x48,0x89,0x44,0x24,0x10};
    const BYTE drawPrefix[]{0x55,0x8b,0xec,0x83,0xe4,0xf0,0x81,0xec,0xd4,0x00,0x00,0x00,0xa1};
    BYTE* renderer=NativeTOD::UniqueBytes(text,size,rendererPrefix,sizeof(rendererPrefix));
    if(!renderer||!NativeTOD::InText(renderer,text,size,0x482)){Log("Sun layers: dedicated renderer not recognized");return;}
    BYTE* loop=NativeTOD::UniqueBytes(renderer,0x482,layerLoop,sizeof(layerLoop));
    if(!loop||!NativeTOD::InText(loop,text,size,sizeof(layerLoop)+4+sizeof(loopTail))){Log("Sun layers: layer loop not recognized");return;}
    BYTE* call=loop+sizeof(layerLoop)-1;
    BYTE* target=NativeTOD::CallTarget(call);
    if(memcmp(call+5,loopTail,sizeof(loopTail))||!target||!NativeTOD::InText(target,text,size,sizeof(drawPrefix))||memcmp(target,drawPrefix,sizeof(drawPrefix))){Log("Sun layers: draw verification failed");return;}
    DWORD protection=0;
    if(!VirtualProtect(call+1,4,PAGE_EXECUTE_READWRITE,&protection)){Log("Sun layers: could not enable dedicated filter");return;}
    originalSunLayer=reinterpret_cast<SunLayerFn>(target);
    uint32_t relative=static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&RenderSunLayer)-reinterpret_cast<uintptr_t>(call+5));
    memcpy(call+1,&relative,4);FlushInstructionCache(GetCurrentProcess(),call,5);
    DWORD ignored=0;VirtualProtect(call+1,4,protection,&ignored);
    Log("Sun layers: GLOBALB SunInfo four-layer renderer filter installed");
}
using PoolFlareFn=void (__cdecl*)(void*,const void*,void*,float,int,int,float,unsigned,float);
PoolFlareFn originalPoolFlare=nullptr;
PoolFlareFn originalWorldFlare=nullptr;
void RenderStyledSun(PoolFlareFn renderer,void* view,const void* flare,void* matrix,float strength,int reflection,int type,float scale,unsigned flags,float extra) {
    const float* sun=NativeTOD::appearance.sun;
    if(sun[3]<=0.f||sun[4]<=0.f)return;
    auto channel=[&](int i){return static_cast<unsigned>(std::clamp(sun[i],0.f,1.f)*255.f+.5f);};
    unsigned rgb=(channel(0)<<16)|(channel(1)<<8)|channel(2);
    if(!rgb)return;
    static int lastScale=-1,lastIntensity=-1,lastRGB=-1;
    int scaleStep=static_cast<int>(sun[3]*10.f+.5f),intensityStep=static_cast<int>(sun[4]*10.f+.5f);
    if(scaleStep!=lastScale||intensityStep!=lastIntensity||static_cast<int>(rgb)!=lastRGB){
        lastScale=scaleStep;lastIntensity=intensityStep;lastRGB=static_cast<int>(rgb);
        if(cfg.diagnostics)Log("SunAppearance: RGB=%06X scale=%.3f intensity=%.3f",rgb,sun[3],sun[4]);
    }
    ++sunStyled;
    renderer(view,flare,matrix,strength*sun[4],reflection,type,scale,(flags&0xff000000u)|rgb,extra*sun[3]);
}
bool IsDistantOuterFlare(void* view,const BYTE* record) {
    unsigned t=record[0x2c];
    if(t!=0&&t!=8&&t!=9)return false;
    uintptr_t camera=0;
    if(!view||!NativeLampState::Read(reinterpret_cast<uintptr_t>(view)+0x40,&camera,4)||!camera)return false;
    float eye[3]{},p[3]{};memcpy(p,record+0x10,12);
    if(!NativeLampState::Read(camera+0x40,eye,12))return false;
    for(int k=0;k<3;++k)if(!std::isfinite(p[k])||!std::isfinite(eye[k]))return false;
    return EyeDistanceSquared(p,eye)>1500.f*1500.f;
}
void __cdecl RenderWorldFlare(void* view,const void* flare,void* matrix,float strength,int reflection,int type,float scale,unsigned flags,float extra) {
    if(flare) {
        BYTE record[48]{};
        if(NativeLampState::Read(reinterpret_cast<uintptr_t>(flare),record,sizeof(record))) {
            unsigned sourceType=record[0x2c];
            if(sourceType==0x15){
                if(SunHidden()){++worldSunSuppressed;return;}
                if(SunAppearanceActive())RenderStyledSun(originalWorldFlare,view,flare,matrix,strength,reflection,type,scale,flags,extra);
                else originalWorldFlare(view,flare,matrix,strength,reflection,type,scale,flags,extra);
                return;
            }
            if((SunHidden()||(cfg.enabled&&cfg.disableNativeRenderFlares))&&IsDistantOuterFlare(view,record)) {++worldSunSuppressed;return;}
            if(view&&reflection==0) {
                float p[3];memcpy(p,record+0x10,12);
                CaptureWorldFlare(p,sourceType,true);++worldBeaconCalls;
            }
        }
    }
    if(cfg.enabled&&cfg.disableNativeRenderFlares) {++nativeFlareSuppressed;return;}
    originalWorldFlare(view,flare,matrix,strength,reflection,type,scale,flags,extra);
}
void InstallWorldFlare(BYTE* text,size_t size) {
    const BYTE prefix[]{0x56,0x53,0xe8};
    const BYTE tail[]{0x8b,0x36,0x83,0xc4,0x24,0x3b,0xf7,0x75,0xda};
    const BYTE targetPrefix[]{0x55,0x8b,0xec,0x83,0xe4,0xf0,0x81,0xec,0x64,0x03,0x00,0x00};
    BYTE* call=nullptr;
    for(size_t i=0;i+16<=size;++i) {
        if(memcmp(text+i,prefix,sizeof(prefix))||memcmp(text+i+7,tail,sizeof(tail)))continue;
        BYTE* candidate=text+i+2;
        BYTE* target=NativeTOD::CallTarget(candidate);
        if(!NativeTOD::InText(target,text,size,sizeof(targetPrefix))||memcmp(target,targetPrefix,sizeof(targetPrefix)))continue;
        if(call){Log("World flares: ambiguous native renderer");return;}
        call=candidate;
    }
    if(!call){Log("World flares: native renderer not recognized");return;}
    DWORD protection=0;if(!VirtualProtect(call+1,4,PAGE_EXECUTE_READWRITE,&protection))return;
    originalWorldFlare=reinterpret_cast<PoolFlareFn>(NativeTOD::CallTarget(call));
    uint32_t relative=static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&RenderWorldFlare)-reinterpret_cast<uintptr_t>(call+5));
    memcpy(call+1,&relative,4);FlushInstructionCache(GetCurrentProcess(),call,5);
    DWORD ignored=0;VirtualProtect(call+1,4,protection,&ignored);
    Log("World flares: native scenery observer and sun filter installed");
}
void __cdecl RenderPoolFlare(void* view,const void* flare,void* matrix,float strength,int reflection,int type,float scale,unsigned flags,float extra) {
    BYTE record[48]{};
    if(flare&&NativeLampState::Read(reinterpret_cast<uintptr_t>(flare),record,sizeof(record))) {
        unsigned sourceType=record[0x2c];
        if(SunHidden()&&(sourceType==0x15||IsDistantOuterFlare(view,record))) {++sunPoolSuppressed;return;}
        if(sourceType==0x15){
            if(SunAppearanceActive())RenderStyledSun(originalPoolFlare,view,flare,matrix,strength,reflection,type,scale,flags,extra);
            else originalPoolFlare(view,flare,matrix,strength,reflection,type,scale,flags,extra);
            return;
        }
        if(view&&reflection==0&&sourceType>=13&&sourceType<=20) {
            float p[3];memcpy(p,record+0x10,12);
            CaptureWorldFlare(p,sourceType);++poolBeaconCalls;
        }
    }
    if(cfg.enabled&&cfg.disableNativeRenderFlares) {++nativeFlareSuppressed;return;}
    originalPoolFlare(view,flare,matrix,strength,reflection,type,scale,flags,extra);
}
void InstallSunPool(BYTE* text,size_t size) {
    const BYTE prefix[]{0x8d,0x46,0xd4,0x50,0x57,0xe8};
    const BYTE targetPrefix[]{0x55,0x8b,0xec,0x83,0xe4,0xf0,0x81,0xec,0x64,0x03,0x00,0x00};
    const BYTE tail[]{0x83,0xc4,0x24,0xa1};
    const BYTE sunBranch[]{0x80,0xfb,0x15,0x75,0x44};
    BYTE* call=nullptr;
    for(size_t i=0xc8;i+26<size;++i) {
        if(memcmp(text+i,prefix,sizeof(prefix)))continue;
        BYTE* candidate=text+i+5;
        if(memcmp(candidate+5,tail,sizeof(tail))||memcmp(candidate-0xc4,sunBranch,sizeof(sunBranch)))continue;
        BYTE* target=NativeTOD::CallTarget(candidate);
        if(!NativeTOD::InText(target,text,size,sizeof(targetPrefix))||memcmp(target,targetPrefix,sizeof(targetPrefix)))continue;
        if(call) {Log("Night sun: ambiguous pool renderer");return;}
        call=candidate;
    }
    if(!call) {Log("Night sun: pool renderer not recognized");return;}
    DWORD protection=0;
    if(!VirtualProtect(call+1,4,PAGE_EXECUTE_READWRITE,&protection))return;
    originalPoolFlare=reinterpret_cast<PoolFlareFn>(NativeTOD::CallTarget(call));
    uint32_t displacement=static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&RenderPoolFlare)-reinterpret_cast<uintptr_t>(call+5));
    memcpy(call+1,&displacement,4);FlushInstructionCache(GetCurrentProcess(),call,5);
    DWORD ignored=0;VirtualProtect(call+1,4,protection,&ignored);
    Log("Night sun: type 0x15 pool filter installed");
}
void InstallSun(BYTE* text,size_t size) {
    const BYTE start[]{0x55,0x8b,0xec,0x83,0xe4,0xf0,0x83,0xec,0x4c,0x8b,0x15};
    const BYTE check[]{0xc6,0x41,0x2c,0x15};
    BYTE* target=nullptr;
    for(size_t i=0;i+0x1b0<=size;++i) {
        if(memcmp(text+i,start,sizeof(start))||memcmp(text+i+0x101,check,sizeof(check))||memcmp(text+i+0x1a9,check,sizeof(check)))continue;
        if(target)return;
        target=text+i;
    }
    if(!target) {Log("Night sun: native renderer not recognized");return;}
    BYTE* call=nullptr;
    for(size_t i=6;i+10<size;++i) {
        BYTE* p=text+i;
        if(*p!=0xe8||p[-6]!=0x51||p[-5]!=0xe8||p[5]!=0xe8||NativeTOD::CallTarget(p)!=target)continue;
        if(call)return;
        call=p;
    }
    if(!call) {Log("Night sun: native call not recognized");return;}
    DWORD protection=0;
    if(!VirtualProtect(call+1,4,PAGE_EXECUTE_READWRITE,&protection))return;
    originalSun=reinterpret_cast<SunFn>(target);
    uint32_t relative=static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&RenderSun)-reinterpret_cast<uintptr_t>(call+5));
    memcpy(call+1,&relative,4);FlushInstructionCache(GetCurrentProcess(),call,5);
    DWORD ignored=0;VirtualProtect(call+1,4,protection,&ignored);
    Log("Night sun: native sun flare adapter installed");
}
using RenderFlaresFn=void (__thiscall*)(void*,void*,const float*,const float*,int,int,int);
RenderFlaresFn original=nullptr;
PoolFlareFn originalVehicleFlare=nullptr;
bool attempted=false;

void __cdecl RenderVehicleFlare(void* view,const void* flare,void* matrix,float strength,int reflection,int type,float scale,unsigned flags,float extra) {
    if(!cfg.enabled) {
        originalVehicleFlare(view,flare,matrix,strength,reflection,type,scale,flags,extra);
        return;
    }
    BYTE record[48]{};
    if(flare&&NativeLampState::Read(reinterpret_cast<uintptr_t>(flare),record,sizeof(record))) {
        unsigned sourceType=record[0x2c];
        if(sourceType==0x15){
            if(SunHidden()){++sunPoolSuppressed;return;}
            if(SunAppearanceActive())RenderStyledSun(originalVehicleFlare,view,flare,matrix,strength,reflection,type,scale,flags,extra);
            else originalVehicleFlare(view,flare,matrix,strength,reflection,type,scale,flags,extra);
            return;
        }
        if(sourceType<=12) {
            uint32_t viewID=0;
            bool main=view&&reflection==0&&NativeLampState::Read(reinterpret_cast<uintptr_t>(view)+4,&viewID,4)&&(viewID==1||viewID==2);
            if(main&&std::isfinite(strength)&&strength>.01f) {
                ++vehicleFlareCounts[sourceType];
                const bool rear=cfg.rearLights&&RearLightMath::Kind(sourceType)>=0&&!NativeTOD::IsFrontend();
                if(((cfg.sirenLights&&sourceType>=5)||rear)&&matrix) {
                    float local[3],m[16],p[3];memcpy(local,record+0x10,12);
                    if(NativeLampState::Read(reinterpret_cast<uintptr_t>(matrix),m,sizeof(m))) {
                        bool valid=true;
                        for(float v:local)if(!std::isfinite(v)||fabsf(v)>15.f)valid=false;
                        for(float v:m)if(!std::isfinite(v))valid=false;
                        if(fabsf(m[3])>.05f||fabsf(m[7])>.05f||fabsf(m[11])>.05f||fabsf(m[15]-1.f)>.1f)valid=false;
                        for(int j=0;j<3;++j) {
                            float len=m[j*4]*m[j*4]+m[j*4+1]*m[j*4+1]+m[j*4+2]*m[j*4+2];
                            if(len<.6f||len>1.5f)valid=false;
                        }
                        if(valid) {
                            for(int k=0;k<3;++k)p[k]=m[12+k]+local[0]*m[k]+local[1]*m[4+k]+local[2]*m[8+k];
                            if(rear) {
                                // Move the source a little beyond the lamp, not inside the vehicle body.
                                float outward[2]{0.f,0.f};
                                memcpy(outward,record+0x20,sizeof(outward));
                                float length=sqrtf(outward[0]*outward[0]+outward[1]*outward[1]);
                                if(!std::isfinite(length)||length<.01f){outward[0]=local[0];outward[1]=local[1];length=sqrtf(outward[0]*outward[0]+outward[1]*outward[1]);}
                                if(std::isfinite(length)&&length>.01f){
                                    float offset=.55f/length;
                                    if(outward[0]*local[0]+outward[1]*local[1]<0.f)offset=-offset;
                                    for(int k=0;k<3;++k)p[k]+=offset*(outward[0]*m[k]+outward[1]*m[4+k]);
                                }
                                CaptureRear(reinterpret_cast<uintptr_t>(flare),p,sourceType,strength);
                            }else CaptureSiren(p,sourceType,strength);
                        }
                    }
                }
            }
            if(cfg.vehicleFlares) {
                float multiplier=sourceType==0?cfg.vehicleHeadFlare:sourceType<=2?cfg.vehicleRearFlare:sourceType<=4?cfg.vehicleReverseFlare:cfg.vehicleSirenFlare;
                strength*=multiplier;
                extra*=cfg.vehicleFlareScale;
            }
        }
    }
    if(cfg.disableNativeRenderFlares&&!cfg.vehicleFlares){++nativeFlareSuppressed;return;}
    originalVehicleFlare(view,flare,matrix,strength,reflection,type,scale,flags,extra);
}

void InstallVehicleFlareObserver(BYTE* target,BYTE* text,size_t size) {
    const BYTE prefix[]{0x52,0x53,0x56,0x50,0xe8};
    const BYTE tail[]{0x83,0xc4,0x24,0xff,0x44,0x24,0x4c};
    const BYTE rendererPrefix[]{0x55,0x8b,0xec,0x83,0xe4,0xf0,0x81,0xec,0x64,0x03,0x00,0x00};
    BYTE* call=nullptr;
    for(size_t i=0;i+16<=0x900;++i) {
        BYTE* p=target+i;
        if(memcmp(p,prefix,sizeof(prefix))||memcmp(p+9,tail,sizeof(tail)))continue;
        BYTE* renderer=NativeTOD::CallTarget(p+4);
        if(!NativeTOD::InText(renderer,text,size,sizeof(rendererPrefix))||memcmp(renderer,rendererPrefix,sizeof(rendererPrefix)))continue;
        if(call){Log("Vehicle flares: ambiguous native call; stock vehicle effects retained");return;}
        call=p+4;
    }
    if(!call){Log("Vehicle flares: native light callback unavailable; stock vehicle effects retained");return;}
    DWORD protection=0;
    if(!VirtualProtect(call+1,4,PAGE_EXECUTE_READWRITE,&protection))return;
    originalVehicleFlare=reinterpret_cast<PoolFlareFn>(NativeTOD::CallTarget(call));
    uint32_t relative=static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&RenderVehicleFlare)-reinterpret_cast<uintptr_t>(call+5));
    memcpy(call+1,&relative,4);
    FlushInstructionCache(GetCurrentProcess(),call,5);
    DWORD ignored=0;VirtualProtect(call+1,4,protection,&ignored);
    vehicleFlareObserverReady=true;
    Log("Vehicle flares: native lamp intensity and police flash observer installed");
}

bool Normalize(float v[3]) {
    float d=v[0]*v[0]+v[1]*v[1]+v[2]*v[2];
    if(!std::isfinite(d)||d<.00001f)return false;
    float inv=1.f/sqrtf(d);
    for(int k=0;k<3;++k)v[k]*=inv;
    return true;
}
void Capture(void* car,void* view,const float* position,const float* matrix,int pass,int flags) {
    if(!cfg.enabled||!cfg.headlights||!car||!view||!position||!matrix||pass!=0||(flags&3))return;
    uint32_t viewID=0;
    if(!NativeLampState::Read(reinterpret_cast<uintptr_t>(view)+4,&viewID,4)||(viewID!=1&&viewID!=2))return;
    float p[3],m[16];
    if(!NativeLampState::Read(reinterpret_cast<uintptr_t>(position),p,12)||!NativeLampState::Read(reinterpret_cast<uintptr_t>(matrix),m,64))return;
    for(float v:p)if(!std::isfinite(v)||fabsf(v)>20000.f)return;
    if(fabsf(p[0])+fabsf(p[1])<100.f)return;
    for(float v:m)if(!std::isfinite(v))return;
    if(fabsf(m[3])>.05f||fabsf(m[7])>.05f||fabsf(m[11])>.05f||fabsf(m[15]-1.f)>.1f)return;
    for(int j=0;j<3;++j) {
        float len=m[j*4]*m[j*4]+m[j*4+1]*m[j*4+1]+m[j*4+2]*m[j*4+2];
        if(len<.6f||len>1.5f)return;
    }
    uintptr_t identity=reinterpret_cast<uintptr_t>(car),sentinel=identity+0x104,node=0;
    uint32_t state[2]{};
    if(!NativeLampState::Read(identity+0x1620,state,8)||!NativeLampState::Read(sentinel,&node,sizeof(node)))return;
    for(unsigned i=0;i<64&&node&&node!=sentinel;++i) {
        struct Marker { uint32_t next,prev,hash,pad; float position[3],height,direction[3]; uint8_t kind,padding[3]; } marker{};
        static_assert(sizeof(Marker)==48);
        if(!NativeLampState::Read(node,&marker,sizeof(marker)))break;
        node=marker.next;
        uint32_t mask=marker.hash==0x9DB90133u?1u:marker.hash==0xD09091C6u?2u:marker.hash==0x7A5BCF69u?3u:0u;
        if(!mask)continue;
        if((state[1]&mask)==mask||(cfg.headlightsRespectSwitch&&!(state[0]&mask))) {
            HeadlightBeam off{};off.vehicle=identity;off.marker=marker.hash;off.enabled=false;
            SubmitHeadlight(off);
            continue;
        }
        bool valid=true;
        for(float v:marker.position)if(!std::isfinite(v)||fabsf(v)>15.f)valid=false;
        if(!valid)continue;
        HeadlightBeam beam{};beam.vehicle=identity;beam.marker=marker.hash;
        memcpy(beam.vehicleCenter,p,12);
        float local[3]{marker.direction[0],marker.direction[1],0};
        if(!Normalize(local)) { local[0]=marker.position[0]>=0?1.f:-1.f;local[1]=local[2]=0; }
        if(local[0]*marker.position[0]+local[1]*marker.position[1]<0) {local[0]=-local[0];local[1]=-local[1];}
        for(int k=0;k<3;++k) {
            beam.position[k]=p[k]+marker.position[0]*m[k]+marker.position[1]*m[4+k]+marker.position[2]*m[8+k];
            beam.direction[k]=local[0]*m[k]+local[1]*m[4+k];
        }
        if(!Normalize(beam.direction))continue;
        const float pitch=cfg.headlightPitch*.01745329252f;
        for(int k=0;k<3;++k)beam.direction[k]=beam.direction[k]*cosf(pitch)-m[8+k]*sinf(pitch);
        if(!Normalize(beam.direction))continue;
        for(int k=0;k<3;++k)beam.position[k]+=beam.direction[k]*.10f;
        SubmitHeadlight(beam);
    }
}
void __fastcall Observe(void* car,void*,void* view,const float* position,const float* matrix,int a,int pass,int flags) {
    Capture(car,view,position,matrix,pass,flags);
    if(cfg.enabled&&cfg.disableNativeRenderFlares&&!cfg.vehicleFlares&&(!(cfg.sirenLights||cfg.rearLights)||!vehicleFlareObserverReady)) {++nativeFlareSuppressed;return;}
    original(car,view,position,matrix,a,pass,flags);
}
void Install() {
    if(attempted)return;
    attempted=true;
    BYTE* base=reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr));if(!base)return;
    auto dos=reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if(dos->e_magic!=IMAGE_DOS_SIGNATURE)return;
    auto nt=reinterpret_cast<IMAGE_NT_HEADERS32*>(base+dos->e_lfanew);
    if(nt->Signature!=IMAGE_NT_SIGNATURE||nt->FileHeader.Machine!=IMAGE_FILE_MACHINE_I386)return;
    BYTE* text=nullptr;size_t size=0;
    auto sections=IMAGE_FIRST_SECTION(nt);
    for(unsigned i=0;i<nt->FileHeader.NumberOfSections;++i)if(!memcmp(sections[i].Name,".text",5)) {
        text=base+sections[i].VirtualAddress;size=sections[i].Misc.VirtualSize;break;
    }
    if(!text||!size)return;
    InstallSun(text,size);
    InstallSunLayers(text,size);
    InstallSunPool(text,size);
    InstallWorldFlare(text,size);
    const BYTE callPrefix[]{0x53,0x6a,0x00,0x8d,0x44,0x24,0x4c,0x50,0x8d,0x4c,0x24,0x30,0x51,0x8b,0x4c,0x24,0x24,0x52};
    BYTE* location=NativeTOD::UniqueBytes(text,size,callPrefix,sizeof(callPrefix));
    if(!location||!NativeTOD::InText(location,text,size,sizeof(callPrefix)+5)) {Log("Headlights: native vehicle flare call not recognized");return;}
    BYTE* call=location+sizeof(callPrefix);
    BYTE* target=NativeTOD::CallTarget(call);
    const BYTE targetPrefix[]{0x55,0x8b,0xec,0x83,0xe4,0xf0,0x83,0xec,0x74,0x53,0x56,0x57,0x8b,0xf9,0x89,0x7c,0x24,0x3c};
    const BYTE statePattern[]{0x8b,0x81,0x20,0x16,0x00,0x00,0xa8,0x01};
    const BYTE listPattern[]{0x8b,0xb0,0x04,0x01,0x00,0x00,0x05,0x04,0x01,0x00,0x00};
    if(!target||!NativeTOD::InText(target,text,size,0x900)||memcmp(target,targetPrefix,sizeof(targetPrefix))||
       !NativeTOD::UniqueBytes(target,0x900,statePattern,sizeof(statePattern))||!NativeTOD::UniqueBytes(target,0x900,listPattern,sizeof(listPattern))) {
        Log("Headlights: native marker layout verification failed");return;
    }
    original=reinterpret_cast<RenderFlaresFn>(target);
    DWORD protection=0;
    if(!VirtualProtect(call+1,4,PAGE_EXECUTE_READWRITE,&protection))return;
    InstallVehicleFlareObserver(target,text,size);
    uint32_t displacement=static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&Observe)-reinterpret_cast<uintptr_t>(call+5));
    memcpy(call+1,&displacement,4);
    FlushInstructionCache(GetCurrentProcess(),call,5);
    DWORD ignored=0;VirtualProtect(call+1,4,protection,&ignored);
    vehicleFlareNativeReady=true;
    Log("Headlights: native car marker observer installed; vehicle flares independent of world flare suppression");
}
}
