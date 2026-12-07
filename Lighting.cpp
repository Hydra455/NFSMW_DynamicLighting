#include <windows.h>
#include <d3d9.h>
#include <d3dcompiler.h>
#include <algorithm>
#include <atomic>
#include <new>
#include <mutex>
#include <array>
#include <cmath>
#include <climits>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <cwctype>
#include <iterator>
#include <utility>
#include "VehicleMaterial.h"
#include "SunVisibility.h"
#include "LightSelection.h"
#include "MoonMath.h"
#include "FrontendLightingMath.h"
#include "RearLightMath.h"
#include "X360ShaderCatalog.h"
#include "X360GrassShader.h"

namespace {
struct MatrixInfo { int reg = -1; bool columns = false; };
struct ShaderInfo { MatrixInfo wvp, world; uint32_t hash = 0; int eye=-1,ambient=-1,diffuse=-1; int carMin=-1,carRange=-1,carSpecMin=-1,carSpecRange=-1,carPower=-1; int screen=-1,view=-1; bool x360=false,grass=false; };
struct LampProfile { bool enabled=true,alwaysOn=false; float radius=18,color[4]{1,.85f,.65f,1.5f}; float flareScale=.5f; };
struct Settings {
    bool frontendLighting=true;
    float frontendStrength=.65f,frontendFade=.35f,frontendStartHour=12.f;
    bool moonEnabled=true,moonDisc=true,moonUnlitReceivers=true;
    float moonSize=.85f,moonIntensity=.50f,moonRGB[3]{.65f,.78f,1.f};
    float moonHalo=.12f,moonDiscBrightness=.60f,moonAzimuth=135.f,moonElevation=34.f;
    bool moonNativeEnvironment=true;
    float moonAmbient=.20f,moonNativeDiffuse=.13f;
    bool enabled = true, assumeWorld = true, diagnostics = true, testTint = false, boundsCull = true, skipSmallTargets = true, fastState = true;
    bool mainSceneOnly=true;
    bool texturedLights=true,independentLighting=true;
    float worldAlbedo=.34f,vehicleAlbedo=.25f,textureGain=.8f;
    bool headlights=true,headlightsNightOnly=true,headlightsRespectSwitch=false;
    bool buildingWindows=true;
    float windowIntensity=.85f,windowNight=.25f,windowDay=.65f;
    float windowColor[3]{1.f,1.f,1.f};
    bool buildingEmissive=true;
    float billboardEmission=1.15f,neonEmission=1.25f,animatedEmission=.95f;
    float shopEmission=.80f,parkEmission=1.55f,roadSpecular=.65f,roadDrySpecular=.18f,roadSpecularPower=20.f,wetOverride=-1.f;
    bool hideSunAtNight=true,hideSunAlways=false;
    bool disableShadowsAtNight=true,disableShadowsAlways=false,disableShadowOverlays=true,forceNight=false;
    bool nativeNightShadowOverride=true;
    int nightShadowLevel=0;
    bool shadowSafeReplay=true;
    bool relaxedReplayDepth=true,frameDiagnostics=true;
    float shadowNightThreshold=.10f,worldDepthBias=.000002f;
    bool clipReplayBias=true;
    float headlightRange=90.f,headlightIntensity=3.5f,headlightAngle=32.f,headlightPitch=8.f;
    float headlightHold=.22f,headlightFade=.35f,headlightSelectionFade=10.f;
    float headlightFalloff=24.f,headlightWorldMax=.75f,headlightVehicleMax=.24f;
    float headlightColor[3]{.88f,.94f,1.f};
    float position[4]{0, 0, 5, 25}, color[4]{1, .55f, .18f, 2};
    float extraPos[3][4]{},extraColor[3][4]{};
    uint32_t hash = 0;
    unsigned limit = 0,vehicleReserve=256,headlightLimit=0;
    bool streets=true;
    float streetRadius=30,streetColor[4]{1,.78f,.45f,1.35f},activation=180;
    UINT activeLimit=24;
    float selectionFade=45.f,rankFade=8.f,slotFade=.18f,slotHysteresis=4.f,receiverDistance=300.f,receiverFade=90.f;
    bool nativeGate=true,fixtures=true,signals=false,flares=true;
    float nightBrightness=.65f,dayBrightness=.85f;
    float fixtureRadius=18,fixtureColor[4]{1,.85f,.65f,1.5f};
    float signalRadius=6,signalColor[4]{1,.35f,.05f,.6f};
    LampProfile tunnelProfiles[3]{
        {true,true,12,{.40f,.88f,1.f,1.3f},.40f},
        {true,true,14,{.78f,.94f,1.f,1.4f},.40f},
        {true,true,16,{1.f,.63f,.23f,1.5f},.55f}
    };
    LampProfile floodProfile{true,false,40,{.82f,.91f,1.f,1.2f},.55f};
    LampProfile floodBulbProfile{true,false,95,{.82f,.91f,1.f,1.25f},.72f};
    LampProfile ceilingBulbProfile{true,true,17,{.90f,.96f,1.f,1.1f},.40f};
    float streetWorldMax=.52f,streetVehicleMax=.24f;
    LampProfile gasProfile{true,false,18,{.94f,.96f,1.f,1.6f},.35f};
    LampProfile amberBeaconProfile{true,true,7,{1.f,.58f,.06f,1.4f},.25f};
    LampProfile facadeProfile{true,false,13,{1.f,.83f,.61f,.85f},.36f};
    LampProfile signProfile{true,false,12,{.87f,.94f,1.f,.48f},.22f};
    LampProfile hazardProfile{true,false,7,{1.f,.12f,.035f,.58f},.22f};
    LampProfile neonProfile{true,false,10,{.42f,.70f,1.f,.54f},.25f};
    LampProfile marqueeProfile{true,false,12,{1.f,.73f,.38f,.65f},.23f};
    LampProfile billboardSpotProfile{true,false,15,{.94f,.97f,1.f,.85f},.30f};
    LampProfile emissiveSpillProfile{true,false,45,{1.f,.8f,.6f,.85f},.12f};
    LampProfile parkDecorProfile{true,false,30,{.5f,.8f,1.f,1.25f},.30f};
    LampProfile windowSpillProfile{true,false,24,{1.f,.86f,.66f,.38f},.12f};
    bool nativeNeonColors=true;
    bool nativeFlareLights=true,nativeRedFlares=false,disableNativeRenderFlares=true;
    bool vehicleFlares=true,sirenLights=true,rearLights=true;
    float rearRadius[2]{5.f,8.f},rearIntensity[2]{.65f,1.05f},rearFade=.12f;
    float vehicleHeadFlare=1.25f,vehicleRearFlare=1.20f,vehicleReverseFlare=1.15f,vehicleSirenFlare=1.15f;
    float vehicleFlareScale=1.25f,sirenRadius=12.f,sirenIntensity=1.6f,sirenDistance=90.f;
    UINT sirenLimit=8;
    float nativeFlareRadius=7.f,nativeFlareIntensity=1.4f;
    float flareDistance=260,flareSize=1.65f,flareIntensity=1.4f;
    UINT flareLimit=768;
    bool vehicles=true,vehicleTimecycleMaterials=true;
    VehicleMaterial vehicleMaterial;
    float vehicleDepthBias=0.000001f;
};
Settings cfg;
namespace NativeTOD { VehicleMaterial CurrentVehicleMaterial(); float BuildingEmissionFactor(); float MoonFactor(); bool IsFrontend(); extern bool clockValid; extern float lastGameTime; void RestoreMoonGateColors(float ambient[4],float diffuse[4]); }
std::wstring iniPath, shaderFolder, hotPath, gameRoot;
using Create9Fn = IDirect3D9* (WINAPI*)(UINT);
using CreateDeviceFn = HRESULT (STDMETHODCALLTYPE*)(IDirect3D9*, UINT, D3DDEVTYPE, HWND, DWORD, D3DPRESENT_PARAMETERS*, IDirect3DDevice9**);
using DrawFn = HRESULT (STDMETHODCALLTYPE*)(IDirect3DDevice9*, D3DPRIMITIVETYPE, INT, UINT, UINT, UINT, UINT);
using DrawPrimitiveFn = HRESULT (STDMETHODCALLTYPE*)(IDirect3DDevice9*, D3DPRIMITIVETYPE, UINT, UINT);
using EndSceneFn = HRESULT (STDMETHODCALLTYPE*)(IDirect3DDevice9*);
using ResetFn = HRESULT (STDMETHODCALLTYPE*)(IDirect3DDevice9*, D3DPRESENT_PARAMETERS*);
using PresentFn = HRESULT (STDMETHODCALLTYPE*)(IDirect3DDevice9*, const RECT*, const RECT*, HWND, const RGNDATA*);
Create9Fn originalCreate9 = nullptr;
CreateDeviceFn originalCreateDevice = nullptr;
DrawFn originalDraw = nullptr;
DrawPrimitiveFn originalDrawPrimitive = nullptr;
EndSceneFn originalEndScene = nullptr;
PresentFn originalPresent = nullptr;
ResetFn originalReset = nullptr;
EndSceneFn originalBeginScene = nullptr;
void** attachedTable = nullptr;
IDirect3DPixelShader9* tintPS = nullptr;
IDirect3DPixelShader9* carPS=nullptr;
IDirect3DPixelShader9* flarePS=nullptr;
IDirect3DPixelShader9* moonPS=nullptr;
IDirect3DTexture9* moonTexture=nullptr;
bool moonTextureAttempted=false;
std::unordered_set<uintptr_t> moonTargets;
void ClearMoonTexture(){if(moonTexture){moonTexture->Release();moonTexture=nullptr;}moonTextureAttempted=false;moonTargets.clear();}
IDirect3DDevice9* owner = nullptr;
IDirect3DVertexShader9* lightVS = nullptr;
IDirect3DPixelShader9* lightPS = nullptr;
bool compactPointLights=false;
IDirect3DVertexShader9* texturedVS=nullptr;
IDirect3DPixelShader9* texturedWorldPS=nullptr;
IDirect3DPixelShader9* texturedCarPS=nullptr;
IDirect3DPixelShader9* windowPS=nullptr;
IDirect3DPixelShader9* emissivePS=nullptr;
IDirect3DVertexShader9* emissiveVS=nullptr;
IDirect3DVertexShader9* emissiveColorVS=nullptr;
unsigned emissiveDraws=0,emissiveMatches=0,emissiveReplays=0;
unsigned emissiveCandidates=0,emissiveLayoutRejected=0,emissiveStateRejected=0,emissiveShaderRejected=0,emissiveMatrixRejected=0,emissiveBudgetSkipped=0,emissiveDrawFailed=0;
unsigned windowDraws=0,windowChecks=0,windowMatches=0,windowReplays=0,windowLockFailures=0;
float windowFactor=0;
IDirect3DPixelShader9* headlightPS=nullptr;
IDirect3DPixelShader9* headlightCarPS=nullptr;
IDirect3DPixelShader9* texturedHeadlightPS=nullptr;
IDirect3DPixelShader9* texturedHeadlightCarPS=nullptr;
std::unordered_map<IDirect3DPixelShader9*,bool> diffuseSamplerCache;
std::unordered_set<uint32_t> rainShaderHashes;
std::unordered_map<IDirect3DPixelShader9*,bool> rainShaderCache;
bool rainSelected=false;
ULONGLONG lastRainDraw=0;
float wetSurface=0.f;
void ClearRainShaders(){for(auto& item:rainShaderCache)item.first->Release();rainShaderCache.clear();rainSelected=false;lastRainDraw=0;wetSurface=0.f;}
void RainShaderSelect(IDirect3DPixelShader9* shader){
    rainSelected=false;if(!shader||rainShaderHashes.empty()||cfg.wetOverride>=0.f||cfg.roadSpecular<=0.f)return;
    auto found=rainShaderCache.find(shader);if(found!=rainShaderCache.end()){rainSelected=found->second;return;}
    UINT bytes=0;
    if(SUCCEEDED(shader->GetFunction(nullptr,&bytes))&&bytes>=8&&bytes<=262144&&bytes%4==0){
        std::vector<DWORD> words(bytes/4);
        if(SUCCEEDED(shader->GetFunction(words.data(),&bytes))){uint32_t hash=2166136261u;for(auto word:words){hash^=word;hash*=16777619u;}rainSelected=rainShaderHashes.count(hash)!=0;}
    }
    if(rainShaderCache.size()<1024){shader->AddRef();rainShaderCache.emplace(shader,rainSelected);}
}
void ObserveRainDraw(IDirect3DDevice9* device){
    if(!rainSelected)return;
    IDirect3DPixelShader9* actual=nullptr;
    if(FAILED(device->GetPixelShader(&actual))||!actual)return;
    auto found=rainShaderCache.find(actual);if(found!=rainShaderCache.end()&&found->second)lastRainDraw=GetTickCount64();
    actual->Release();
}
unsigned texturedReplays=0,neutralReplays=0;
std::unordered_map<uint32_t, ShaderInfo> shaderCache;
std::unordered_map<IDirect3DVertexShader9*, ShaderInfo> objectCache;
std::unordered_map<IDirect3DVertexShader9*, IDirect3DVertexShader9*> grassShaders;
std::unordered_map<IDirect3DVertexShader9*, IDirect3DVertexShader9*> grassVertexFallback;
std::unordered_map<IDirect3DPixelShader9*, IDirect3DPixelShader9*> grassPixelShaders;
std::unordered_map<IDirect3DPixelShader9*, uint64_t> grassPixelIdentity;
std::unordered_set<uint32_t> worldHashes;
std::unordered_set<uint32_t> emissiveHashes;
std::unordered_set<uint32_t> carHashes;
bool x360Active=false;
float x360WorldGain=.72f,x360VehicleGain=.82f,x360HeadGain=.75f,x360FlareGain=.70f,x360EmissionGain=.78f;
float x360StreetVehicleGain=1.6f,x360StreetVehicleCap=.35f;
float x360GrassGain=.10f,x360GrassHeadGain=.15f,x360GrassCap=.045f;
bool x360ReceiverDiagnostics=false;
unsigned x360GrassAdditiveDraws=0;float x360GrassMinLayerScale=1.f;
struct X360ReceiverStats { unsigned grass=0,grassTransform=0,grassNoLights=0,grassVS=0,grassPS=0,grassConstants=0,grassDraw=0,grassFailed=0,vehicleStreetCandidates=0,vehicleStreetEmpty=0,vehicleStreetDraw=0,grassCalls=0,grassPixelMatches=0,vehiclePointDraws=0,grassFallbackDraws=0,grassFallbackRejected=0; HRESULT vsResult=0,psResult=0,drawResult=0,fallbackResult=0; uint64_t grassPSHash=0; float vehicleMaxEnergy=0; } x360Stats;
float x360NightTint[3]{.80f,.90f,1.15f};
float X360Gain(float value){return x360Active?value:1.f;}
struct X360Receiver {ShaderInfo info;bool car;};
std::unordered_map<uint64_t,X360Receiver> x360Receivers;
std::unordered_set<uint64_t> x360Ambiguous;
unsigned draws = 0,headlightDraws=0,headlightBudgetSkipped=0,sunPoolSuppressed=0,sunCalls=0,sunStyled=0,visualLookDraws=0;
void ResetDrawBudgets(){draws=headlightDraws=windowDraws=windowChecks=emissiveDraws=0;}
unsigned sunLayerCalls=0,sunLayerSuppressed=0;
unsigned shadowBypassed=0,shadowBypassFailures=0,shadowOverlaySuppressed=0;
struct Counters { unsigned dip=0, dp=0, present=0, begin=0, end=0, world=0, noShader=0, rejectedState=0, rejectedPosition=0, rejectedMatrix=0, replay=0, failure=0, otherDevice=0, offscreen=0, bounds=0, boundsUnknown=0, budget=0, noStreet=0; } counters;
UINT targetWidth=0,targetHeight=0,backWidth=0,backHeight=0;
uintptr_t targetIdentity=0;
enum class LampKind { Street, Fixture, Signal, TunnelRunning, TunnelLong, TunnelRound, Flood, Gas, AmberBeacon, FloodBulb, CeilingBulb, Facade, Sign, Hazard, Neon, Marquee, BillboardSpot, EmissiveSpill, ParkDecor, WindowSpill, Count };
bool ColoredEmission(LampKind k) {return k==LampKind::EmissiveSpill||k==LampKind::ParkDecor||k==LampKind::WindowSpill;}
struct StreetLamp { float x,y,z; LampKind kind=LampKind::Street; uint64_t ownerKey=0; int editorIndex=-1,iniIndex=-1,areaIndex=-1; uint32_t nativeRGB=0; };
struct EditorLamp {
    float position[3]{},color[4]{1.f,.84f,.58f,1.35f};
    float radius=25.f,flareScale=.7f,flareIntensity=1.f;
    bool enabled=true,dynamic=true,flare=true,alwaysOn=false;
    int source=-1;
    float original[3]{};
    char name[64]{"New light"};
};
std::vector<EditorLamp> editorLamps;
std::vector<EditorLamp> iniLamps;
std::vector<StreetLamp> originalStreetLamps;
std::unordered_map<uint64_t,std::vector<int>> editorOriginalGrid;
std::vector<StreetLamp> streetLamps;
struct NativeFlareLight {float p[3],color[3],visibility;unsigned type;ULONGLONG seen;bool staticMatch=false;};
std::vector<NativeFlareLight> nativeFlarePending,nativeFlareActive;
struct SirenLight { float p[3],color[3],strength; unsigned type; };
std::vector<SirenLight> pendingSirens,activeSirens;
struct RearLight { uintptr_t marker; float p[3],strength,level; int kind; ULONGLONG seen; };
std::vector<RearLight> pendingRear,activeRear;
ULONGLONG rearTime=0;
void CaptureRear(uintptr_t marker,const float p[3],unsigned type,float strength){
    const int kind=RearLightMath::Kind(type);
    if(!cfg.enabled||!cfg.rearLights||kind<0||!marker||!std::isfinite(strength)||strength<=.01f)return;
    for(int k=0;k<3;++k)if(!std::isfinite(p[k])||fabsf(p[k])>20000.f)return;
    auto found=std::find_if(pendingRear.begin(),pendingRear.end(),[&](const RearLight& item){return item.marker==marker&&item.kind==kind;});
    if(found!=pendingRear.end()){found->strength=std::max(found->strength,std::clamp(strength,0.f,1.f));return;}
    if(pendingRear.size()>=256)return;
    RearLight light{};light.marker=marker;light.kind=kind;light.strength=std::clamp(strength,0.f,1.f);light.seen=GetTickCount64();memcpy(light.p,p,12);
    pendingRear.push_back(light);
}
void FinalizeRear(){
    if(!cfg.enabled||!cfg.rearLights||NativeTOD::IsFrontend()){pendingRear.clear();activeRear.clear();rearTime=0;return;}
    const ULONGLONG now=GetTickCount64();
    const float dt=rearTime?std::min(.05f,float(now-rearTime)/1000.f):.016f;
    rearTime=now;
    for(auto& next:pendingRear){
        auto prev=std::find_if(activeRear.begin(),activeRear.end(),[&](const RearLight& item){return item.marker==next.marker&&item.kind==next.kind;});
        if(prev!=activeRear.end()){
            float distance=0.f;for(int k=0;k<3;++k){float delta=next.p[k]-prev->p[k];distance+=delta*delta;}
            if(distance<100.f)next.level=prev->level;
            prev->strength=-1.f;
        }
        next.level=RearLightMath::Step(next.level,next.strength,dt,cfg.rearFade);
    }
    for(auto& prev:activeRear)if(prev.strength>=0.f&&pendingRear.size()<256){
        if(now-prev.seen>45)prev.level=RearLightMath::Step(prev.level,0.f,dt,cfg.rearFade);
        if(prev.level>.001f)pendingRear.push_back(prev);
    }
    activeRear.swap(pendingRear);pendingRear.clear();
}
ULONGLONG sirenBudgetUntil=0;
bool sirenBudgetActive=false;
bool vehicleFlareNativeReady=false,vehicleFlareObserverReady=false;
unsigned vehicleFlareCounts[13]{},sirenCaptures=0;
void CaptureSiren(const float p[3],unsigned type,float strength) {
    if(!cfg.enabled||!cfg.sirenLights||type<5||type>12||!std::isfinite(strength)||strength<=.01f)return;
    for(int i=0;i<3;++i)if(!std::isfinite(p[i])||fabsf(p[i])>20000.f)return;
    static constexpr float colors[8][3]={{1.f,.20f,.20f},{.08f,.08f,1.f},{1.f,1.f,1.f},{.59f,.71f,1.f},{.59f,.71f,1.f},{1.f,0.f,0.f},{0.f,0.f,1.f},{1.f,1.f,1.f}};
    auto same=[&](const SirenLight& s){float x=s.p[0]-p[0],y=s.p[1]-p[1],z=s.p[2]-p[2];return s.type==type&&x*x+y*y+z*z<.01f;};
    auto existing=std::find_if(pendingSirens.begin(),pendingSirens.end(),same);
    if(existing!=pendingSirens.end()){existing->strength=std::max(existing->strength,std::clamp(strength,0.f,1.f));return;}
    if(pendingSirens.size()>=256)return;
    SirenLight s{};memcpy(s.p,p,12);memcpy(s.color,colors[type-5],12);
    s.type=type;s.strength=std::clamp(strength,0.f,1.f);
    pendingSirens.push_back(s);++sirenCaptures;
}
void FinalizeSirens() {
    FinalizeRear();
    activeSirens.swap(pendingSirens);pendingSirens.clear();
    if(!cfg.enabled||!cfg.sirenLights||NativeTOD::IsFrontend())activeSirens.clear();
    if(!activeSirens.empty())sirenBudgetUntil=GetTickCount64()+900;
    else if(!cfg.enabled||!cfg.sirenLights)sirenBudgetUntil=0;
    sirenBudgetActive=GetTickCount64()<sirenBudgetUntil;
}
unsigned worldSunSuppressed=0,nativeFlareObserved=0,poolBeaconCalls=0,worldBeaconCalls=0,nativeFlareSuppressed=0;
unsigned stencilReceivers=0,stencilIsolated=0;
unsigned nativeFlareTypes[22]{};
bool NativeFlareHasStatic(const NativeFlareLight& flare);
void CaptureWorldFlare(const float p[3],unsigned type,bool scenery=false) {
    if(type>=22)return;
    ++nativeFlareTypes[type];
    if(!cfg.nativeFlareLights||type>20||(type<13&&(!scenery||!cfg.disableNativeRenderFlares)))return;
    if(!cfg.nativeRedFlares&&!cfg.disableNativeRenderFlares&&(type==15||type==18||type==20))return;
    for(int k=0;k<3;++k)if(!std::isfinite(p[k])||fabsf(p[k])>20000.f)return;
    if(fabsf(p[2])>5000.f)return;
    static constexpr float palette[8][3]={{220,200,75},{220,150,0},{220,0,0},{0,240,150},{220,150,0},{220,10,0},{0,201,20},{210,26,0}};
    auto same=[&](const NativeFlareLight& q){
        float dx=q.p[0]-p[0],dy=q.p[1]-p[1],dz=q.p[2]-p[2];
        return q.type==type&&dx*dx+dy*dy+dz*dz<.04f;
    };
    if(std::find_if(nativeFlarePending.begin(),nativeFlarePending.end(),same)!=nativeFlarePending.end()||nativeFlarePending.size()>=1024)return;
    NativeFlareLight q{};memcpy(q.p,p,12);q.type=type;q.seen=GetTickCount64();
    static constexpr float white[3]{235,230,210};
    const float* rgb=type<13?white:palette[type-13];float peak=std::max(rgb[0],std::max(rgb[1],rgb[2]));
    for(int k=0;k<3;++k)q.color[k]=rgb[k]/peak;
    q.visibility=1;nativeFlarePending.push_back(q);++nativeFlareObserved;
}
void FinalizeNativeFlareLights() {
    if(!cfg.enabled||!cfg.nativeFlareLights||NativeTOD::IsFrontend()) {nativeFlareActive.clear();nativeFlarePending.clear();return;}
    auto now=GetTickCount64();
    static ULONGLONG previous=0;
    float step=previous?std::clamp(static_cast<float>(now-previous)/220.f,0.f,1.f):.08f;previous=now;
    for(auto& q:nativeFlarePending) {
        auto same=[&](const NativeFlareLight& old){float x=old.p[0]-q.p[0],y=old.p[1]-q.p[1],z=old.p[2]-q.p[2];return old.type==q.type&&x*x+y*y+z*z<.04f;};
        auto old=std::find_if(nativeFlareActive.begin(),nativeFlareActive.end(),same);
        q.visibility=std::min(1.f,(old==nativeFlareActive.end()?0.f:old->visibility)+step);
    }
    for(const auto& old:nativeFlareActive) {
        if(now-old.seen>650||nativeFlarePending.size()>=1024)continue;
        auto same=[&](const NativeFlareLight& q){float x=q.p[0]-old.p[0],y=q.p[1]-old.p[1],z=q.p[2]-old.p[2];return q.type==old.type&&x*x+y*y+z*z<.04f;};
        if(std::find_if(nativeFlarePending.begin(),nativeFlarePending.end(),same)!=nativeFlarePending.end())continue;
        auto q=old;q.visibility=std::min(old.visibility,std::clamp((650.f-static_cast<float>(now-old.seen))/400.f,0.f,1.f));nativeFlarePending.push_back(q);
    }
    nativeFlareActive.swap(nativeFlarePending);nativeFlarePending.clear();
    for(auto& flare:nativeFlareActive)flare.staticMatch=NativeFlareHasStatic(flare);
}
std::unordered_map<uint64_t,LampProfile> tunnelSectionProfiles;
using StreetSelection=std::vector<int>;
std::unordered_map<uint64_t,std::vector<int>> streetGrid;
std::unordered_map<uint64_t,int> floodRepresentatives;
std::unordered_map<uint64_t,StreetSelection> streetSelections;
constexpr unsigned MaxReceiverLights=32, ExtraLightPosition=76, ExtraLightColor=92, LightRegisterCount=108;
constexpr unsigned LightPosition(unsigned i){return i<16?i:ExtraLightPosition+i-16;}
constexpr unsigned LightColor(unsigned i){return i<16?i+16:ExtraLightColor+i-16;}
struct LightPacket { float values[LightRegisterCount][4]{}; unsigned count=0; };
struct EyeKey { uint32_t x,y,z,envelope; bool operator==(const EyeKey& b) const { return x==b.x&&y==b.y&&z==b.z&&envelope==b.envelope; } };
struct EyeHash { size_t operator()(const EyeKey& k) const { return ((static_cast<size_t>(k.x)*16777619u^k.y)*16777619u^k.z)*16777619u^k.envelope; } };
std::unordered_map<EyeKey,LightPacket,EyeHash> framePackets;
struct SlotHistory { LightSelection::StableSlots slots; ULONGLONG time=0; };
std::unordered_map<EyeKey,SlotHistory,EyeHash> receiverSlots,headlightSlots;
std::unordered_map<uintptr_t,SlotHistory> flareSlots;
IDirect3DVertexBuffer9* flareVertexBuffer=nullptr;
void ClearFlareBuffer(){if(flareVertexBuffer){flareVertexBuffer->Release();flareVertexBuffer=nullptr;}}
struct HeadPacket {float values[24][4]{};unsigned count=0;};
std::unordered_map<EyeKey,HeadPacket,EyeHash> headPackets;
unsigned headPacketFrame=UINT_MAX;
void ClearLightSlots(){receiverSlots.clear();headlightSlots.clear();flareSlots.clear();headPackets.clear();}
float SlotDelta(SlotHistory& history){
    auto now=GetTickCount64();
    float dt=history.time?std::clamp(static_cast<float>(now-history.time)*.001f,0.f,.25f):.016f;
    history.time=now;return dt;
}
template<class Map> void PruneSlots(Map& map){
    if(map.size()<2048)return;
    auto now=GetTickCount64();
    static ULONGLONG previous=0;if(now-previous<1000)return;previous=now;
    for(auto it=map.begin();it!=map.end();)if(now-it->second.time>2000)it=map.erase(it);else ++it;
}
unsigned packetFrame=UINT_MAX;
std::unordered_set<uint64_t> lampOwners,disabledOwners;
std::unordered_set<uint64_t> nativeDisabledOwners;
std::unordered_map<uint32_t,uint64_t> lampOverrideOwners;
struct LampStateEvent { uint64_t key; bool intact; };
std::mutex lampStateMutex;
std::vector<LampStateEvent> lampStateEvents;
float latestEye[3]{};
float latestSelection[3]{};
unsigned latestActive=0;
unsigned frameIndex=0,vehicleCandidates=0,vehicleDraws=0,vehicleNoTransform=0;
struct HeadlightBeam { uintptr_t vehicle; uint32_t marker; float position[3],direction[3],vehicleCenter[3]; float visibility=1.f; bool enabled=true; };
struct HeadlightTrack { HeadlightBeam sample; ULONGLONG lastSeen=0; float velocity[3]{}; float level=0.f; };
std::vector<HeadlightBeam> pendingHeadlights,activeHeadlights;
std::vector<HeadlightTrack> headlightTracks;
unsigned headlightCaptures=0,headlightReplays=0,headlightCarReplays=0,headlightCutoutReplays=0,sunSuppressed=0;
unsigned headlightHeld=0;
bool SameHeadlight(const HeadlightBeam& a,const HeadlightBeam& b) {return a.vehicle==b.vehicle&&a.marker==b.marker;}
void SubmitHeadlight(const HeadlightBeam& sample) {
    auto existing=std::find_if(pendingHeadlights.begin(),pendingHeadlights.end(),[&](const HeadlightBeam& b){return SameHeadlight(b,sample);});
    if(existing==pendingHeadlights.end()){
        if(pendingHeadlights.size()<256){pendingHeadlights.push_back(sample);if(sample.enabled)++headlightCaptures;}
        return;
    }
    // Multiple render views can report the same marker. An on observation
    // wins a contradictory off observation in that frame; a fully off
    // frame still transitions to off normally.
    if(existing->enabled&&!sample.enabled)return;
    if(!existing->enabled&&sample.enabled){*existing=sample;return;}
    if(!sample.enabled)return;
    auto track=std::find_if(headlightTracks.begin(),headlightTracks.end(),[&](const HeadlightTrack& t){return SameHeadlight(t.sample,sample);});
    if(track==headlightTracks.end())return;
    const auto& prior=track->sample;
    if(LightSelection::PoseDistance(sample.position,sample.direction,prior.position,prior.direction)<
       LightSelection::PoseDistance(existing->position,existing->direction,prior.position,prior.direction))*existing=sample;
}
void ClearHeadlights() {pendingHeadlights.clear();activeHeadlights.clear();headlightTracks.clear();}
void FinalizeHeadlights() {
    if(!cfg.enabled||!cfg.headlights||NativeTOD::IsFrontend()) {ClearHeadlights();return;}
    ULONGLONG now=GetTickCount64();
    static ULONGLONG lastUpdate=0;
    float step=lastUpdate?std::clamp(static_cast<float>(now-lastUpdate)*.001f,0.f,.1f):.016f;
    lastUpdate=now;
    for(const auto& sample:pendingHeadlights) {
        auto it=std::find_if(headlightTracks.begin(),headlightTracks.end(),[&](const HeadlightTrack& t){return SameHeadlight(t.sample,sample);});
        if(!sample.enabled) {if(it!=headlightTracks.end()){it->sample.enabled=false;it->lastSeen=now;}continue;}
        if(it==headlightTracks.end()) {
            if(headlightTracks.size()<256)headlightTracks.push_back({sample,now,{}});
            continue;
        }
        float dt=static_cast<float>(now-it->lastSeen)*.001f;
        float delta[3],d2=0;
        for(int k=0;k<3;++k) {delta[k]=sample.position[k]-it->sample.position[k];d2+=delta[k]*delta[k];}
        if(dt>.001f&&dt<.35f&&d2<10000.f*dt*dt) {
            for(int k=0;k<3;++k)it->velocity[k]=it->velocity[k]*.35f+delta[k]/dt*.65f;
        } else for(float& v:it->velocity)v=0;
        it->sample=sample;it->lastSeen=now;
    }
    pendingHeadlights.clear();activeHeadlights.clear();headlightHeld=0;
    for(auto it=headlightTracks.begin();it!=headlightTracks.end();) {
        float age=static_cast<float>(now-it->lastSeen)*.001f;
        HeadlightBeam beam=it->sample;
        float desired=it->sample.enabled?LightSelection::MissingWeight(age,cfg.headlightHold,cfg.headlightFade):0.f;
        it->level+=std::clamp(desired-it->level,-step/std::max(.05f,cfg.headlightFade),step/.08f);
        if(desired<=0.f&&it->level<=0.f){it=headlightTracks.erase(it);continue;}
        beam.visibility=it->level;
        if(age>0||step>0) {
            if(age>0)++headlightHeld;
            float predict=LightSelection::PredictionTime(age,step*.5f);
            for(int k=0;k<3;++k) {beam.position[k]+=it->velocity[k]*predict;beam.vehicleCenter[k]+=it->velocity[k]*predict;}
        }
        activeHeadlights.push_back(beam);++it;
    }
}
struct ViewReference { float vp[16],inverse[16],eye[3]; UINT width,height; unsigned frame,hits; uintptr_t target; float inverseView[16]; bool hasView; };
std::vector<ViewReference> references;
std::vector<ViewReference> stableReferences;
std::unordered_map<uintptr_t,ViewReference> frameVehicleReferences;
unsigned rejectedLocalViews=0,reconstructedWorldDraws=0;
std::unordered_set<uintptr_t> flaredTargets;
float lampFactor=1,nativeAmbient=0,nativeDiffuse=0,ambientSum=0,diffuseSum=0;
unsigned nativeSamples=0,flareSprites=0,flarePasses=0,flareFailures=0;
bool nativeValid=false,sunNight=false,shadowNight=false;
float shadowDayTime=0.f;
bool compileAttempted = false;
DWORD lastReload = 0;

template<typename... T> void Log(const char*, T...) {}
float ReadFloat(const wchar_t* key, float fallback, const wchar_t* section=L"Light") {
    wchar_t buffer[64]{}, defaultValue[64]{};
    swprintf_s(defaultValue, L"%.6f", static_cast<double>(fallback));
    GetPrivateProfileStringW(section, key, defaultValue, buffer, 64, iniPath.c_str());
    wchar_t* end = nullptr;
    float result = wcstof(buffer, &end);
    return end != buffer && std::isfinite(result) ? result : fallback;
}
uint64_t CellKey(int x,int y) { return (static_cast<uint64_t>(static_cast<uint32_t>(x))<<32)|static_cast<uint32_t>(y); }
uint64_t ClusterKey(const StreetLamp& p) {
    float spacing=p.kind==LampKind::WindowSpill?16.f:p.kind==LampKind::EmissiveSpill?14.f:p.kind==LampKind::ParkDecor?5.f:p.kind==LampKind::FloodBulb?10.f:p.kind==LampKind::Sign||p.kind==LampKind::BillboardSpot?6.f:p.kind==LampKind::Neon?8.f:4.f;
    auto part=[](float v){return static_cast<uint64_t>(static_cast<int>(floorf(v)))&0x7ffff;};
    return (static_cast<uint64_t>(p.kind)<<57)|(part(p.x/spacing)<<38)|(part(p.y/spacing)<<19)|(p.kind==LampKind::FloodBulb?0ull:part(p.z/3.f));
}
bool ClusteredLamp(LampKind kind) {return ColoredEmission(kind)||kind==LampKind::FloodBulb||kind==LampKind::CeilingBulb||kind==LampKind::Sign||kind==LampKind::Neon||kind==LampKind::Marquee||kind==LampKind::BillboardSpot;}
uint64_t LampOwnerKey(uint32_t section,uint32_t instance) { return (static_cast<uint64_t>(section)<<32)|instance; }
void ApplyAreaRules();
void ReloadAreaRules();
bool AreaDynamicEligible(const StreetLamp& p);
void RefreshEditorLamps() {
    ClearLightSlots();
    streetLamps=originalStreetLamps;
    editorOriginalGrid.clear();
    for(size_t i=0;i<editorLamps.size();++i) {
        const auto& e=editorLamps[i];StreetLamp p{e.position[0],e.position[1],e.position[2],LampKind::Street,0,static_cast<int>(i)};
        if(e.source>=0&&static_cast<size_t>(e.source)<originalStreetLamps.size()) {
            const auto& original=originalStreetLamps[e.source];
            if(fabsf(original.x-e.original[0])<.01f&&fabsf(original.y-e.original[1])<.01f&&fabsf(original.z-e.original[2])<.01f) {
                p.ownerKey=original.ownerKey;streetLamps[e.source]=p;
                editorOriginalGrid[CellKey(static_cast<int>(floorf(original.x/32)),static_cast<int>(floorf(original.y/32)))].push_back(e.source);
                continue;
            }
        }
        if(e.source>=0)continue;
        streetLamps.push_back(p);
    }
    for(size_t i=0;i<iniLamps.size();++i) {
        const auto& e=iniLamps[i];
        streetLamps.push_back({e.position[0],e.position[1],e.position[2],LampKind::Street,0,-1,static_cast<int>(i),-1});
    }
    ApplyAreaRules();
    streetGrid.clear();streetSelections.clear();framePackets.clear();floodRepresentatives.clear();
    for(size_t i=0;i<streetLamps.size();++i) {
        const auto& p=streetLamps[i];int id=static_cast<int>(i);
        streetGrid[CellKey(static_cast<int>(floorf(p.x/32)),static_cast<int>(floorf(p.y/32)))].push_back(id);
        if(p.editorIndex<0&&ClusteredLamp(p.kind)&&AreaDynamicEligible(p))floodRepresentatives.emplace(ClusterKey(p),id);
    }
}
void LoadStreetLamps() {
    streetLamps.clear(); streetGrid.clear(); streetSelections.clear(); framePackets.clear();floodRepresentatives.clear();
    lampOwners.clear(); disabledOwners.clear(); nativeDisabledOwners.clear(); lampOverrideOwners.clear();
    FILE* file=nullptr; std::wstring path=shaderFolder+L"StreetLights.csv";
    if (_wfopen_s(&file,path.c_str(),L"r") || !file) { Log("StreetLights.csv not found");originalStreetLamps.clear();RefreshEditorLamps();return; }
    char line[1024];
    while (fgets(line,sizeof(line),file)) {
        if(strstr(line,",bbox_estimate,")||strstr(line,",arm_estimate,")||(!_strnicmp(line,"XO_Tollbooth",12)&&!strstr(line,",amber_beacon")))continue;
        const char* p=strchr(line,','); if (!p) continue; p=strchr(p+1,','); if (!p) continue;
        StreetLamp lamp{}; if (sscanf_s(p+1,"%f,%f,%f",&lamp.x,&lamp.y,&lamp.z)!=3) continue;
        if (!std::isfinite(lamp.x)||!std::isfinite(lamp.y)||!std::isfinite(lamp.z)||std::abs(lamp.x)>20000||std::abs(lamp.y)>20000||std::abs(lamp.z)>5000) continue;
        const char* kind=strrchr(line,',');
        if(kind && !strncmp(kind+1,"fixture",7)) lamp.kind=LampKind::Fixture;
        if(kind && !strncmp(kind+1,"signal",6)) lamp.kind=LampKind::Signal;
        if(kind && !strncmp(kind+1,"tunnel_running",14)) lamp.kind=LampKind::TunnelRunning;
        if(kind && !strncmp(kind+1,"tunnel_long",11)) lamp.kind=LampKind::TunnelLong;
        if(kind && !strncmp(kind+1,"tunnel_round",12)) lamp.kind=LampKind::TunnelRound;
        if(kind && !strncmp(kind+1,"flood",5)) lamp.kind=LampKind::Flood;
        if(kind && !strncmp(kind+1,"flood_bulb",10)) lamp.kind=LampKind::FloodBulb;
        if(kind && !strncmp(kind+1,"ceiling_bulb",12)) lamp.kind=LampKind::CeilingBulb;
        if(kind && !strncmp(kind+1,"gas",3)) lamp.kind=LampKind::Gas;
        if(kind && !strncmp(kind+1,"amber_beacon",12)) lamp.kind=LampKind::AmberBeacon;
        if(kind && !strncmp(kind+1,"facade",6)) lamp.kind=LampKind::Facade;
        if(kind && !strncmp(kind+1,"sign",4)&&strncmp(kind+1,"signal",6)) lamp.kind=LampKind::Sign;
        if(kind && !strncmp(kind+1,"hazard",6)) lamp.kind=LampKind::Hazard;
        if(kind && !strncmp(kind+1,"neon",4)) lamp.kind=LampKind::Neon;
        if(kind && !strncmp(kind+1,"marquee",7)) lamp.kind=LampKind::Marquee;
        if(kind && !strncmp(kind+1,"billboard_spot",14)) lamp.kind=LampKind::BillboardSpot;
        if(kind && !strncmp(kind+1,"emissive_spill",14)) lamp.kind=LampKind::EmissiveSpill;
        if(kind && !strncmp(kind+1,"park_decor",10)) lamp.kind=LampKind::ParkDecor;
        if(kind && !strncmp(kind+1,"window_spill",12)) lamp.kind=LampKind::WindowSpill;
        if(lamp.kind==LampKind::Neon||ColoredEmission(lamp.kind)){
            const char* rgb=strstr(line,",texture_anchor_rgb_");
            if(rgb){char* end=nullptr;unsigned long value=strtoul(rgb+20,&end,16);if(end==rgb+26&&*end==','&&value<=0xfffffful)lamp.nativeRGB=static_cast<uint32_t>(value);}
        }
        const char* sectionField=strchr(line,',');
        const char* instanceField=p+1;
        for(int field=0;field<12&&instanceField;++field) { auto comma=strchr(instanceField,','); instanceField=comma?comma+1:nullptr; }
        if(sectionField&&instanceField) {
            char* end=nullptr; auto section=strtoul(sectionField+1,&end,10);
            bool validSection=end!=sectionField+1&&*end==',';
            auto instance=strtoul(instanceField,&end,10);
            if(validSection&&end!=instanceField&&*end==','&&section>0) {
                lamp.ownerKey=LampOwnerKey(section,instance);
                lampOwners.insert(lamp.ownerKey);
                const char* overrideField=end+1;
                for(int field=0;field<2&&overrideField;++field) { auto comma=strchr(overrideField,','); overrideField=comma?comma+1:nullptr; }
                if(overrideField) {
                    char* overrideEnd=nullptr; long index=strtol(overrideField,&overrideEnd,10);
                    if(overrideEnd!=overrideField&&*overrideEnd==','&&index>=0&&index<=65535) {
                        auto result=lampOverrideOwners.emplace(static_cast<uint32_t>(index),lamp.ownerKey);
                        if(!result.second&&result.first->second!=lamp.ownerKey) result.first->second=0;
                    }
                }
            }
        }
        int id=static_cast<int>(streetLamps.size()); streetLamps.push_back(lamp);
        streetGrid[CellKey(static_cast<int>(floorf(lamp.x/32)),static_cast<int>(floorf(lamp.y/32)))].push_back(id);
        if(ClusteredLamp(lamp.kind))floodRepresentatives.emplace(ClusterKey(lamp),id);
    }
    fclose(file); unsigned counts[static_cast<size_t>(LampKind::Count)]{};
    for(const auto& lamp:streetLamps) ++counts[static_cast<int>(lamp.kind)];
    Log("Lamp database: total=%zu street=%u fixture=%u signal=%u",streetLamps.size(),counts[0],counts[1],counts[2]);
    Log("Lamp profiles: tunnel running=%u long=%u round=%u flood=%u",counts[3],counts[4],counts[5],counts[6]);
    Log("Gas station emitters: %u",counts[7]);
    Log("Static amber beacon emitters: %u",counts[8]);
    Log("Individual floodlight bulbs: %u",counts[9]);
    Log("Ceiling material bulbs: %u",counts[10]);
    Log("Facade=%u sign=%u hazard=%u neon=%u marquee=%u billboard=%u",counts[11],counts[12],counts[13],counts[14],counts[15],counts[16]);
    Log("Emissive spill=%u park decor=%u window spill=%u",counts[17],counts[18],counts[19]);
    Log("Lamp owners: %zu; scenery override bindings: %zu",lampOwners.size(),lampOverrideOwners.size());
    originalStreetLamps=streetLamps;RefreshEditorLamps();
}
void QueueLampState(uint64_t key,bool intact) {
    std::lock_guard<std::mutex> lock(lampStateMutex);
    if(lampStateEvents.size()<8192) lampStateEvents.push_back({key,intact});
}
void ApplyLampStates() {
    std::vector<LampStateEvent> events;
    {
        std::lock_guard<std::mutex> lock(lampStateMutex);
        events.swap(lampStateEvents);
    }
    bool changed=false;
    for(const auto& event:events) {
        if(!event.key) { changed|=!disabledOwners.empty(); disabledOwners.clear(); }
        else if(lampOwners.count(event.key)) {
            if(event.intact) changed|=disabledOwners.erase(event.key)!=0;
            else changed|=disabledOwners.insert(event.key).second;
        }
    }
    if(changed) { streetSelections.clear(); framePackets.clear(); Log("Lamp state: disabled owners=%zu",disabledOwners.size()); }
}
void Reload() {
    x360WorldGain=std::clamp(ReadFloat(L"WorldLightGain",.72f,L"X360Lighting"),0.f,2.f);
    x360VehicleGain=std::clamp(ReadFloat(L"VehicleLightGain",.82f,L"X360Lighting"),0.f,2.f);
    x360StreetVehicleGain=std::clamp(ReadFloat(L"StreetVehicleGain",1.6f,L"X360Lighting"),0.f,4.f);
    x360StreetVehicleCap=std::clamp(ReadFloat(L"StreetVehicleCap",.35f,L"X360Lighting"),0.f,1.f);
    x360GrassGain=std::clamp(ReadFloat(L"GrassLightGain",.10f,L"X360Lighting"),0.f,2.f);
    x360GrassHeadGain=std::clamp(ReadFloat(L"GrassHeadlightGain",.15f,L"X360Lighting"),0.f,2.f);
    x360GrassCap=std::clamp(ReadFloat(L"GrassMaxContribution",.045f,L"X360Lighting"),0.f,1.f);
    x360ReceiverDiagnostics=GetPrivateProfileIntW(L"X360Lighting",L"ReceiverDiagnostics",0,iniPath.c_str())!=0;
    x360HeadGain=std::clamp(ReadFloat(L"HeadlightGain",.75f,L"X360Lighting"),0.f,2.f);
    x360FlareGain=std::clamp(ReadFloat(L"FlareGain",.70f,L"X360Lighting"),0.f,2.f);
    x360EmissionGain=std::clamp(ReadFloat(L"EmissiveGain",.78f,L"X360Lighting"),0.f,2.f);
    x360NightTint[0]=std::clamp(ReadFloat(L"NightRed",.80f,L"X360Lighting"),0.f,2.f);
    x360NightTint[1]=std::clamp(ReadFloat(L"NightGreen",.90f,L"X360Lighting"),0.f,2.f);
    x360NightTint[2]=std::clamp(ReadFloat(L"NightBlue",1.15f,L"X360Lighting"),0.f,2.f);
    cfg.frontendLighting=GetPrivateProfileIntW(L"FrontendLighting",L"Enabled",1,iniPath.c_str())!=0;
    cfg.frontendStrength=std::clamp(ReadFloat(L"EnvironmentStrength",.65f,L"FrontendLighting"),0.f,1.f);
    cfg.frontendFade=std::clamp(ReadFloat(L"FadeSeconds",.35f,L"FrontendLighting"),0.f,5.f);
    cfg.frontendStartHour=std::clamp(ReadFloat(L"InitialHour",12.f,L"FrontendLighting"),0.f,24.f);
    cfg.moonEnabled=GetPrivateProfileIntW(L"Moon",L"Enabled",1,iniPath.c_str())!=0;
    cfg.moonDisc=GetPrivateProfileIntW(L"Moon",L"VisibleDisc",1,iniPath.c_str())!=0;
    cfg.moonUnlitReceivers=GetPrivateProfileIntW(L"Moon",L"IlluminateUnlitSurfaces",1,iniPath.c_str())!=0;
    cfg.moonSize=std::clamp(ReadFloat(L"Size",.85f,L"Moon"),.1f,3.f);
    cfg.moonIntensity=std::clamp(ReadFloat(L"Intensity",.50f,L"Moon"),0.f,2.f);
    cfg.moonNativeEnvironment=GetPrivateProfileIntW(L"Moon",L"NativeEnvironment",1,iniPath.c_str())!=0;
    cfg.moonAmbient=std::clamp(ReadFloat(L"AmbientStrength",.20f,L"Moon"),0.f,1.f);
    cfg.moonNativeDiffuse=std::clamp(ReadFloat(L"NativeDiffuseStrength",.13f,L"Moon"),0.f,1.f);
    cfg.moonRGB[0]=std::clamp(ReadFloat(L"Red",.65f,L"Moon"),0.f,1.f);
    cfg.moonRGB[1]=std::clamp(ReadFloat(L"Green",.78f,L"Moon"),0.f,1.f);
    cfg.moonRGB[2]=std::clamp(ReadFloat(L"Blue",1.f,L"Moon"),0.f,1.f);
    cfg.moonHalo=std::clamp(ReadFloat(L"HaloIntensity",.12f,L"Moon"),0.f,1.f);
    cfg.moonDiscBrightness=std::clamp(ReadFloat(L"DiscBrightness",.60f,L"Moon"),0.f,2.f);
    cfg.moonAzimuth=std::clamp(ReadFloat(L"Azimuth",135.f,L"Moon"),-360.f,360.f);
    cfg.moonElevation=std::clamp(ReadFloat(L"Elevation",34.f,L"Moon"),5.f,85.f);
    cfg.enabled = GetPrivateProfileIntW(L"Light", L"Enabled", 1, iniPath.c_str()) != 0;
    cfg.position[0] = ReadFloat(L"X", 976.06f); cfg.position[1] = ReadFloat(L"Y", 2162.01f); cfg.position[2] = ReadFloat(L"Z", 156.24f);
    if (GetPrivateProfileIntW(L"Light", L"UseHotPosition", 1, iniPath.c_str())) {
        FILE* hot=nullptr;
        const UINT slot=GetPrivateProfileIntW(L"Light", L"HotPositionSlot", 2, iniPath.c_str());
        if (_wfopen_s(&hot,hotPath.c_str(),L"r")==0 && hot) {
            char line[512]; UINT index=0;
            while (fgets(line,sizeof(line),hot)) {
                float x,y,z;
                if (sscanf_s(line,"HOTPOSITION: %f, %f, %f",&x,&y,&z)!=3) continue;
                if (++index!=slot) continue;
                if (std::isfinite(x)&&std::isfinite(y)&&std::isfinite(z)) {
                    cfg.position[0]=x; cfg.position[1]=y; cfg.position[2]=z+ReadFloat(L"HeightOffset",5);
                }
                break;
            }
            fclose(hot);
        }
    }
    cfg.position[3] = std::clamp(ReadFloat(L"Radius", 40), .01f, 10000.f);
    cfg.color[0] = std::clamp(ReadFloat(L"Red", 1), 0.f, 1.f);
    cfg.color[1] = std::clamp(ReadFloat(L"Green", 1.f), 0.f, 1.f);
    cfg.color[2] = std::clamp(ReadFloat(L"Blue", 0.f), 0.f, 1.f);
    cfg.color[3] = std::clamp(ReadFloat(L"Intensity", 3), 0.f, 20.f);
    for (int i=0;i<3;++i) {
        wchar_t section[16]{}; swprintf_s(section,L"Light%d",i+2);
        auto& p=cfg.extraPos[i]; auto& c=cfg.extraColor[i];
        p[0]=ReadFloat(L"X",0,section); p[1]=ReadFloat(L"Y",0,section); p[2]=ReadFloat(L"Z",0,section); p[3]=std::clamp(ReadFloat(L"Radius",25,section),.01f,10000.f);
        c[0]=std::clamp(ReadFloat(L"Red",1,section),0.f,1.f); c[1]=std::clamp(ReadFloat(L"Green",1,section),0.f,1.f); c[2]=std::clamp(ReadFloat(L"Blue",1,section),0.f,1.f);
        c[3]=GetPrivateProfileIntW(section,L"Enabled",0,iniPath.c_str())?std::clamp(ReadFloat(L"Intensity",2,section),0.f,20.f):0;
    }
    cfg.assumeWorld = GetPrivateProfileIntW(L"Renderer", L"AssumeWorldVertices", 1, iniPath.c_str()) != 0;
    cfg.diagnostics = false;
    cfg.testTint = GetPrivateProfileIntW(L"Renderer", L"TestTint", 0, iniPath.c_str()) != 0;
    cfg.boundsCull=GetPrivateProfileIntW(L"Renderer",L"BoundsCull",1,iniPath.c_str())!=0;
    cfg.skipSmallTargets=GetPrivateProfileIntW(L"Renderer",L"SkipSmallTargets",1,iniPath.c_str())!=0;
    cfg.fastState=GetPrivateProfileIntW(L"Renderer",L"FastStateRestore",1,iniPath.c_str())!=0;
    cfg.independentLighting=GetPrivateProfileIntW(L"Renderer",L"IndependentLighting",1,iniPath.c_str())!=0;
    cfg.texturedLights=GetPrivateProfileIntW(L"Renderer",L"UseDiffuseTexture",1,iniPath.c_str())!=0;
    cfg.worldAlbedo=std::clamp(ReadFloat(L"WorldFallbackAlbedo",.34f,L"Renderer"),.01f,1.f);
    cfg.vehicleAlbedo=std::clamp(ReadFloat(L"VehicleFallbackAlbedo",.25f,L"Renderer"),.01f,1.f);
    cfg.textureGain=std::clamp(ReadFloat(L"TextureLightGain",.8f,L"Renderer"),.01f,2.f);
    cfg.headlights=GetPrivateProfileIntW(L"Headlights",L"Enabled",1,iniPath.c_str())!=0;
    cfg.buildingWindows=GetPrivateProfileIntW(L"BuildingWindows",L"Enabled",1,iniPath.c_str())!=0;
    cfg.windowIntensity=std::clamp(ReadFloat(L"Intensity",.85f,L"BuildingWindows"),0.f,3.f);
    cfg.windowNight=std::clamp(ReadFloat(L"NightBrightness",.25f,L"BuildingWindows"),0.f,3.f);
    cfg.windowDay=std::clamp(ReadFloat(L"DayBrightness",.65f,L"BuildingWindows"),cfg.windowNight+.01f,4.f);
    cfg.windowColor[0]=std::clamp(ReadFloat(L"Red",1.f,L"BuildingWindows"),0.f,1.f);
    cfg.windowColor[1]=std::clamp(ReadFloat(L"Green",1.f,L"BuildingWindows"),0.f,1.f);
    cfg.windowColor[2]=std::clamp(ReadFloat(L"Blue",1.f,L"BuildingWindows"),0.f,1.f);
    cfg.buildingEmissive=GetPrivateProfileIntW(L"BuildingEmissive",L"Enabled",1,iniPath.c_str())!=0;
    cfg.billboardEmission=std::clamp(ReadFloat(L"BillboardIntensity",1.15f,L"BuildingEmissive"),0.f,3.f);
    cfg.neonEmission=std::clamp(ReadFloat(L"NeonIntensity",1.25f,L"BuildingEmissive"),0.f,3.f);
    cfg.animatedEmission=std::clamp(ReadFloat(L"AnimatedIntensity",.95f,L"BuildingEmissive"),0.f,3.f);
    cfg.shopEmission=std::clamp(ReadFloat(L"ShopIntensity",.80f,L"BuildingEmissive"),0.f,3.f);
    cfg.parkEmission=std::clamp(ReadFloat(L"ParkTrimIntensity",1.55f,L"BuildingEmissive"),0.f,3.f);
    cfg.roadSpecular=std::clamp(ReadFloat(L"Strength",.65f,L"RoadLightReflections"),0.f,2.f);
    cfg.roadDrySpecular=std::clamp(ReadFloat(L"DryStrength",.18f,L"RoadLightReflections"),0.f,cfg.roadSpecular);
    cfg.wetOverride=std::clamp(ReadFloat(L"WetnessOverride",-1.f,L"RoadLightReflections"),-1.f,1.f);
    cfg.roadSpecularPower=std::clamp(ReadFloat(L"Power",20.f,L"RoadLightReflections"),4.f,80.f);
    cfg.headlightsNightOnly=GetPrivateProfileIntW(L"Headlights",L"NightOnly",1,iniPath.c_str())!=0;
    cfg.headlightsRespectSwitch=GetPrivateProfileIntW(L"Headlights",L"RespectNativeSwitch",0,iniPath.c_str())!=0;
    cfg.hideSunAtNight=GetPrivateProfileIntW(L"Renderer",L"HideSunAtNight",1,iniPath.c_str())!=0;
    cfg.hideSunAlways=GetPrivateProfileIntW(L"Renderer",L"HideSunAlways",0,iniPath.c_str())!=0;
    cfg.disableShadowsAtNight=GetPrivateProfileIntW(L"Renderer",L"DisableShadowsAtNight",1,iniPath.c_str())!=0;
    cfg.nativeNightShadowOverride=GetPrivateProfileIntW(L"Renderer",L"NativeNightShadowOverride",1,iniPath.c_str())!=0;
    cfg.nightShadowLevel=static_cast<int>(std::min(GetPrivateProfileIntW(L"Renderer",L"NightShadowLevel",0,iniPath.c_str()),2u));
    cfg.disableShadowsAlways=GetPrivateProfileIntW(L"Renderer",L"DisableShadowsAlways",0,iniPath.c_str())!=0;
    cfg.shadowNightThreshold=std::clamp(ReadFloat(L"ShadowNightThreshold",.10f,L"Renderer"),0.f,4.f);
    cfg.forceNight=GetPrivateProfileIntW(L"Renderer",L"ForceNight",0,iniPath.c_str())!=0;
    cfg.disableShadowOverlays=GetPrivateProfileIntW(L"Renderer",L"DisableShadowOverlaysAtNight",1,iniPath.c_str())!=0;
    cfg.shadowSafeReplay=GetPrivateProfileIntW(L"Renderer",L"ShadowSafeReplay",1,iniPath.c_str())!=0;
    cfg.relaxedReplayDepth=GetPrivateProfileIntW(L"Renderer",L"RelaxedReplayDepth",1,iniPath.c_str())!=0;
    cfg.clipReplayBias=GetPrivateProfileIntW(L"Renderer",L"ClipReplayBias",1,iniPath.c_str())!=0;
    cfg.worldDepthBias=std::clamp(ReadFloat(L"WorldDepthBias",.000002f,L"Renderer"),0.f,.00002f);
    cfg.frameDiagnostics=false;
    cfg.headlightLimit=std::clamp(GetPrivateProfileIntW(L"Headlights",L"MaxDrawsPerFrame",0,iniPath.c_str()),0u,50000u);
    cfg.headlightRange=std::clamp(ReadFloat(L"Range",90,L"Headlights"),10.f,120.f);
    cfg.headlightIntensity=std::clamp(ReadFloat(L"Intensity",3.5f,L"Headlights"),0.f,20.f);
    cfg.headlightFalloff=std::clamp(ReadFloat(L"FalloffDistance",24,L"Headlights"),5.f,80.f);
    cfg.headlightWorldMax=std::clamp(ReadFloat(L"WorldMaxContribution",.75f,L"Headlights"),.05f,2.f);
    cfg.headlightVehicleMax=std::clamp(ReadFloat(L"VehicleMaxContribution",.24f,L"Headlights"),0.f,1.f);
    cfg.headlightAngle=std::clamp(ReadFloat(L"ConeAngle",32,L"Headlights"),10.f,60.f);
    cfg.headlightPitch=std::clamp(ReadFloat(L"DownwardAngle",8,L"Headlights"),0.f,20.f);
    cfg.headlightHold=std::clamp(ReadFloat(L"HoldSeconds",.22f,L"Headlights"),0.f,.4f);
    cfg.headlightFade=std::clamp(ReadFloat(L"FadeSeconds",.35f,L"Headlights"),.02f,.6f);
    cfg.headlightSelectionFade=std::clamp(ReadFloat(L"SelectionFade",10.f,L"Headlights"),1.f,40.f);
    const wchar_t* headColors[]{L"Red",L"Green",L"Blue"};
    const float headDefaults[]{.88f,.94f,1.f};
    for(int i=0;i<3;++i)cfg.headlightColor[i]=std::clamp(ReadFloat(headColors[i],headDefaults[i],L"Headlights"),0.f,1.f);
    cfg.limit = std::clamp(GetPrivateProfileIntW(L"Renderer", L"MaxDrawsPerFrame", 0, iniPath.c_str()), 0u, 50000u);
    cfg.vehicleReserve=std::clamp(GetPrivateProfileIntW(L"Renderer",L"VehicleDrawReserve",256,iniPath.c_str()),0u,1024u);
    cfg.streets=GetPrivateProfileIntW(L"StreetLights",L"Enabled",1,iniPath.c_str())!=0;
    cfg.streetRadius=std::clamp(ReadFloat(L"Radius",30,L"StreetLights"),1.f,100.f);
    cfg.activation=std::clamp(ReadFloat(L"ActivationDistance",180,L"StreetLights"),32.f,300.f);
    cfg.activeLimit=std::clamp(GetPrivateProfileIntW(L"StreetLights",L"MaxActiveLights",24,iniPath.c_str()),1u,MaxReceiverLights);
    cfg.streetWorldMax=std::clamp(ReadFloat(L"WorldMaxContribution",.52f,L"StreetLights"),.1f,3.f);
    cfg.streetVehicleMax=std::clamp(ReadFloat(L"VehicleMaxContribution",.24f,L"StreetLights"),0.f,3.f);
    cfg.mainSceneOnly=GetPrivateProfileIntW(L"Renderer",L"MainSceneOnly",1,iniPath.c_str())!=0;
    cfg.selectionFade=std::clamp(ReadFloat(L"SelectionFade",45,L"StreetLights"),1.f,150.f);
    cfg.rankFade=std::clamp(ReadFloat(L"RankFade",8,L"StreetLights"),1.f,60.f);
    cfg.slotFade=std::clamp(ReadFloat(L"SlotFadeSeconds",.18f,L"StreetLights"),.05f,.6f);
    cfg.slotHysteresis=std::clamp(ReadFloat(L"SlotHysteresis",4.f,L"StreetLights"),0.f,20.f);
    cfg.receiverDistance=std::clamp(ReadFloat(L"ReceiverDistance",300.f,L"StreetLights"),100.f,600.f);
    cfg.receiverFade=std::clamp(ReadFloat(L"ReceiverFade",90.f,L"StreetLights"),10.f,150.f);
    cfg.vehicles=GetPrivateProfileIntW(L"Vehicles",L"Enabled",1,iniPath.c_str())!=0;
    cfg.vehicleTimecycleMaterials=GetPrivateProfileIntW(L"Vehicles",L"TimecycleMaterials",1,iniPath.c_str())!=0;
    cfg.vehicleMaterial.diffuse=std::clamp(ReadFloat(L"Intensity",.85f,L"Vehicles"),0.f,8.f);
    cfg.vehicleMaterial.specular=std::clamp(ReadFloat(L"SpecularIntensity",.90f,L"Vehicles"),0.f,8.f);
    cfg.vehicleMaterial.total=std::clamp(ReadFloat(L"MaxTotalContribution",.23f,L"Vehicles"),0.f,1.f);
    cfg.vehicleMaterial.power=std::clamp(ReadFloat(L"SpecularPower",40,L"Vehicles"),2.f,128.f);
    cfg.vehicleDepthBias=std::clamp(ReadFloat(L"DepthBias",0.000001f,L"Vehicles"),0.f,0.00002f);
    cfg.streetColor[0]=std::clamp(ReadFloat(L"Red",1,L"StreetLights"),0.f,1.f);
    cfg.streetColor[1]=std::clamp(ReadFloat(L"Green",.78f,L"StreetLights"),0.f,1.f);
    cfg.streetColor[2]=std::clamp(ReadFloat(L"Blue",.45f,L"StreetLights"),0.f,1.f);
    cfg.streetColor[3]=std::clamp(ReadFloat(L"Intensity",1.35f,L"StreetLights"),0.f,20.f);
    cfg.nativeGate=GetPrivateProfileIntW(L"StreetLights",L"AutoNativeLighting",1,iniPath.c_str())!=0;
    cfg.nightBrightness=std::clamp(ReadFloat(L"NightBrightness",.65f,L"StreetLights"),0.f,4.f);
    cfg.dayBrightness=std::clamp(ReadFloat(L"DayBrightness",.85f,L"StreetLights"),cfg.nightBrightness+.01f,5.f);
    auto loadKind=[](const wchar_t* section,bool& enabled,float& radius,float color[4],float defaultRadius,const float defaults[4]) {
        enabled=GetPrivateProfileIntW(section,L"Enabled",1,iniPath.c_str())!=0;
        radius=std::clamp(ReadFloat(L"Radius",defaultRadius,section),1.f,100.f);
        const wchar_t* keys[]={L"Red",L"Green",L"Blue",L"Intensity"};
        for(int i=0;i<4;++i) color[i]=std::clamp(ReadFloat(keys[i],defaults[i],section),0.f,i==3?20.f:1.f);
    };
    const float fixtureDefaults[]{1,.85f,.65f,1.5f};
    loadKind(L"Fixtures",cfg.fixtures,cfg.fixtureRadius,cfg.fixtureColor,18,fixtureDefaults);
    cfg.signals=false;
    const wchar_t* tunnelNames[]{L"TunnelRunning",L"TunnelLong",L"TunnelRound"};
    const LampProfile tunnelDefaults[]{
        {true,true,12,{.40f,.88f,1.f,1.3f},.40f},
        {true,true,14,{.78f,.94f,1.f,1.4f},.40f},
        {true,true,16,{1.f,.63f,.23f,1.5f},.55f}
    };
    auto loadProfile=[&](const wchar_t* section,LampProfile& profile,const LampProfile& fallback) {
        loadKind(section,profile.enabled,profile.radius,profile.color,fallback.radius,fallback.color);
        profile.enabled=GetPrivateProfileIntW(section,L"Enabled",fallback.enabled?1:0,iniPath.c_str())!=0;
        profile.alwaysOn=GetPrivateProfileIntW(section,L"AlwaysOn",fallback.alwaysOn?1:0,iniPath.c_str())!=0;
        profile.flareScale=std::clamp(ReadFloat(L"FlareScale",fallback.flareScale,section),.05f,2.f);
    };
    for(int i=0;i<3;++i) loadProfile(tunnelNames[i],cfg.tunnelProfiles[i],tunnelDefaults[i]);
    const LampProfile floodDefault{true,false,40,{.82f,.91f,1.f,1.2f},.55f};
    loadProfile(L"FloodLights",cfg.floodProfile,floodDefault);
    const LampProfile bulbDefault{true,false,95,{.82f,.91f,1.f,1.25f},.72f};
    loadProfile(L"FloodBulbs",cfg.floodBulbProfile,bulbDefault);
    const LampProfile ceilingDefault{true,true,17,{.90f,.96f,1.f,1.1f},.40f};
    loadProfile(L"CeilingBulbs",cfg.ceilingBulbProfile,ceilingDefault);
    const LampProfile gasDefault{true,false,18,{.94f,.96f,1.f,1.6f},.35f};
    loadProfile(L"GasStationLights",cfg.gasProfile,gasDefault);
    const LampProfile beaconDefault{true,true,7,{1.f,.58f,.06f,1.4f},.25f};
    loadProfile(L"AmberBeacons",cfg.amberBeaconProfile,beaconDefault);
    const LampProfile facadeDefault{true,false,13,{1.f,.83f,.61f,.85f},.36f};
    const LampProfile signDefault{true,false,12,{.87f,.94f,1.f,.48f},.22f};
    const LampProfile hazardDefault{true,false,7,{1.f,.12f,.035f,.58f},.22f};
    const LampProfile neonDefault{true,false,10,{.42f,.70f,1.f,.54f},.25f};
    const LampProfile marqueeDefault{true,false,12,{1.f,.73f,.38f,.65f},.23f};
    const LampProfile billboardSpotDefault{true,false,15,{.94f,.97f,1.f,.85f},.30f};
    loadProfile(L"FacadeLights",cfg.facadeProfile,facadeDefault);
    loadProfile(L"SignLights",cfg.signProfile,signDefault);
    loadProfile(L"HazardLights",cfg.hazardProfile,hazardDefault);
    loadProfile(L"NeonLights",cfg.neonProfile,neonDefault);
    loadProfile(L"MarqueeLights",cfg.marqueeProfile,marqueeDefault);
    loadProfile(L"BillboardSpotlights",cfg.billboardSpotProfile,billboardSpotDefault);
    loadProfile(L"EmissiveSpill",cfg.emissiveSpillProfile,LampProfile{true,false,45,{1.f,.8f,.6f,.85f},.12f});
    loadProfile(L"ParkDecor",cfg.parkDecorProfile,LampProfile{true,false,30,{.5f,.8f,1.f,1.25f},.30f});
    loadProfile(L"WindowSpill",cfg.windowSpillProfile,LampProfile{true,false,24,{1.f,.86f,.66f,.38f},.12f});
    cfg.nativeNeonColors=GetPrivateProfileIntW(L"NeonLights",L"UseNativeColors",1,iniPath.c_str())!=0;
    cfg.nativeFlareLights=GetPrivateProfileIntW(L"NativeFlareLights",L"Enabled",1,iniPath.c_str())!=0;
    cfg.disableNativeRenderFlares=GetPrivateProfileIntW(L"Flares",L"DisableNativeRenderFlares",1,iniPath.c_str())!=0;
    cfg.vehicleFlares=GetPrivateProfileIntW(L"VehicleFlares",L"Enabled",1,iniPath.c_str())!=0;
    cfg.vehicleHeadFlare=std::clamp(ReadFloat(L"HeadlightIntensity",1.25f,L"VehicleFlares"),0.f,3.f);
    cfg.vehicleRearFlare=std::clamp(ReadFloat(L"BrakeIntensity",1.20f,L"VehicleFlares"),0.f,3.f);
    cfg.vehicleReverseFlare=std::clamp(ReadFloat(L"ReverseIntensity",1.15f,L"VehicleFlares"),0.f,3.f);
    cfg.vehicleSirenFlare=std::clamp(ReadFloat(L"SirenIntensity",1.15f,L"VehicleFlares"),0.f,3.f);
    cfg.vehicleFlareScale=std::clamp(ReadFloat(L"Scale",1.25f,L"VehicleFlares"),.1f,3.f);
    cfg.sirenLights=GetPrivateProfileIntW(L"SirenLights",L"Enabled",1,iniPath.c_str())!=0;
    cfg.sirenRadius=std::clamp(ReadFloat(L"Radius",12.f,L"SirenLights"),1.f,30.f);
    cfg.sirenIntensity=std::clamp(ReadFloat(L"Intensity",1.6f,L"SirenLights"),0.f,4.f);
    cfg.sirenDistance=std::clamp(ReadFloat(L"Distance",90.f,L"SirenLights"),15.f,180.f);
    cfg.sirenLimit=std::clamp(GetPrivateProfileIntW(L"SirenLights",L"MaxActive",8,iniPath.c_str()),1u,12u);
    cfg.rearLights=GetPrivateProfileIntW(L"RearLights",L"Enabled",1,iniPath.c_str())!=0;
    cfg.rearRadius[0]=std::clamp(ReadFloat(L"BrakeRadius",5.f,L"RearLights"),1.f,15.f);
    cfg.rearRadius[1]=std::clamp(ReadFloat(L"ReverseRadius",8.f,L"RearLights"),1.f,20.f);
    cfg.rearIntensity[0]=std::clamp(ReadFloat(L"BrakeIntensity",.65f,L"RearLights"),0.f,3.f);
    cfg.rearIntensity[1]=std::clamp(ReadFloat(L"ReverseIntensity",1.05f,L"RearLights"),0.f,3.f);
    cfg.rearFade=std::clamp(ReadFloat(L"FadeSeconds",.12f,L"RearLights"),0.f,1.f);
    cfg.nativeRedFlares=GetPrivateProfileIntW(L"NativeFlareLights",L"RedEnabled",0,iniPath.c_str())!=0;
    cfg.nativeFlareRadius=std::clamp(ReadFloat(L"Radius",7.f,L"NativeFlareLights"),1.f,30.f);
    cfg.nativeFlareIntensity=std::clamp(ReadFloat(L"Intensity",1.4f,L"NativeFlareLights"),0.f,5.f);
    tunnelSectionProfiles.clear();
    std::unordered_set<uint64_t> examined;
    for(const auto& lamp:streetLamps) {
        int index=static_cast<int>(lamp.kind)-static_cast<int>(LampKind::TunnelRunning);
        if(index<0||index>=3||!lamp.ownerKey)continue;
        uint32_t section=static_cast<uint32_t>(lamp.ownerKey>>32);
        uint64_t key=(static_cast<uint64_t>(section)<<8)|static_cast<unsigned>(index);
        if(!examined.insert(key).second)continue;
        wchar_t sectionName[40]{};
        swprintf_s(sectionName,L"TunnelSection_%u",section);
        if(!GetPrivateProfileIntW(sectionName,L"Override",0,iniPath.c_str()))continue;
        LampProfile profile{};
        loadProfile(sectionName,profile,cfg.tunnelProfiles[index]);
        tunnelSectionProfiles.emplace(key,profile);
    }
    cfg.flares=GetPrivateProfileIntW(L"Flares",L"Enabled",1,iniPath.c_str())!=0;
    cfg.flareDistance=std::clamp(ReadFloat(L"Distance",260,L"Flares"),10.f,500.f);
    cfg.flareSize=std::clamp(ReadFloat(L"Size",1.65f,L"Flares"),.1f,6.f);
    cfg.flareIntensity=std::clamp(ReadFloat(L"Intensity",1.4f,L"Flares"),0.f,4.f);
    cfg.flareLimit=std::clamp(GetPrivateProfileIntW(L"Flares",L"MaxVisible",768,iniPath.c_str()),128u,2048u);
    ReloadAreaRules();
    streetSelections.clear(); framePackets.clear();ClearLightSlots();
    wchar_t hash[32]{}; GetPrivateProfileStringW(L"Renderer", L"ShaderHash", L"0", hash, 32, iniPath.c_str());
    cfg.hash = wcstoul(hash, nullptr, 16);
}

uint16_t U16(const BYTE* p) { uint16_t v; memcpy(&v, p, sizeof(v)); return v; }
uint32_t U32(const BYTE* p) { uint32_t v; memcpy(&v, p, sizeof(v)); return v; }
ShaderInfo ParseShader(const std::vector<DWORD>& code, uint32_t hash) {
    ShaderInfo result{}; result.hash = hash;
    for (size_t i = 1; i + 2 < code.size(); ++i) {
        if ((code[i] & 0xffff) != 0xfffe || code[i+1] != 0x42415443) continue;
        size_t words = (code[i] >> 16) & 0x7fff;
        if (words < 8 || i + 1 + words > code.size()) continue;
        const BYTE* table = reinterpret_cast<const BYTE*>(&code[i+2]);
        const size_t length = (words - 1) * 4;
        if (U32(table) != 28) continue;
        uint32_t count = U32(table+12), offset = U32(table+16);
        if (offset > length || count > (length-offset)/20) continue;
        for (uint32_t n = 0; n < count; ++n) {
            const BYTE* entry = table + offset + n*20;
            const uint32_t nameOff = U32(entry), typeOff = U32(entry+12);
            if (nameOff >= length || typeOff > length || length-typeOff < 16 || !memchr(table+nameOff, 0, length-nameOff)) continue;
            if (U16(entry+4) != 2) continue;
            const char* name = reinterpret_cast<const char*>(table+nameOff);
            if (!_stricmp(name,"ScreenOffset")&&U16(entry+8)==1&&U16(entry+6)<256&&U16(table+typeOff)==1&&U16(table+typeOff+6)==4) result.screen=U16(entry+6);
            if (!_stricmp(name,"WorldView")&&U16(entry+8)==3&&U16(entry+6)<=253&&U16(table+typeOff)==3&&U16(table+typeOff+4)==4&&U16(table+typeOff+6)==4) result.view=U16(entry+6);
            if (!_stricmp(name,"LocalEyePos") && U16(entry+8)>=1 && U16(entry+6)<256) result.eye=U16(entry+6);
            if (U16(entry+8)>=1 && U16(entry+6)<256) {
                if (!_stricmp(name,"AmbientColour")) result.ambient=U16(entry+6);
                if (!_stricmp(name,"DiffuseColour")) result.diffuse=U16(entry+6);
            }
            if(U16(entry+8)==1&&U16(entry+6)<256&&U16(table+typeOff+2)==3&&U16(table+typeOff+4)==1&&U16(table+typeOff+8)==1){
                const int reg=U16(entry+6);
                if(U16(table+typeOff)==1&&U16(table+typeOff+6)==4){
                    if(!_stricmp(name,"DiffuseMin"))result.carMin=reg;
                    if(!_stricmp(name,"DiffuseRange"))result.carRange=reg;
                    if(!_stricmp(name,"SpecularMin"))result.carSpecMin=reg;
                    if(!_stricmp(name,"SpecularRange"))result.carSpecRange=reg;
                }
                if(U16(table+typeOff)==0&&U16(table+typeOff+6)==1&&!_stricmp(name,"SpecularPower"))result.carPower=reg;
            }
            if (U16(entry+8) < 4) continue;
            uint16_t cls = U16(table+typeOff), rows = U16(table+typeOff+4), cols = U16(table+typeOff+6);
            if ((cls != 2 && cls != 3) || rows != 4 || cols != 4) continue;
            MatrixInfo matrix{static_cast<int>(U16(entry+6)), cls == 3};
            if (matrix.reg > 252) continue;
            if (!_stricmp(name, "WorldViewProj") || !_stricmp(name, "WorldViewProject") || !_stricmp(name, "WorldViewProjection")) result.wvp = matrix;
            if (!_stricmp(name, "LocalWorld") || !_stricmp(name, "WorldMatrix")) result.world = matrix;
        }
        break;
    }
    return result;
}
ShaderInfo GetShader(IDirect3DDevice9* device) {
    IDirect3DVertexShader9* shader = nullptr;
    if (FAILED(device->GetVertexShader(&shader)) || !shader) return {};
    auto cached = objectCache.find(shader);
    if (cached != objectCache.end()) { shader->Release(); return cached->second; }
    UINT bytes = 0;
    if (FAILED(shader->GetFunction(nullptr, &bytes)) || bytes < 8 || bytes > 262144 || bytes % 4) { shader->Release(); return {}; }
    std::vector<DWORD> code(bytes/4);
    HRESULT hr = shader->GetFunction(code.data(), &bytes);
    if (FAILED(hr)) { shader->Release(); return {}; }
    uint32_t hash = 2166136261u;
    for (DWORD word : code) { hash ^= word; hash *= 16777619u; }
    auto found = shaderCache.find(hash);
    if (found != shaderCache.end()) { objectCache.emplace(shader,found->second); return found->second; }
    ShaderInfo info = ParseShader(code, hash);
    if(x360Active){
        const auto key=X360ShaderCatalog::InstructionHash(code.data(),code.size());
        auto it=x360Receivers.find(key);
        if(it!=x360Receivers.end())info=it->second.info;
        // All supplied grass programs use these same registers, including
        // when the game strips CTAB or loads its compiled effect indirectly.
        if(X360GrassShader::KnownVertex(key)){info.grass=true;info.x360=true;info.wvp={0,true};info.eye=11;info.diffuse=13;info.screen=10;info.world={};}
    }
    shaderCache.emplace(hash, info);
    objectCache.emplace(shader,info);
    if (cfg.diagnostics) Log("VS %08X WVP=c%d (%s) LocalWorld=c%d (%s) worldResource=%d carResource=%d", hash, info.wvp.reg, info.wvp.columns ? "columns" : "rows", info.world.reg, info.world.columns ? "columns" : "rows", worldHashes.count(hash) ? 1 : 0,carHashes.count(hash)?1:0);
    return info;
}
void DiscoverX360Shaders(){
    x360Receivers.clear();x360Ambiguous.clear();
    const auto marker=gameRoot+L"scripts\\X360Stuff.asi";
    const DWORD attr=GetFileAttributesW(marker.c_str());
    const unsigned mode=GetPrivateProfileIntW(L"Compatibility",L"Xbox360",1,iniPath.c_str());
    x360Active=mode==2||(mode==1&&attr!=INVALID_FILE_ATTRIBUTES&&!(attr&FILE_ATTRIBUTE_DIRECTORY));
    if(!x360Active)return;
    struct Effect {const wchar_t* name;bool car;bool grass=false;};
    const Effect effects[]={{L"world.fx.o",false},{L"worldnormalmap.fx.o",false},
        {L"worldreflect.fx.o",false},{L"glassreflectshader.fx.o",false},{L"trees.fx.o",false},
        {L"car.fx.o",true},{L"carnormalmap.fx.o",true},{L"grass.fx.o",false,true}};
    for(const auto& effect:effects){
        std::wstring path=gameRoot+L"FX\\COMPILED\\"+effect.name;
        FILE* file=nullptr;if(_wfopen_s(&file,path.c_str(),L"rb")||!file)continue;
        if(fseek(file,0,SEEK_END)){fclose(file);continue;}
        long length=ftell(file);
        if(length<=0||length>4*1024*1024||fseek(file,0,SEEK_SET)){fclose(file);continue;}
        std::vector<BYTE> bytes(static_cast<size_t>(length));
        bool read=fread(bytes.data(),1,bytes.size(),file)==bytes.size();fclose(file);
        if(!read)continue;
        X360ShaderCatalog::Scan(bytes.data(),bytes.size(),[&](const unsigned char* p,size_t n){
            std::vector<DWORD> code(n/4);memcpy(code.data(),p,n);
            uint32_t hash=2166136261u;for(DWORD w:code){hash^=w;hash*=16777619u;}
            ShaderInfo info=ParseShader(code,hash);
            info.x360=true;info.grass=effect.grass;
            // The low-detail world normal-map technique has no LocalEyePos;
            // its validated WVP still provides the camera position.
            const bool lowDetail=!wcscmp(effect.name,L"worldnormalmap.fx.o")&&info.eye<0&&info.diffuse>=0&&info.screen>=0;
            if(info.wvp.reg<0||(!lowDetail&&info.eye<0)||(effect.car?info.carMin<0:(info.ambient<0&&info.diffuse<0)))return;
            const uint64_t key=X360ShaderCatalog::InstructionHash(code.data(),code.size());
            if(!key||x360Ambiguous.count(key))return;
            auto old=x360Receivers.find(key);
            if(old!=x360Receivers.end()){
                const auto& a=old->second.info;
                if(old->second.car!=effect.car||a.grass!=info.grass||a.screen!=info.screen||a.view!=info.view||a.wvp.reg!=info.wvp.reg||a.wvp.columns!=info.wvp.columns||
                   a.world.reg!=info.world.reg||a.world.columns!=info.world.columns||a.eye!=info.eye||
                   a.ambient!=info.ambient||a.diffuse!=info.diffuse||a.carMin!=info.carMin||a.carRange!=info.carRange||
                   a.carSpecMin!=info.carSpecMin||a.carSpecRange!=info.carSpecRange||a.carPower!=info.carPower){
                    x360Receivers.erase(old);x360Ambiguous.insert(key);return;
                }
            }else x360Receivers.emplace(key,X360Receiver{info,effect.car});
        });
    }
    for(const auto& item:x360Receivers)(item.second.car?carHashes:worldHashes).insert(item.second.info.hash);
}
void DiscoverWorldShaders() {
    HMODULE module = GetModuleHandleW(nullptr);
    const wchar_t* names[]{L"IDI_WORLD_FX",L"IDI_WORLDNORMALMAP_FX",L"IDI_WORLDPRELIT_FX",L"IDI_WORLDREFLECT_FX",L"IDI_WORLDMIN_FX",L"IDI_WORLDNOFOG_FX",L"IDI_WORLDNORMALMAPNOFOG_FX",L"IDI_TREE_FX",L"IDI_CAR_FX",L"IDI_OVERBRIGHT_FX",L"IDI_RUNWAYLIGHT_FX"};
    for (auto name : names) {
        HRSRC resource = FindResourceW(module,name,RT_RCDATA);
        if (!resource) continue;
        auto data = static_cast<const BYTE*>(LockResource(LoadResource(module,resource)));
        size_t bytes = SizeofResource(module,resource);
        if (!data) continue;
        for (size_t i=0;i+8<=bytes;i+=4) {
            auto version = U32(data+i);
            if (version != 0xfffe0101 && version != 0xfffe0200 && version != 0xfffe0300) continue;
            size_t end = i+4;
            for (;end+4<=bytes && end-i<65536;end+=4) if (U32(data+end)==0x0000ffff) break;
            if (end+4>bytes || U32(data+end)!=0x0000ffff) continue;
            std::vector<DWORD> code((end-i)/4+1);
            memcpy(code.data(),data+i,code.size()*4);
            uint32_t hash=2166136261u;
            for (DWORD word:code) { hash^=word; hash*=16777619u; }
            bool car=!wcscmp(name,L"IDI_CAR_FX");
            bool emissive=!wcscmp(name,L"IDI_OVERBRIGHT_FX")||!wcscmp(name,L"IDI_RUNWAYLIGHT_FX");
            if (ParseShader(code,hash).wvp.reg>=0 && (car?carHashes:emissive?emissiveHashes:worldHashes).insert(hash).second) Log("%s resource %ls: shader %08X",car?"Car":emissive?"Emissive":"World",name,hash);
        }
    }
    DiscoverX360Shaders();
    Log("World shader candidates from named resources: %zu",worldHashes.size());
    Log("Vehicle shader candidates from named resources: %zu",carHashes.size());
    rainShaderHashes.clear();
    if(HRSRC res=FindResourceW(module,L"IDI_RAIN_DROP_FX",RT_RCDATA)){
        auto data=static_cast<const BYTE*>(LockResource(LoadResource(module,res)));size_t bytes=SizeofResource(module,res);
        if(data)for(size_t i=0;i+8<=bytes;i+=4){
            auto version=U32(data+i);if(version!=0xffff0101&&version!=0xffff0104&&version!=0xffff0200&&version!=0xffff0300)continue;
            size_t end=i+4;for(;end+4<=bytes&&end-i<65536;end+=4)if(U32(data+end)==0x0000ffff)break;
            if(end+4>bytes||U32(data+end)!=0x0000ffff)continue;
            uint32_t hash=2166136261u;for(size_t j=i;j<=end;j+=4){hash^=U32(data+j);hash*=16777619u;}rainShaderHashes.insert(hash);
        }
    }
    Log("Native rain shader candidates: %zu",rainShaderHashes.size());
}

bool HasDiffuseSampler0(IDirect3DDevice9* d) {
    IDirect3DPixelShader9* shader=nullptr;
    if(FAILED(d->GetPixelShader(&shader))||!shader)return false;
    auto cached=diffuseSamplerCache.find(shader);
    if(cached!=diffuseSamplerCache.end()) { shader->Release(); return cached->second; }
    bool diffuse=false;
    UINT bytes=0;
    if(SUCCEEDED(shader->GetFunction(nullptr,&bytes))&&bytes>=8&&bytes<=262144&&bytes%4==0) {
        std::vector<DWORD> code(bytes/4);
        if(SUCCEEDED(shader->GetFunction(code.data(),&bytes))) {
            for(size_t i=1;i+2<code.size();++i) {
                if((code[i]&0xffff)!=0xfffe||code[i+1]!=0x42415443)continue;
                size_t words=(code[i]>>16)&0x7fff;
                if(words<8||i+1+words>code.size())continue;
                const BYTE* table=reinterpret_cast<const BYTE*>(&code[i+2]);
                size_t length=(words-1)*4;
                if(U32(table)!=28)continue;
                uint32_t count=U32(table+12),offset=U32(table+16);
                if(offset>length||count>(length-offset)/20)continue;
                for(uint32_t n=0;n<count;++n) {
                    const BYTE* entry=table+offset+n*20;
                    uint32_t name=U32(entry),type=U32(entry+12);
                    if(name>=length||type>length||length-type<16||!memchr(table+name,0,length-name))continue;
                    if(U16(entry+4)==3&&U16(entry+6)==0&&U16(entry+8)==1&&U16(table+type+2)==12&&
                        !_stricmp(reinterpret_cast<const char*>(table+name),"diffuse_sampler"))diffuse=true;
                }
                break;
            }
        }
    }
    if(diffuseSamplerCache.size()<1024)diffuseSamplerCache.emplace(shader,diffuse);
    else shader->Release();
    return diffuse;
}
#include "NativeShadowControl.h"
bool Compile(IDirect3DDevice9* d) {
    if (compileAttempted) return lightVS && lightPS;
    compileAttempted = true;
    D3DCAPS9 caps{};
    if (FAILED(d->GetDeviceCaps(&caps)) || caps.VertexShaderVersion < D3DVS_VERSION(3,0) || caps.PixelShaderVersion < D3DPS_VERSION(3,0)) { Log("Shader Model 3 unavailable"); return false; }
    auto compile = [](const wchar_t* filename, const char* target, ID3DBlob** blob,bool textured=false,bool compact=false,bool vehicleHeadlight=false,bool noSurfaceHighlights=false) {
        ID3DBlob* errors = nullptr;
        std::wstring path=shaderFolder+filename;
        D3D_SHADER_MACRO defines[5]{}; unsigned defineCount=0;
        if(textured)defines[defineCount++]={"TEXTURED","1"};
        if(compact)defines[defineCount++]={"COMPACT_LIGHTS","1"};
        if(vehicleHeadlight)defines[defineCount++]={"VEHICLE_RECEIVER","1"};
        if(noSurfaceHighlights)defines[defineCount++]={"DISABLE_SURFACE_HIGHLIGHTS","1"};
        HRESULT hr = D3DCompileFromFile(path.c_str(), defineCount?defines:nullptr, D3D_COMPILE_STANDARD_FILE_INCLUDE, "main", target, D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, blob, &errors);
        Log("Shader %ls textured=%d compile result=%08X",filename,textured,static_cast<unsigned>(hr));
        if (errors) { Log("Shader compiler: %s", static_cast<const char*>(errors->GetBufferPointer())); errors->Release(); }
        return SUCCEEDED(hr);
    };
    auto pixel=[&](const wchar_t* filename,IDirect3DPixelShader9** shader,bool textured) {
        ID3DBlob* blob=nullptr;
        if(compile(filename,"ps_3_0",&blob,textured)) {
            d->CreatePixelShader(static_cast<const DWORD*>(blob->GetBufferPointer()),shader);blob->Release();blob=nullptr;
        }
        if(!*shader&&textured&&!wcscmp(filename,L"PointLightPS.hlsl")) {
            Log("Point lights: full-budget fallback without surface highlights");
            if(compile(filename,"ps_3_0",&blob,true,false,false,true)) {
                d->CreatePixelShader(static_cast<const DWORD*>(blob->GetBufferPointer()),shader);blob->Release();blob=nullptr;
            }
        }
        if(!*shader) {
            Log("Point lights: compact shader fallback for %ls textured=%d",filename,textured);
            if(compile(filename,"ps_3_0",&blob,textured,true)) {
                d->CreatePixelShader(static_cast<const DWORD*>(blob->GetBufferPointer()),shader);blob->Release();blob=nullptr;
                if(*shader&&(!wcscmp(filename,L"PointLightPS.hlsl")||!wcscmp(filename,L"VehicleLightPS.hlsl")))compactPointLights=true;
            }
        }
    };
    auto spotlight=[&](IDirect3DPixelShader9** shader,bool textured,bool vehicle) {
        ID3DBlob* blob=nullptr;
        if(compile(L"HeadlightPS.hlsl","ps_3_0",&blob,textured,false,vehicle)) {
            HRESULT hr=d->CreatePixelShader(static_cast<const DWORD*>(blob->GetBufferPointer()),shader);
            blob->Release();
            Log("Headlight pass: textured=%d vehicle=%d create=%08X",textured,vehicle,static_cast<unsigned>(hr));
        }
    };
    ID3DBlob* vs = nullptr; ID3DBlob* tint = nullptr; ID3DBlob* flare=nullptr;
    if (compile(L"LampFlarePS.hlsl","ps_3_0",&flare)) { d->CreatePixelShader(static_cast<const DWORD*>(flare->GetBufferPointer()),&flarePS); flare->Release(); }
    ID3DBlob* moon=nullptr;
    if (compile(L"MoonPS.hlsl","ps_3_0",&moon)) {d->CreatePixelShader(static_cast<const DWORD*>(moon->GetBufferPointer()),&moonPS);moon->Release();}
    pixel(L"VehicleLightPS.hlsl",&carPS,false);
    if (compile(L"TestTint.hlsl", "ps_3_0", &tint)) {
        d->CreatePixelShader(static_cast<const DWORD*>(tint->GetBufferPointer()), &tintPS);
        tint->Release();
    }
    if (compile(L"PointLightVS.hlsl", "vs_3_0", &vs)) {
        d->CreateVertexShader(static_cast<const DWORD*>(vs->GetBufferPointer()), &lightVS);
    }
    if (vs) vs->Release();
    pixel(L"PointLightPS.hlsl",&lightPS,false);
    ID3DBlob* tvs=nullptr;
    if(compile(L"PointLightVS.hlsl","vs_3_0",&tvs,true)) { d->CreateVertexShader(static_cast<const DWORD*>(tvs->GetBufferPointer()),&texturedVS); tvs->Release(); }
    pixel(L"PointLightPS.hlsl",&texturedWorldPS,true);
    pixel(L"BuildingWindowPS.hlsl",&windowPS,true);
    pixel(L"BuildingEmissivePS.hlsl",&emissivePS,false);
    ID3DBlob* evs=nullptr;
    if(compile(L"BuildingEmissiveVS.hlsl","vs_3_0",&evs,false)){d->CreateVertexShader(static_cast<const DWORD*>(evs->GetBufferPointer()),&emissiveVS);evs->Release();evs=nullptr;}
    if(compile(L"BuildingEmissiveVS.hlsl","vs_3_0",&evs,true)){d->CreateVertexShader(static_cast<const DWORD*>(evs->GetBufferPointer()),&emissiveColorVS);evs->Release();}
    pixel(L"VehicleLightPS.hlsl",&texturedCarPS,true);
    spotlight(&headlightPS,false,false);
    spotlight(&headlightCarPS,false,true);
    spotlight(&texturedHeadlightPS,true,false);
    spotlight(&texturedHeadlightCarPS,true,true);
    Log("Independent lighting shaders: textured world=%d vehicle=%d",texturedVS&&texturedWorldPS,texturedVS&&texturedCarPS);
    Log("Custom shader status: %s", lightVS && lightPS ? "ready" : "failed");
    return lightVS && lightPS;
}
bool Matrix(IDirect3DDevice9* d, MatrixInfo info, float out[16]) {
    if (info.reg < 0 || FAILED(d->GetVertexShaderConstantF(info.reg, out, 4))) return false;
    if (!info.columns) for (int r=0;r<4;++r) for (int c=r+1;c<4;++c) std::swap(out[r*4+c],out[c*4+r]);
    for (int i=0;i<16;++i) if (!std::isfinite(out[i])) return false;
    return true;
}
bool CameraPosition(IDirect3DDevice9* d,const ShaderInfo& shader,const float* wvp,const float* world,float eye[3]) {
    float raw[4]{};
    if (shader.eye>=0 && SUCCEEDED(d->GetVertexShaderConstantF(shader.eye,raw,1)) && std::isfinite(raw[0]) && std::isfinite(raw[1]) && std::isfinite(raw[2]) && (fabsf(raw[0])+fabsf(raw[1])+fabsf(raw[2])>1)) {
        memcpy(eye,raw,12);
    } else {
        const float* a=wvp; const float* b=wvp+4; const float* c=wvp+12;
        auto cross=[](const float* u,const float* v,float* r){r[0]=u[1]*v[2]-u[2]*v[1];r[1]=u[2]*v[0]-u[0]*v[2];r[2]=u[0]*v[1]-u[1]*v[0];};
        float bc[3],ca[3],ab[3]; cross(b,c,bc); cross(c,a,ca); cross(a,b,ab);
        float det=a[0]*bc[0]+a[1]*bc[1]+a[2]*bc[2]; if (fabsf(det)<1e-7f) return false;
        for (int k=0;k<3;++k) eye[k]=(-a[3]*bc[k]-b[3]*ca[k]-c[3]*ab[k])/det;
    }
    if (shader.world.reg>=0) { float p[3]{eye[0],eye[1],eye[2]}; for (int k=0;k<3;++k) eye[k]=world[k*4]*p[0]+world[k*4+1]*p[1]+world[k*4+2]*p[2]+world[k*4+3]; }
    return std::isfinite(eye[0])&&std::isfinite(eye[1])&&std::isfinite(eye[2])&&fabsf(eye[0])<20000&&fabsf(eye[1])<20000&&fabsf(eye[2])<5000;
}
bool Invert4(const float* m,float* inverse) {
    double a[4][8]{};
    for (int r=0;r<4;++r) { for(int c=0;c<4;++c) a[r][c]=m[r*4+c]; a[r][4+r]=1; }
    for(int c=0;c<4;++c) {
        int pivot=c; for(int r=c+1;r<4;++r) if(fabs(a[r][c])>fabs(a[pivot][c])) pivot=r;
        if(fabs(a[pivot][c])<1e-10) return false;
        for(int k=0;k<8;++k) std::swap(a[c][k],a[pivot][k]);
        double div=a[c][c]; for(int k=0;k<8;++k) a[c][k]/=div;
        for(int r=0;r<4;++r) if(r!=c) { double f=a[r][c]; for(int k=0;k<8;++k) a[r][k]-=f*a[c][k]; }
    }
    for(int r=0;r<4;++r) for(int c=0;c<4;++c) { inverse[r*4+c]=static_cast<float>(a[r][c+4]); if(!std::isfinite(inverse[r*4+c])) return false; }
    return true;
}
float EyeDistanceSquared(const float* a,const float* b) {
    float d=0;for(int k=0;k<3;++k) {float v=a[k]-b[k];d+=v*v;}return d;
}
const ViewReference* StableView() {
    const ViewReference* best=nullptr;
    for(const auto& ref:stableReferences)
        if(ref.target==targetIdentity&&ref.width==targetWidth&&ref.height==targetHeight&&frameIndex-ref.frame<=2&&(!best||ref.hits>best->hits))best=&ref;
    return best;
}
bool PlausibleWorldEye(const float eye[3]) {
    if(const auto* ref=StableView())if(EyeDistanceSquared(eye,ref->eye)<100.f*100.f)return true;
    if(activeHeadlights.empty())return true;
    for(const auto& beam:activeHeadlights)if(EyeDistanceSquared(eye,beam.vehicleCenter)<350.f*350.f)return true;
    return false;
}
bool ReadX360View(IDirect3DDevice9* d,const ShaderInfo& shader,float view[16]) {
    if(!shader.x360||shader.view<0||FAILED(d->GetVertexShaderConstantF(shader.view,view,3)))return false;
    view[12]=view[13]=view[14]=0;view[15]=1;
    for(int i=0;i<12;++i)if(!std::isfinite(view[i]))return false;
    return true;
}
void CaptureX360View(IDirect3DDevice9* d,const ShaderInfo& shader,ViewReference& ref) {
    if(ref.hasView)return;
    float view[16]{};if(!ReadX360View(d,shader,view))return;
    float error=0;for(int r=0;r<3;++r){float v=view[r*4+3];for(int c=0;c<3;++c)v+=view[r*4+c]*ref.eye[c];error+=v*v;}
    if(error<16.f)ref.hasView=Invert4(view,ref.inverseView);
}
void RememberView(IDirect3DDevice9* d,const ShaderInfo& shader,const float* wvp,const float* world,const float eye[3]) {
    if(shader.world.reg>=0 || !targetIdentity || !PlausibleWorldEye(eye))return;
    for(auto& ref:references) if(ref.target==targetIdentity&&memcmp(ref.vp,wvp,64)==0) { ++ref.hits; CaptureX360View(d,shader,ref); return; }
    if(references.size()>=64) return;
    ShaderInfo cameraShader=shader; cameraShader.eye=-1;
    float derived[3]; if(!CameraPosition(d,cameraShader,wvp,world,derived)) return;
    float error=0; for(int k=0;k<3;++k) { float v=eye[k]-derived[k]; error+=v*v; } if(error>100) return;
    ViewReference ref{}; if(!Invert4(wvp,ref.inverse)) return;
    memcpy(ref.vp,wvp,64); memcpy(ref.eye,eye,12); ref.width=targetWidth;ref.height=targetHeight;ref.frame=frameIndex;ref.target=targetIdentity;ref.hits=1;
    CaptureX360View(d,shader,ref);references.push_back(ref);
}
void FinalizeViews() {
    std::vector<ViewReference> next;
    for(const auto& ref:references) {
        if(ref.hits<4||!PlausibleWorldEye(ref.eye)) continue;
        auto it=std::find_if(next.begin(),next.end(),[&](const ViewReference& other){return other.target==ref.target;});
        if(it==next.end()) next.push_back(ref); else if(ref.hits>it->hits) *it=ref;
    }
    for(const auto& old:stableReferences) {
        if(frameIndex-old.frame>1) continue;
        if(std::none_of(next.begin(),next.end(),[&](const ViewReference& v){return v.target==old.target;})) next.push_back(old);
    }
    stableReferences=std::move(next); references.clear();frameVehicleReferences.clear();
}
bool VehicleWorld(IDirect3DDevice9* d,const ShaderInfo& shader,const float wvp[16],float world[16],float eye[3]) {
    float localEye[4]{};
    if(shader.eye<0 || FAILED(d->GetVertexShaderConstantF(shader.eye,localEye,1))) {
        ShaderInfo derived=shader;derived.eye=-1;derived.world.reg=-1;
        if(!CameraPosition(d,derived,wvp,world,localEye))return false;
    }
    float matrixEye[3]{};ShaderInfo derived=shader;derived.eye=-1;derived.world.reg=-1;
    const bool matrixEyeValid=shader.x360&&CameraPosition(d,derived,wvp,world,matrixEye);
    for(int k=0;k<3;++k) if(!std::isfinite(localEye[k])) {if(!matrixEyeValid)return false;memcpy(localEye,matrixEye,12);break;}
    if(shader.world.reg>=0) {
        if(!Matrix(d,shader.world,world)) return false;
        for(int k=0;k<3;++k) eye[k]=world[k*4]*localEye[0]+world[k*4+1]*localEye[1]+world[k*4+2]*localEye[2]+world[k*4+3];
        return true;
    }
    float nativeView[16]{};const bool hasNativeView=ReadX360View(d,shader,nativeView);
    float best=1e9f; bool found=false;ViewReference chosen{};
    auto examine=[&](const ViewReference* views,size_t count,float penalty) {
    for(size_t index=0;index<count;++index) {
        const auto& ref=views[index];
        if(frameIndex-ref.frame>2 || ref.target!=targetIdentity || ref.width!=targetWidth || ref.height!=targetHeight) continue;
        if(ref.hits<4)continue;
        for(int attempt=0;attempt<(hasNativeView&&ref.hasView?2:1);++attempt){
        float model[16]{};const float* left=attempt?ref.inverseView:ref.inverse;const float* right=attempt?nativeView:wvp;
        for(int r=0;r<4;++r) for(int c=0;c<4;++c) { double v=0; for(int k=0;k<4;++k) v+=static_cast<double>(left[r*4+k])*right[k*4+c]; model[r*4+c]=static_cast<float>(v); }
        bool valid=true; for(float v:model) if(!std::isfinite(v)) valid=false;
        if(!valid || fabsf(model[12])>.03f || fabsf(model[13])>.03f || fabsf(model[14])>.03f || fabsf(model[15]-1)>.05f) continue;
        for(int r=0;r<3;++r) { float n=0; for(int c=0;c<3;++c)n+=model[r*4+c]*model[r*4+c]; if(n<.45f||n>2.25f) valid=false; }
        for(int r=0;r<3;++r)for(int s=r+1;s<3;++s) {
            float dot=0;for(int c=0;c<3;++c)dot+=model[r*4+c]*model[s*4+c];
            if(fabsf(dot)>.25f)valid=false;
        }
        if(!valid) continue;
        float error=0;
        for(int k=0;k<3;++k) { float x=model[k*4]*localEye[0]+model[k*4+1]*localEye[1]+model[k*4+2]*localEye[2]+model[k*4+3]-ref.eye[k]; error+=x*x; }
        // A projection-derived eye alone cannot distinguish stale camera
        // references. Use it only with a current-frame X360 reference.
        if(matrixEyeValid&&ref.frame==frameIndex){float alt=0;for(int k=0;k<3;++k){float x=model[k*4]*matrixEye[0]+model[k*4+1]*matrixEye[1]+model[k*4+2]*matrixEye[2]+model[k*4+3]-ref.eye[k];alt+=x*x;}error=std::min(error,alt);}
        if(error>100) continue;
        float score=error+penalty+4.f/static_cast<float>(ref.hits)+(hasNativeView&&ref.hasView&&!attempt?.25f:0.f);
        if(score<best) { best=score; memcpy(world,model,64); memcpy(eye,ref.eye,12); chosen=ref;found=true; }
        }
    }
    };
    auto latched=frameVehicleReferences.find(targetIdentity);
    if(latched!=frameVehicleReferences.end())examine(&latched->second,1,0.f);
    if(!found)examine(references.data(),references.size(),1.f);
    if(!found)examine(stableReferences.data(),stableReferences.size(),2.f);
    if(found&&chosen.frame==frameIndex&&latched==frameVehicleReferences.end())frameVehicleReferences.emplace(targetIdentity,chosen);
    return found;
}
bool ResolveWorldDraw(IDirect3DDevice9* d,const ShaderInfo& shader,const float wvp[16],float world[16],float eye[3],bool& localObject) {
    localObject=false;
    if(!CameraPosition(d,shader,wvp,world,eye))return false;
    const ViewReference* previous=StableView();
    auto latched=frameVehicleReferences.find(targetIdentity);
    const ViewReference* current=latched==frameVehicleReferences.end()?nullptr:&latched->second;
    if(shader.world.reg>=0) {
        if(current)memcpy(eye,current->eye,12);
        else if(previous)memcpy(eye,previous->eye,12);
        localObject=true;return true;
    }
    float candidate[3]{eye[0],eye[1],eye[2]};
    ShaderInfo derived=shader;derived.eye=-1;
    float fromMatrix[3]{};
    bool consistent=CameraPosition(d,derived,wvp,world,fromMatrix)&&EyeDistanceSquared(candidate,fromMatrix)<16.f;
    if(consistent&&PlausibleWorldEye(candidate))RememberView(d,shader,wvp,world,candidate);
    if(!current&&previous&&consistent&&EyeDistanceSquared(candidate,previous->eye)<25.f*25.f) {
        ViewReference ref{};if(Invert4(wvp,ref.inverse)) {
            memcpy(ref.vp,wvp,64);memcpy(ref.eye,candidate,12);ref.width=targetWidth;ref.height=targetHeight;ref.frame=frameIndex;ref.target=targetIdentity;ref.hits=4;
            CaptureX360View(d,shader,ref);current=&frameVehicleReferences.emplace(targetIdentity,ref).first->second;
        }
    }
    if(!current&&!previous) {
        for(const auto& ref:references)if(ref.target==targetIdentity&&ref.hits>=4&&PlausibleWorldEye(ref.eye)&&(!current||ref.hits>current->hits))current=&ref;
        if(current)current=&frameVehicleReferences.emplace(targetIdentity,*current).first->second;
    }
    const ViewReference* anchor=current?current:previous;
    if(anchor&&consistent&&EyeDistanceSquared(candidate,anchor->eye)<4.f) {
        memcpy(eye,anchor->eye,12);memcpy(latestEye,eye,12);return true;
    }
    // Static geometry already supplies its world-space projection. Do not
    // reject an otherwise self-consistent draw just because this frame's
    // dominant view has not been observed yet.
    if(consistent&&PlausibleWorldEye(candidate)&&(!anchor||EyeDistanceSquared(candidate,anchor->eye)<25.f*25.f)){
        memcpy(eye,candidate,12);memcpy(latestEye,eye,12);return true;
    }
    if(!anchor) {++rejectedLocalViews;return false;}
    if(!VehicleWorld(d,shader,wvp,world,eye)) {++rejectedLocalViews;return false;}
    localObject=true;++reconstructedWorldDraws;
    memcpy(latestEye,anchor->eye,12);
    return true;
}
bool MainTarget() { return backWidth && backHeight && targetWidth==backWidth && targetHeight==backHeight; }
void SampleNativeLighting(IDirect3DDevice9* d,const ShaderInfo& shader) {
    if(!MainTarget() || nativeSamples>=32 || shader.ambient<0 || shader.diffuse<0) return;
    float a[4],b[4];
    if(FAILED(d->GetVertexShaderConstantF(shader.ambient,a,1)) || FAILED(d->GetVertexShaderConstantF(shader.diffuse,b,1))) return;
    for(int i=0;i<3;++i) if(!std::isfinite(a[i])||!std::isfinite(b[i])||a[i]<0||b[i]<0||a[i]>8||b[i]>8) return;
    NativeTOD::RestoreMoonGateColors(a,b);
    auto lum=[](const float* p){return .2126f*p[0]+.7152f*p[1]+.0722f*p[2];};
    ambientSum+=lum(a); diffuseSum+=lum(b); ++nativeSamples;
}
void FinalizeNativeLighting() {
    static ULONGLONG then=0;
    ULONGLONG now=GetTickCount64(); float dt=then?std::min(.25f,static_cast<float>(now-then)/1000.f):.016f; then=now;
    float wetTarget=cfg.wetOverride>=0.f?cfg.wetOverride:(lastRainDraw&&now-lastRainDraw<1000?1.f:0.f);
    wetSurface+=std::clamp(wetTarget-wetSurface,-dt/15.f,dt/2.f);
    if(nativeSamples) {
        nativeAmbient=ambientSum/nativeSamples; nativeDiffuse=diffuseSum/nativeSamples; nativeValid=true;
        float brightness=nativeAmbient+nativeDiffuse;
        auto latch=[&](bool& night,float& dayTime,float threshold) {
            if(brightness<=threshold) {night=true;dayTime=0;}
            else if(brightness>threshold+.10f) {dayTime+=dt;if(dayTime>=.75f)night=false;}
            else dayTime=0;
        };
        latch(shadowNight,shadowDayTime,cfg.shadowNightThreshold);
    }
    nativeSamples=0; ambientSum=diffuseSum=0;
    float target=1;
    if(cfg.nativeGate&&nativeValid&&!cfg.forceNight) {
        float x=std::clamp((nativeAmbient+nativeDiffuse-cfg.nightBrightness)/(cfg.dayBrightness-cfg.nightBrightness),0.f,1.f);
        target=1-x;
    }
    bool old=lampFactor>.01f;
    lampFactor+=std::clamp(target-lampFactor,-dt/.20f,dt/.20f);
    float windowTarget=0;
    if(cfg.forceNight)windowTarget=1;
    else if(nativeValid) {
        float x=std::clamp((nativeAmbient+nativeDiffuse-cfg.windowNight)/(cfg.windowDay-cfg.windowNight),0.f,1.f);
        windowTarget=1-x;
    }
    windowFactor+=std::clamp(windowTarget-windowFactor,-dt/.25f,dt/.25f);
    if(old!=(lampFactor>.01f)) streetSelections.clear();
    flaredTargets.clear();
    moonTargets.clear();
}
const LampProfile* ProfileFor(const StreetLamp& p) {
    int index=static_cast<int>(p.kind)-static_cast<int>(LampKind::TunnelRunning);
    if(index>=0&&index<3) {
        uint64_t key=((p.ownerKey>>32)<<8)|static_cast<unsigned>(index);
        auto found=tunnelSectionProfiles.find(key);
        return found!=tunnelSectionProfiles.end()?&found->second:&cfg.tunnelProfiles[index];
    }
    if(p.kind==LampKind::Flood)return &cfg.floodProfile;
    if(p.kind==LampKind::FloodBulb)return &cfg.floodBulbProfile;
    if(p.kind==LampKind::CeilingBulb)return &cfg.ceilingBulbProfile;
    if(p.kind==LampKind::Gas)return &cfg.gasProfile;
    if(p.kind==LampKind::AmberBeacon)return &cfg.amberBeaconProfile;
    if(p.kind==LampKind::Facade)return &cfg.facadeProfile;
    if(p.kind==LampKind::Sign)return &cfg.signProfile;
    if(p.kind==LampKind::Hazard)return &cfg.hazardProfile;
    if(p.kind==LampKind::Neon)return &cfg.neonProfile;
    if(p.kind==LampKind::Marquee)return &cfg.marqueeProfile;
    if(p.kind==LampKind::BillboardSpot)return &cfg.billboardSpotProfile;
    if(p.kind==LampKind::EmissiveSpill)return &cfg.emissiveSpillProfile;
    if(p.kind==LampKind::ParkDecor)return &cfg.parkDecorProfile;
    if(p.kind==LampKind::WindowSpill)return &cfg.windowSpillProfile;
    return nullptr;
}
#include "AreaLighting.h"
const float* LampColor(const StreetLamp& p,float& radius,float& factor) {
    factor=cfg.nativeGate?lampFactor:1.f;
    if(ColoredEmission(p.kind)||(cfg.nativeGate&&(p.kind==LampKind::Neon||p.kind==LampKind::BillboardSpot)))factor=NativeTOD::BuildingEmissionFactor();
    if(p.ownerKey&&((!disabledOwners.empty()&&disabledOwners.count(p.ownerKey))||(!nativeDisabledOwners.empty()&&nativeDisabledOwners.count(p.ownerKey)))) {
        factor=0; radius=cfg.streetRadius; return cfg.streetColor;
    }
    if(p.editorIndex>=0&&static_cast<size_t>(p.editorIndex)<editorLamps.size()) {
        const auto& e=editorLamps[p.editorIndex];radius=e.radius;
        factor=e.enabled?(e.alwaysOn?1.f:factor):0.f;
        return e.color;
    }
    if(p.iniIndex>=0&&static_cast<size_t>(p.iniIndex)<iniLamps.size()) {
        const auto& e=iniLamps[p.iniIndex];radius=e.radius;factor=e.enabled?(e.alwaysOn?1.f:factor):0.f;return e.color;
    }
    if(p.areaIndex>=0&&static_cast<size_t>(p.areaIndex)<areaStyles.size()) {
        const auto& e=areaStyles[p.areaIndex];radius=e.radius;factor=e.enabled?(e.alwaysOn?1.f:factor):0.f;
        if(p.kind==LampKind::AmberBeacon&&cfg.nativeFlareLights)for(const auto& flare:nativeFlareActive) {
            float point[3]{p.x,p.y,p.z};if(EyeDistanceSquared(point,flare.p)<2.25f&&flare.visibility>.01f){factor*=1.f-flare.visibility;break;}
        }
        return e.color;
    }
    if(p.kind==LampKind::Signal) { radius=cfg.signalRadius; factor=cfg.signals?1.f:0.f; return cfg.signalColor; }
    if(p.kind==LampKind::AmberBeacon) {
        const auto& profile=cfg.amberBeaconProfile;
        radius=profile.radius;
        factor=profile.enabled?(profile.alwaysOn?1.f:factor):0.f;
        if(cfg.nativeFlareLights)for(const auto& flare:nativeFlareActive) {
            float point[3]{p.x,p.y,p.z};
            if(EyeDistanceSquared(point,flare.p)<2.25f&&flare.visibility>.01f) {factor*=1.f-flare.visibility;break;}
        }
        return profile.color;
    }
    if(const auto* profile=ProfileFor(p)) {
        radius=profile->radius;
        factor=cfg.fixtures&&profile->enabled?(profile->alwaysOn?1.f:factor):0.f;
        if((ColoredEmission(p.kind)||(p.kind==LampKind::Neon&&cfg.nativeNeonColors))&&p.nativeRGB){
            thread_local float nativeColor[4];nativeColor[0]=((p.nativeRGB>>16)&255)/255.f;nativeColor[1]=((p.nativeRGB>>8)&255)/255.f;nativeColor[2]=(p.nativeRGB&255)/255.f;nativeColor[3]=profile->color[3];return nativeColor;
        }
        return profile->color;
    }
    if(p.kind==LampKind::Fixture) { radius=cfg.fixtureRadius; if(!cfg.fixtures) factor=0; return cfg.fixtureColor; }
    radius=cfg.streetRadius; return cfg.streetColor;
}
bool NativeFlareHasStatic(const NativeFlareLight& flare) {
    int x=static_cast<int>(floorf(flare.p[0]/32)),y=static_cast<int>(floorf(flare.p[1]/32));
    for(int a=x-1;a<=x+1;++a)for(int b=y-1;b<=y+1;++b) {
        auto edited=editorOriginalGrid.find(CellKey(a,b));
        if(edited!=editorOriginalGrid.end())for(int id:edited->second) {
            const auto& p=originalStreetLamps[id];float xyz[3]{p.x,p.y,p.z};
            if(EyeDistanceSquared(xyz,flare.p)<2.25f)return true;
        }
        auto cell=streetGrid.find(CellKey(a,b));if(cell==streetGrid.end())continue;
        for(int id:cell->second) {
            const auto& p=streetLamps[id];float xyz[3]{p.x,p.y,p.z};
            if(flare.type>=13&&!(p.kind==LampKind::Hazard&&cfg.hazardProfile.enabled&&lampFactor>.01f&&(flare.type==15||flare.type==18||flare.type==20)))continue;
            if(EyeDistanceSquared(xyz,flare.p)<2.25f)return true;
        }
    }
    return false;
}
unsigned StreetConstants(const float eye[3],float lights[LightRegisterCount][4],float envelope,bool stableReceiver,bool cameraReceiver=false) {
    for(int k=0;k<3;++k)if(!std::isfinite(eye[k])||fabsf(eye[k])>20000.f)return 0;
    if(packetFrame!=frameIndex) { framePackets.clear(); packetFrame=frameIndex; }
    EyeKey eyeKey{}; memcpy(&eyeKey,eye,12);
    memcpy(&eyeKey.envelope,&envelope,4);
    if(cameraReceiver)eyeKey={static_cast<uint32_t>(targetIdentity),0,0,UINT_MAX};
    auto packet=framePackets.find(eyeKey);
    if(packet!=framePackets.end()) {
        memcpy(lights,packet->second.values,sizeof(packet->second.values));
        return packet->second.count;
    }
    int sx=static_cast<int>(floorf(eye[0]/8)), sy=static_cast<int>(floorf(eye[1]/8));
    int sz=static_cast<int>(floorf(eye[2]/8));
    auto part=[](int v){return static_cast<uint64_t>(static_cast<uint32_t>(v)&0x1fffff);};
    auto key=(part(sx)<<42)|(part(sy)<<21)|part(sz); auto found=streetSelections.find(key);
    if (found==streetSelections.end()) {
        float x=sx*8.f+4,y=sy*8.f+4,z=sz*8.f+4;
        float radius=cfg.activation+7.f;
        int loX=static_cast<int>(floorf((x-radius)/32)),hiX=static_cast<int>(floorf((x+radius)/32));
        int loY=static_cast<int>(floorf((y-radius)/32)),hiY=static_cast<int>(floorf((y+radius)/32));
        StreetSelection selected;
        for (int gx=loX;gx<=hiX;++gx) for (int gy=loY;gy<=hiY;++gy) {
            auto cell=streetGrid.find(CellKey(gx,gy)); if (cell==streetGrid.end()) continue;
            for (int id:cell->second) { const auto& p=streetLamps[id]; float dx=p.x-x,dy=p.y-y,dz=p.z-z; float d2=dx*dx+dy*dy+dz*dz; if (d2<=radius*radius) selected.push_back(id); }
        }
        if (streetSelections.size()>512) streetSelections.clear();
        found=streetSelections.emplace(key,selected).first;
    }
    std::vector<std::pair<float,int>> nearest;
    for (int id:found->second) {
        const auto& p=streetLamps[id]; float r,f; const float* color=LampColor(p,r,f); if(f<=.01f||color[3]<=0) continue;
        if(p.editorIndex>=0&&!editorLamps[p.editorIndex].dynamic)continue;
        if(p.iniIndex>=0&&!iniLamps[p.iniIndex].dynamic)continue;
        if(p.areaIndex>=0&&!areaStyles[p.areaIndex].dynamic)continue;
        if(ClusteredLamp(p.kind)) {
            auto representative=floodRepresentatives.find(ClusterKey(p));
            if(representative!=floodRepresentatives.end()&&representative->second!=id)continue;
        }
        float dx=p.x-eye[0],dy=p.y-eye[1],dz=p.z-eye[2];
        float distance=sqrtf(dx*dx+dy*dy+dz*dz);
        if(envelope>=0.f&&distance>=r+envelope)continue;
        if(distance<cfg.activation) {
            float priority=p.kind==LampKind::FloodBulb?8.f:p.kind==LampKind::AmberBeacon?6.f:p.kind==LampKind::WindowSpill?-8.f:0.f;
            float visibility=LightSelection::LinearFade(distance,cfg.activation,cfg.selectionFade);
            if(envelope>=0.f)visibility=std::min(visibility,LightSelection::LinearFade(distance,r+envelope,4.f));
            if(visibility<=0.f)continue;
            nearest.emplace_back(LightSelection::Score(distance+std::max(0.f,distance-r)*.5f-std::min(r,40.f)*.35f-priority,visibility,cfg.rankFade),id);
        }
    }
    if(cfg.nativeFlareLights&&cfg.nativeFlareIntensity>0)for(size_t i=0;i<nativeFlareActive.size();++i) {
        const auto& flare=nativeFlareActive[i];
        if(flare.staticMatch)continue;
        if(!cfg.nativeRedFlares&&(flare.type==15||flare.type==18||flare.type==20))continue;
        float d=sqrtf(EyeDistanceSquared(flare.p,eye));
        if(flare.visibility>.01f&&d<90.f&&(envelope<0.f||d<cfg.nativeFlareRadius+envelope)){
            float visibility=LightSelection::LinearFade(d,90.f,cfg.selectionFade);
            if(envelope>=0.f)visibility=std::min(visibility,LightSelection::LinearFade(d,cfg.nativeFlareRadius+envelope,4.f));
            if(visibility>0.f)nearest.emplace_back(LightSelection::Score(std::max(0.f,d-6.f),visibility,cfg.rankFade),-static_cast<int>(i)-1);
        }
    }
    unsigned count=0;
    const unsigned capacity=LightSelection::EffectiveCapacity(cfg.activeLimit,compactPointLights);
    unsigned sirenBudget=cfg.sirenLights&&cfg.sirenIntensity>0?std::min(cfg.sirenLimit,std::min(4u,capacity/2)):0u;
    if(cfg.sirenLights&&cfg.sirenIntensity>0&&!activeSirens.empty()) {
        std::vector<std::pair<float,size_t>> sirens;
        for(size_t i=0;i<activeSirens.size();++i) {
            float d=sqrtf(EyeDistanceSquared(activeSirens[i].p,eye));
            if(d<cfg.sirenDistance&&(envelope<0.f||d<cfg.sirenRadius+envelope))sirens.emplace_back(d,i);
        }
        std::sort(sirens.begin(),sirens.end());
        unsigned limit=sirenBudget;
        float edge=sirens.size()>limit?sirens[limit].first:cfg.sirenDistance;
        for(const auto& item:sirens) {
            if(count>=limit)break;
            float fade=std::clamp((edge-item.first)/cfg.rankFade,0.f,1.f);
            fade=std::min(fade,std::clamp((cfg.sirenDistance-item.first)/cfg.selectionFade,0.f,1.f));
            if(fade<=0)continue;
            const auto& s=activeSirens[item.second];
            memcpy(lights[count],s.p,12);lights[count][3]=cfg.sirenRadius;
            memcpy(lights[count+16],s.color,12);lights[count+16][3]=cfg.sirenIntensity*s.strength*fade;
            ++count;
        }
    }
    const unsigned rearBudget=cfg.rearLights?std::min(4u,capacity/2):0u;
    const unsigned reserved=std::max(sirenBudget,rearBudget);
    const unsigned rearLimit=std::min(rearBudget,RearLightMath::Available(reserved,count));
    if(rearLimit&&!activeRear.empty()){
        std::vector<std::pair<float,size_t>> nearestRear;
        for(size_t i=0;i<activeRear.size();++i){
            const auto& light=activeRear[i];
            if(light.level<=.001f||cfg.rearIntensity[light.kind]<=0.f)continue;
            const float distance=sqrtf(EyeDistanceSquared(light.p,eye));
            const float reach=cfg.rearRadius[light.kind]+std::max(0.f,envelope);
            if(distance<reach)nearestRear.emplace_back(distance,i);
        }
        std::sort(nearestRear.begin(),nearestRear.end());
        const float edge=nearestRear.size()>rearLimit?nearestRear[rearLimit].first:10000.f;
        for(unsigned i=0;i<std::min<size_t>(rearLimit,nearestRear.size());++i){
            const auto& light=activeRear[nearestRear[i].second];
            const float distance=nearestRear[i].first;
            const float radius=cfg.rearRadius[light.kind];
            const float fade=std::min(RearLightMath::Fade(distance,edge,2.f),RearLightMath::Fade(distance,radius+std::max(0.f,envelope),2.f));
            if(fade<=0.f)continue;
            static constexpr float colors[2][3]{{1.f,.035f,.018f},{.9f,.95f,1.f}};
            memcpy(lights[LightPosition(count)],light.p,12);lights[LightPosition(count)][3]=radius;
            memcpy(lights[LightColor(count)],colors[light.kind],12);
            lights[LightColor(count)][3]=cfg.rearIntensity[light.kind]*light.level*fade;
            ++count;
        }
    }
    unsigned remaining=capacity-reserved;
    unsigned streetEnd=count+remaining;
    std::vector<std::pair<float,int>> selected;
    if((stableReceiver||cameraReceiver)&&(!nearest.empty()||receiverSlots.count(eyeKey))) {
        PruneSlots(receiverSlots);
        if(receiverSlots.size()<4096||receiverSlots.count(eyeKey)) {
            auto& history=receiverSlots[eyeKey];
            std::vector<LightSelection::Candidate> candidates;
            std::unordered_map<uint64_t,int> indices;
            for(const auto& p:nearest){
                uint64_t id=static_cast<uint64_t>(p.second);
                if(p.second<0){
                    const auto& flare=nativeFlareActive[static_cast<size_t>(-p.second-1)];
                    id=flare.type;
                    for(int k=0;k<3;++k)id=id*1099511628211ull^static_cast<uint32_t>(std::lround(flare.p[k]*5.f));
                    id|=0x8000000000000000ull;
                }
                if(indices.emplace(id,p.second).second)candidates.push_back({id,p.first});
            }
            const auto& slots=history.slots.Update(candidates,remaining,SlotDelta(history),cfg.slotFade,cfg.slotHysteresis);
            for(const auto& slot:slots)if(slot.level>0.f)selected.emplace_back(slot.level,indices.at(slot.id));
            stableReceiver=true;
        } else stableReceiver=false;
    } else stableReceiver=false;
    if(!stableReceiver) {
        if(nearest.size()>remaining)std::nth_element(nearest.begin(),nearest.begin()+remaining,nearest.end());
        float cutoff=nearest.size()>remaining?nearest[remaining].first:1e9f;
        for(size_t i=0;i<std::min<size_t>(remaining,nearest.size());++i) {
            const auto& p=nearest[i];selected.emplace_back(LightSelection::RankWeight(p.first,cutoff,cfg.rankFade,1.f),p.second);
        }
    }
    for(const auto& item:selected) {
        if(count>=streetEnd)break;
        float weight=item.first;
        if(weight<=0.f)continue;
        unsigned pos=LightPosition(count);
        unsigned col=LightColor(count);
        if(item.second<0) {
            const auto& flare=nativeFlareActive[static_cast<size_t>(-item.second-1)];
            float distance=sqrtf(EyeDistanceSquared(flare.p,eye));weight=std::min(weight,LightSelection::LinearFade(distance,90.f,cfg.selectionFade));
            if(envelope>=0.f)weight=std::min(weight,LightSelection::LinearFade(distance,cfg.nativeFlareRadius+envelope,4.f));
            if(weight<=0.f)continue;
            memcpy(lights[pos],flare.p,12);lights[pos][3]=cfg.nativeFlareRadius;
            memcpy(lights[col],flare.color,12);
            lights[col][3]=cfg.nativeFlareIntensity*flare.visibility*weight;
            ++count;continue;
        }
        const auto& p=streetLamps[item.second]; float r,f; const float* color=LampColor(p,r,f);
        float distance=sqrtf((p.x-eye[0])*(p.x-eye[0])+(p.y-eye[1])*(p.y-eye[1])+(p.z-eye[2])*(p.z-eye[2]));
        weight=std::min(weight,LightSelection::LinearFade(distance,cfg.activation,cfg.selectionFade));
        if(envelope>=0.f)weight=std::min(weight,LightSelection::LinearFade(distance,r+envelope,4.f));
        if(weight<=0.f)continue;
        lights[pos][0]=p.x;lights[pos][1]=p.y;lights[pos][2]=p.z;lights[pos][3]=r;
        memcpy(lights[col],color,16); lights[col][3]*=f*weight; ++count;
    }
    memcpy(latestSelection,eye,12); latestActive=count;
    lights[34][0]=static_cast<float>(count);
    if(cameraReceiver||framePackets.size()<1024) {
        LightPacket cached{}; memcpy(cached.values,lights,sizeof(cached.values)); cached.count=count;
        framePackets.emplace(eyeKey,cached);
    }
    return count;
}
unsigned HeadlightConstants(const float eye[3],float lights[59][4],bool receiverObject=false,bool receiverVehicle=false,float envelope=-1.f) {
    if(!cfg.headlights||activeHeadlights.empty())return 0;
    float factor=cfg.headlightsNightOnly?lampFactor:1.f;
    if(factor<=.01f||cfg.headlightIntensity<=0)return 0;
    struct Candidate {float score; const HeadlightBeam* beam;float weight;uint64_t id;};
    std::vector<Candidate> nearest;
    // Stationary world receivers use their actual bounding sphere rather than the camera.
    const bool staticReceiver=envelope>=0.f&&!receiverObject;
    const bool cameraReceiver=envelope<0.f&&!receiverObject;
    EyeKey key{};memcpy(&key,eye,12);memcpy(&key.envelope,&envelope,4);
    if(cameraReceiver)key={static_cast<uint32_t>(targetIdentity),0,0,UINT_MAX};
    if(headPacketFrame!=frameIndex){headPackets.clear();headPacketFrame=frameIndex;}
    if(staticReceiver||cameraReceiver){auto cached=headPackets.find(key);if(cached!=headPackets.end()){
        memcpy(&lights[35][0],cached->second.values,sizeof(cached->second.values));return cached->second.count;
    }}
    const float outer=cosf(cfg.headlightAngle*.01745329252f);
    for(const auto& beam:activeHeadlights) {
        float dx=beam.position[0]-eye[0],dy=beam.position[1]-eye[1],dz=beam.position[2]-eye[2];
        float d2=dx*dx+dy*dy+dz*dz;
        if(!std::isfinite(d2))continue;
        float distance=sqrtf(d2),score=distance,weight=beam.visibility;
        float reach=cfg.headlightRange+(envelope>=0.f?envelope:60.f);
        weight*=LightSelection::LinearFade(distance,reach+12.f,12.f);
        if(receiverObject||staticReceiver) {
            float cx=beam.vehicleCenter[0]-eye[0],cy=beam.vehicleCenter[1]-eye[1],cz=beam.vehicleCenter[2]-eye[2];
            if(receiverVehicle)weight*=std::clamp((sqrtf(cx*cx+cy*cy+cz*cz)-1.2f)/1.2f,0.f,1.f);
            float forward=-(dx*beam.direction[0]+dy*beam.direction[1]+dz*beam.direction[2]);
            float margin=forward-distance*outer;
            float padding=staticReceiver?envelope*1.5f:5.f;
            weight*=std::clamp((margin+padding+5.f)/5.f,0.f,1.f);
            score=distance+std::max(0.f,-margin-padding)*2.f;
        }
        if(weight<=0.f)continue;
        score+= (1.f-weight)*cfg.headlightSelectionFade/std::max(weight,.01f);
        uint64_t id=(static_cast<uint64_t>(beam.vehicle)<<32)|beam.marker;
        nearest.push_back({score,&beam,weight,id});
    }
    unsigned count=0;
    constexpr unsigned beamLimit=8;
    std::vector<std::pair<size_t,float>> selected;
    bool usedHistory=false;
    if((staticReceiver||cameraReceiver)&&(!nearest.empty()||headlightSlots.count(key))) {
        PruneSlots(headlightSlots);
        if(headlightSlots.size()<4096||headlightSlots.count(key)) {
            auto& history=headlightSlots[key];std::vector<LightSelection::Candidate> candidates;
            for(const auto& c:nearest)candidates.push_back({c.id,c.score});
            const auto& slots=history.slots.Update(candidates,beamLimit,SlotDelta(history),cfg.slotFade,cfg.slotHysteresis);
            for(const auto& s:slots)for(size_t i=0;i<nearest.size();++i)if(nearest[i].id==s.id){selected.emplace_back(i,s.level);break;}
            usedHistory=true;
        }
    }
    if(!usedHistory) {
        auto less=[](const Candidate& a,const Candidate& b){return a.score==b.score?a.id<b.id:a.score<b.score;};
        if(nearest.size()>beamLimit)std::nth_element(nearest.begin(),nearest.begin()+beamLimit,nearest.end(),less);
        float edge=nearest.size()>beamLimit?nearest[beamLimit].score:1e9f;
        for(size_t i=0;i<std::min<size_t>(beamLimit,nearest.size());++i)selected.emplace_back(i,LightSelection::RankWeight(nearest[i].score,edge,cfg.headlightSelectionFade,1.f));
    }
    for(const auto& choice:selected) {
        const auto& item=nearest[choice.first];
        const auto& beam=*item.beam;
        float weight=item.weight*choice.second;
        if(weight<=0.f)continue;
        memcpy(lights[35+count],beam.position,12);lights[35+count][3]=cfg.headlightRange;
        memcpy(lights[43+count],beam.direction,12);lights[43+count][3]=outer;
        memcpy(lights[51+count],cfg.headlightColor,12);lights[51+count][3]=cfg.headlightIntensity*factor*weight;
        ++count;
    }
    if(cameraReceiver||(staticReceiver&&headPackets.size()<1024)){HeadPacket packet{};memcpy(packet.values,&lights[35][0],sizeof(packet.values));packet.count=count;headPackets.emplace(key,packet);}
    return count;
}
bool PositionSupported(IDirect3DDevice9* d,bool& plainUV) {
    IDirect3DVertexDeclaration9* decl = nullptr;
    if (FAILED(d->GetVertexDeclaration(&decl)) || !decl) return false;
    D3DVERTEXELEMENT9 elements[MAXD3DDECLLENGTH+1]{}; UINT count = MAXD3DDECLLENGTH+1;
    HRESULT hr = decl->GetDeclaration(elements,&count); decl->Release();
    if (FAILED(hr)) return false;
    bool pos=false; plainUV=false;
    for (UINT i=0;i<count;++i) {
        const auto& e=elements[i]; if(e.Stream==0xff||e.UsageIndex!=0)continue;
        if(e.Usage==D3DDECLUSAGE_POSITION)pos=e.Type==D3DDECLTYPE_FLOAT3||e.Type==D3DDECLTYPE_FLOAT4||e.Type==D3DDECLTYPE_SHORT4||e.Type==D3DDECLTYPE_SHORT4N;
        if(e.Usage==D3DDECLUSAGE_TEXCOORD)plainUV=e.Type==D3DDECLTYPE_FLOAT2;
    }
    return pos;
}
#include "MoonSky.h"
void DrawLampFlares(IDirect3DDevice9* d) {
    if(NativeTOD::IsFrontend())return;
    DrawMoonDisc(d);
    if(!cfg.enabled||!cfg.streets||!cfg.flares||cfg.testTint||!MainTarget()||flaredTargets.count(targetIdentity)) return;
    const ViewReference* view=nullptr;
    for(const auto& ref:references) if(ref.target==targetIdentity&&ref.frame==frameIndex&&ref.width==targetWidth&&ref.height==targetHeight&&(!view||ref.hits>view->hits)) view=&ref;
    if(!view) return;
    // Prefer the current-frame validated anchor when it belongs to this target.
    auto anchored=frameVehicleReferences.find(targetIdentity);
    if(anchored!=frameVehicleReferences.end()&&anchored->second.frame==frameIndex&&
       anchored->second.width==targetWidth&&anchored->second.height==targetHeight&&
       EyeDistanceSquared(anchored->second.eye,view->eye)<4.f)view=&anchored->second;
    IDirect3DSurface9* depth=nullptr;
    if(FAILED(d->GetDepthStencilSurface(&depth))||!depth) return;
    D3DSURFACE_DESC depthInfo{};
    const bool matchingDepth=SUCCEEDED(depth->GetDesc(&depthInfo))&&depthInfo.Width==targetWidth&&depthInfo.Height==targetHeight;
    depth->Release();
    if(!matchingDepth)return;
    D3DVIEWPORT9 vp{};
    if(FAILED(d->GetViewport(&vp))||vp.Width!=targetWidth||vp.Height!=targetHeight) return;
    Compile(d); if(!flarePS) return;
    struct Sprite { float x,y,z,r,d2,score; DWORD color;uint64_t id; };
    struct Vertex { float x,y,z,rhw; DWORD color; float u,v; };
    std::vector<Sprite> sprites;
    float distance=cfg.flareDistance;
    const float* eye=view->eye;
    int x0=static_cast<int>(floorf((eye[0]-distance)/32)),x1=static_cast<int>(floorf((eye[0]+distance)/32));
    int y0=static_cast<int>(floorf((eye[1]-distance)/32)),y1=static_cast<int>(floorf((eye[1]+distance)/32));
    auto addSprite=[&](float px,float py,float pz,const float* color,float factor,float sizeScale,float intensity,uint64_t identity=0) {
        if(factor<=.01f||intensity<=0)return;
        float dx=px-eye[0],dy=py-eye[1],dz=pz-eye[2],d2=dx*dx+dy*dy+dz*dz;
        if(d2>distance*distance)return;
        float clip[4];for(int i=0;i<4;++i) {auto m=view->vp+i*4;clip[i]=m[0]*px+m[1]*py+m[2]*pz+m[3];}
        if(clip[3]<=.1f)return;
        float nx=clip[0]/clip[3],ny=clip[1]/clip[3],nz=clip[2]/clip[3];
        if(!std::isfinite(nx)||!std::isfinite(ny)||!std::isfinite(nz)||fabsf(nx)>1.1f||fabsf(ny)>1.1f||nz<0||nz>1)return;
        float scale=vp.Height/1080.f;
        float r=std::clamp(cfg.flareSize*sizeScale*vp.Height/(2*clip[3]),2.f*scale*sizeScale,34.f*scale*sizeScale);
        const float dist=sqrtf(d2);
        float fade=LightSelection::LinearFade(dist,distance,std::min(100.f,distance*.35f));
        // Project the depth of a point slightly in front of the fixture while
        // leaving the sprite center unchanged. Keep real depth occlusion.
        if(dist>.2f){
            const float t=LightSelection::FlareDepthOffset(dist)/dist;
            float z=clip[2]-t*(view->vp[8]*dx+view->vp[9]*dy+view->vp[10]*dz);
            float w=clip[3]-t*(view->vp[12]*dx+view->vp[13]*dy+view->vp[14]*dz);
            if(w>.1f&&std::isfinite(z/w))nz=std::min(nz,z/w);
        }
        float strength=std::clamp(factor*cfg.flareIntensity*X360Gain(x360FlareGain)*std::min(1.f,intensity)*fade*.25f,0.f,1.f);
        if(strength<1.f/255.f)return;
        if(!identity){uint32_t bits[3];memcpy(bits,&px,4);memcpy(bits+1,&py,4);memcpy(bits+2,&pz,4);identity=((static_cast<uint64_t>(bits[0])*1099511628211ull^bits[1])*1099511628211ull^bits[2])|0x8000000000000000ull;}
        auto channel=[&](int i){return static_cast<DWORD>(std::clamp(color[i],0.f,1.f)*255);};
        float score=LightSelection::Score(sqrtf(d2),fade,cfg.rankFade);
        sprites.push_back({vp.X+(nx+1)*vp.Width*.5f-.5f,vp.Y+(1-ny)*vp.Height*.5f-.5f,std::clamp(vp.MinZ+nz*(vp.MaxZ-vp.MinZ)-.000002f,0.f,1.f),r,d2,score,D3DCOLOR_ARGB(static_cast<DWORD>(strength*255),channel(0),channel(1),channel(2)),identity});
    };
    for(int x=x0;x<=x1;++x) for(int y=y0;y<=y1;++y) {
        auto cell=streetGrid.find(CellKey(x,y)); if(cell==streetGrid.end()) continue;
        for(int id:cell->second) {
            const auto& p=streetLamps[id];
            if(p.kind==LampKind::AmberBeacon&&!cfg.disableNativeRenderFlares)continue;
            if(p.kind==LampKind::EmissiveSpill||p.kind==LampKind::WindowSpill)continue;
            float radius,factor; auto color=LampColor(p,radius,factor);
            if(factor<=.01f)continue;
            if(p.editorIndex>=0) {
                const auto& e=editorLamps[p.editorIndex];
                if(e.flare)addSprite(p.x,p.y,p.z,color,factor,e.flareScale,e.flareIntensity);
                continue;
            }
            if(p.iniIndex>=0) {
                const auto& e=iniLamps[p.iniIndex];if(e.flare)addSprite(p.x,p.y,p.z,color,factor,e.flareScale,e.flareIntensity);continue;
            }
            if(p.areaIndex>=0) {
                const auto& e=areaStyles[p.areaIndex];if(e.flare)addSprite(p.x,p.y,p.z,color,factor,e.flareScale,e.flareIntensity);continue;
            }
            if(color[3]<=0)continue;
            const auto* profile=ProfileFor(p);
            float sizeScale=profile?profile->flareScale:p.kind==LampKind::Fixture?.5f:p.kind==LampKind::Signal?.45f:1.f;
            addSprite(p.x,p.y,p.z,color,factor,sizeScale,p.kind==LampKind::FloodBulb?1.f:color[3]);
        }
    }
    if(cfg.disableNativeRenderFlares&&cfg.nativeFlareLights)for(const auto& flare:nativeFlareActive) {
        if(flare.staticMatch)continue;
        addSprite(flare.p[0],flare.p[1],flare.p[2],flare.color,flare.visibility,.30f,1.f);
    }
    if(cfg.disableNativeRenderFlares&&cfg.headlights&&(!cfg.vehicleFlares||!vehicleFlareNativeReady))for(const auto& beam:activeHeadlights) {
        float dx=eye[0]-beam.position[0],dy=eye[1]-beam.position[1],dz=eye[2]-beam.position[2];
        float len=sqrtf(dx*dx+dy*dy+dz*dz);if(len<.1f||len>150.f)continue;
        float facing=(dx*beam.direction[0]+dy*beam.direction[1]+dz*beam.direction[2])/len;
        float factor=beam.visibility*std::clamp((facing-.12f)/.5f,0.f,1.f)*(cfg.headlightsNightOnly?lampFactor:1.f);
        uint64_t id=(static_cast<uint64_t>(beam.vehicle)<<32)|beam.marker;
        addSprite(beam.position[0],beam.position[1],beam.position[2],cfg.headlightColor,factor,.60f,1.f,id);
    }
    if(sprites.empty()) return;
    {
        auto& history=flareSlots[targetIdentity];
        std::vector<LightSelection::Candidate> candidates;
        std::unordered_map<uint64_t,size_t> indices;
        for(size_t i=0;i<sprites.size();++i)if(indices.emplace(sprites[i].id,i).second)candidates.push_back({sprites[i].id,sprites[i].score});
        const auto& slots=history.slots.Update(candidates,cfg.flareLimit,SlotDelta(history),cfg.slotFade,cfg.slotHysteresis);
        std::vector<Sprite> retained;retained.reserve(slots.size());
        for(const auto& slot:slots) {
            auto s=sprites[indices.at(slot.id)];float weight=slot.level;
            DWORD alpha=static_cast<DWORD>((s.color>>24)*weight);
            s.color=(s.color&0x00ffffff)|(alpha<<24);
            if(alpha)retained.push_back(s);
        }
        sprites.swap(retained);
    }
    if(sprites.empty())return;
    std::vector<Vertex> vertices; vertices.reserve(sprites.size()*6);
    for(const auto& s:sprites) {
        Vertex a{s.x-s.r,s.y-s.r,s.z,1,s.color,0,0},b{s.x+s.r,s.y-s.r,s.z,1,s.color,1,0};
        Vertex c{s.x+s.r,s.y+s.r,s.z,1,s.color,1,1},e{s.x-s.r,s.y+s.r,s.z,1,s.color,0,1};
        vertices.insert(vertices.end(),{a,b,c,a,c,e});
    }
    IDirect3DStateBlock9* state=nullptr;
    if(FAILED(d->CreateStateBlock(D3DSBT_ALL,&state))||!state) { ++flareFailures; return; }
    if(FAILED(state->Capture())) { state->Release(); ++flareFailures; return; }
    bool ok=SUCCEEDED(d->SetVertexShader(nullptr))&&SUCCEEDED(d->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE|D3DFVF_TEX1))&&SUCCEEDED(d->SetPixelShader(flarePS));
    auto rs=[&](D3DRENDERSTATETYPE t,DWORD v){if(FAILED(d->SetRenderState(t,v))) ok=false;};
    rs(D3DRS_ZENABLE,D3DZB_TRUE); rs(D3DRS_ZWRITEENABLE,FALSE); rs(D3DRS_ZFUNC,D3DCMP_LESSEQUAL);
    rs(D3DRS_ALPHABLENDENABLE,TRUE); rs(D3DRS_SEPARATEALPHABLENDENABLE,FALSE); rs(D3DRS_SRCBLEND,D3DBLEND_ONE); rs(D3DRS_DESTBLEND,D3DBLEND_ONE); rs(D3DRS_BLENDOP,D3DBLENDOP_ADD);
    rs(D3DRS_CULLMODE,D3DCULL_NONE); rs(D3DRS_ALPHATESTENABLE,FALSE); rs(D3DRS_STENCILENABLE,FALSE); rs(D3DRS_FOGENABLE,FALSE);
    rs(D3DRS_SCISSORTESTENABLE,FALSE); rs(D3DRS_COLORWRITEENABLE,7); rs(D3DRS_DEPTHBIAS,0); rs(D3DRS_SLOPESCALEDEPTHBIAS,0);
    if(ok&&!flareVertexBuffer)d->CreateVertexBuffer(6144*sizeof(Vertex),D3DUSAGE_DYNAMIC|D3DUSAGE_WRITEONLY,0,D3DPOOL_DEFAULT,&flareVertexBuffer,nullptr);
    if(ok)for(size_t first=0;first<vertices.size();first+=6144) {
        const auto number=std::min<size_t>(6144,vertices.size()-first);
        bool uploaded=false;
        if(flareVertexBuffer){
            void* memory=nullptr;
            if(SUCCEEDED(flareVertexBuffer->Lock(0,static_cast<UINT>(number*sizeof(Vertex)),&memory,D3DLOCK_DISCARD))){
                if(memory)memcpy(memory,vertices.data()+first,number*sizeof(Vertex));
                uploaded=SUCCEEDED(flareVertexBuffer->Unlock())&&memory;
            }
        }
        if(uploaded&&SUCCEEDED(d->SetStreamSourceFreq(0,1))&&SUCCEEDED(d->SetStreamSource(0,flareVertexBuffer,0,sizeof(Vertex)))){
            if(FAILED(d->DrawPrimitive(D3DPT_TRIANGLELIST,0,static_cast<UINT>(number/3)))){ok=false;break;}
        } else if(FAILED(d->DrawPrimitiveUP(D3DPT_TRIANGLELIST,static_cast<UINT>(number/3),vertices.data()+first,sizeof(Vertex)))){ok=false;break;}
    }
    if(ok) {
        flaredTargets.insert(targetIdentity); flareSprites+=static_cast<unsigned>(sprites.size()); ++flarePasses;
    } else ++flareFailures;
    state->Apply(); state->Release();
}
bool Opaque(IDirect3DDevice9* d,bool& cutout,bool& nativeStencil,bool& isolateStencil) {
    DWORD z = 0, write = 0, blend = 0, alpha = 0, color = 0, stencil = 0;
    bool valid=SUCCEEDED(d->GetRenderState(D3DRS_ZENABLE,&z)) && z == D3DZB_TRUE && SUCCEEDED(d->GetRenderState(D3DRS_ZWRITEENABLE,&write)) &&
        SUCCEEDED(d->GetRenderState(D3DRS_ALPHABLENDENABLE,&blend)) && !blend && SUCCEEDED(d->GetRenderState(D3DRS_ALPHATESTENABLE,&alpha)) &&
        SUCCEEDED(d->GetRenderState(D3DRS_STENCILENABLE,&stencil)) && SUCCEEDED(d->GetRenderState(D3DRS_COLORWRITEENABLE,&color)) && (color & 7) == 7;
    isolateStencil=false;
    nativeStencil=stencil!=0;
    if(valid&&stencil) {
        if(!cfg.shadowSafeReplay)return false;
        ++stencilReceivers;
        DWORD mask=0,pass=0,fail=0,zfail=0,two=0;
        if(FAILED(d->GetRenderState(D3DRS_STENCILWRITEMASK,&mask))||FAILED(d->GetRenderState(D3DRS_STENCILPASS,&pass))||
           FAILED(d->GetRenderState(D3DRS_STENCILFAIL,&fail))||FAILED(d->GetRenderState(D3DRS_STENCILZFAIL,&zfail))||
           FAILED(d->GetRenderState(D3DRS_TWOSIDEDSTENCILMODE,&two)))return false;
        bool modifies=pass!=D3DSTENCILOP_KEEP||fail!=D3DSTENCILOP_KEEP||zfail!=D3DSTENCILOP_KEEP;
        if(two) {
            DWORD cp=0,cf=0,cz=0;
            if(FAILED(d->GetRenderState(D3DRS_CCW_STENCILPASS,&cp))||FAILED(d->GetRenderState(D3DRS_CCW_STENCILFAIL,&cf))||FAILED(d->GetRenderState(D3DRS_CCW_STENCILZFAIL,&cz)))return false;
            modifies=modifies||cp!=D3DSTENCILOP_KEEP||cf!=D3DSTENCILOP_KEEP||cz!=D3DSTENCILOP_KEEP;
        }
        isolateStencil=mask!=0&&modifies;
    }
    cutout=alpha!=0; return valid;
}
void TrackTarget(IDirect3DSurface9* s) {
    D3DSURFACE_DESC desc{};
    targetIdentity=reinterpret_cast<uintptr_t>(s);
    targetWidth=targetHeight=0;
    if (s && SUCCEEDED(s->GetDesc(&desc))) { targetWidth=desc.Width; targetHeight=desc.Height; }
}
void RefreshTargets(IDirect3DDevice9* d) {
    IDirect3DSurface9* surface=nullptr;
    if (SUCCEEDED(d->GetBackBuffer(0,0,D3DBACKBUFFER_TYPE_MONO,&surface)) && surface) {
        D3DSURFACE_DESC desc{}; if (SUCCEEDED(surface->GetDesc(&desc))) { backWidth=desc.Width; backHeight=desc.Height; } surface->Release();
    }
    surface=nullptr;
    if (SUCCEEDED(d->GetRenderTarget(0,&surface)) && surface) { TrackTarget(surface); surface->Release(); }
}
bool IsSmallTarget() {
    return cfg.skipSmallTargets && backWidth && backHeight && targetWidth && targetHeight && (targetWidth*2u<backWidth || targetHeight*2u<backHeight);
}
struct BoundKey {
    IDirect3DVertexBuffer9* buffer;
    UINT first,count,stride,offset;
    bool operator==(const BoundKey& x) const { return buffer==x.buffer && first==x.first && count==x.count && stride==x.stride && offset==x.offset; }
};
struct BoundHash { size_t operator()(const BoundKey& k) const { size_t h=reinterpret_cast<size_t>(k.buffer); for (UINT v:{k.first,k.count,k.stride,k.offset}) h=(h^v)*16777619u; return h; } };
struct Box { float lo[3],hi[3]; };
std::unordered_map<BoundKey,Box,BoundHash> boundsCache;
std::unordered_set<IDirect3DVertexBuffer9*> unreadableBuffers;
void ClearBounds() { for (const auto& item:boundsCache) item.first.buffer->Release(); boundsCache.clear(); unreadableBuffers.clear(); }
enum class CullResult { Unknown, Overlap, Outside };
CullResult BoundsCull(IDirect3DDevice9* d, INT base, UINT min, UINT count, Box* result=nullptr) {
    if (!count || count>65536) return CullResult::Unknown;
    int64_t first64=static_cast<int64_t>(base)+min;
    if (first64<0 || first64>UINT_MAX) return CullResult::Unknown;
    IDirect3DVertexDeclaration9* decl=nullptr;
    if (FAILED(d->GetVertexDeclaration(&decl))||!decl) return CullResult::Unknown;
    D3DVERTEXELEMENT9 elements[MAXD3DDECLLENGTH+1]{}; UINT n=MAXD3DDECLLENGTH+1;
    HRESULT hr=decl->GetDeclaration(elements,&n); decl->Release();
    if (FAILED(hr)) return CullResult::Unknown;
    const D3DVERTEXELEMENT9* pos=nullptr;
    for (UINT i=0;i<n;++i) if (elements[i].Stream!=0xff && elements[i].Usage==D3DDECLUSAGE_POSITION && elements[i].UsageIndex==0) { pos=&elements[i]; break; }
    if (!pos || (pos->Type!=D3DDECLTYPE_FLOAT3 && pos->Type!=D3DDECLTYPE_FLOAT4)) return CullResult::Unknown;
    IDirect3DVertexBuffer9* vb=nullptr; UINT offset=0,stride=0;
    if (FAILED(d->GetStreamSource(pos->Stream,&vb,&offset,&stride))||!vb) return CullResult::Unknown;
    if (unreadableBuffers.count(vb)) { vb->Release(); return CullResult::Unknown; }
    if (stride<pos->Offset+12u || offset>UINT_MAX-pos->Offset) { vb->Release(); return CullResult::Unknown; }
    BoundKey key{vb,static_cast<UINT>(first64),count,stride,offset+pos->Offset};
    auto found=boundsCache.find(key);
    Box box{};
    if (found!=boundsCache.end()) box=found->second;
    else {
        D3DVERTEXBUFFER_DESC desc{};
        uint64_t begin=static_cast<uint64_t>(key.first)*stride+key.offset;
        uint64_t bytes=static_cast<uint64_t>(count-1)*stride+12;
        if (FAILED(vb->GetDesc(&desc)) || (desc.Usage&(D3DUSAGE_WRITEONLY|D3DUSAGE_DYNAMIC)) || (desc.Pool!=D3DPOOL_MANAGED && desc.Pool!=D3DPOOL_SYSTEMMEM)) { if (unreadableBuffers.size()<4096) unreadableBuffers.insert(vb); vb->Release(); return CullResult::Unknown; }
        if (begin+bytes>desc.Size) { vb->Release(); return CullResult::Unknown; }
        void* data=nullptr;
        if (FAILED(vb->Lock(static_cast<UINT>(begin),static_cast<UINT>(bytes),&data,D3DLOCK_READONLY))||!data) { if (unreadableBuffers.size()<4096) unreadableBuffers.insert(vb); vb->Release(); return CullResult::Unknown; }
        bool valid=true;
        for (UINT j=0;j<count && valid;++j) {
            float p[3]; memcpy(p,static_cast<const BYTE*>(data)+static_cast<size_t>(j)*stride,12);
            for (int k=0;k<3;++k) { if (!std::isfinite(p[k])) { valid=false; break; } if (!j) box.lo[k]=box.hi[k]=p[k]; else { box.lo[k]=std::min(box.lo[k],p[k]); box.hi[k]=std::max(box.hi[k],p[k]); } }
        }
        vb->Unlock();
        if (!valid) { vb->Release(); return CullResult::Unknown; }
        if (boundsCache.size()<4096) { vb->AddRef(); boundsCache.emplace(key,box); }
    }
    vb->Release();
    if(result) {*result=box;return CullResult::Overlap;}
    auto overlap=[&](const float* p) { double distance=0; for (int k=0;k<3;++k) { double x=p[k],delta=x<box.lo[k]?box.lo[k]-x:x>box.hi[k]?x-box.hi[k]:0; distance+=delta*delta; } double radius=p[3]+1.0; return distance<=radius*radius; };
    if (overlap(cfg.position)) return CullResult::Overlap;
    for (int i=0;i<3;++i) if (cfg.extraColor[i][3]>0 && overlap(cfg.extraPos[i])) return CullResult::Overlap;
    return CullResult::Outside;
}
class ReplayState {
    IDirect3DDevice9* d;
    IDirect3DStateBlock9* block=nullptr;
    IDirect3DVertexShader9* vs=nullptr;
    IDirect3DPixelShader9* ps=nullptr;
    static constexpr D3DRENDERSTATETYPE types[]={D3DRS_ZWRITEENABLE,D3DRS_ZFUNC,D3DRS_ALPHABLENDENABLE,D3DRS_SEPARATEALPHABLENDENABLE,D3DRS_SRCBLEND,D3DRS_DESTBLEND,D3DRS_BLENDOP,D3DRS_COLORWRITEENABLE,D3DRS_DEPTHBIAS,D3DRS_SLOPESCALEDEPTHBIAS,D3DRS_STENCILENABLE,D3DRS_STENCILWRITEMASK};
    DWORD values[12]{};
    float vc[36]{},pc[LightRegisterCount*4]{};
    unsigned registers;
    bool fast, tint, captured=false;
public:
    ReplayState(IDirect3DDevice9* device,bool useFast,bool isTint,unsigned registerCount=76):d(device),registers(registerCount),fast(useFast),tint(isTint) {}
    bool Capture() {
        if (!fast) { captured=SUCCEEDED(d->CreateStateBlock(D3DSBT_ALL,&block)) && block && SUCCEEDED(block->Capture()); return captured; }
        if (FAILED(d->GetPixelShader(&ps))) return false;
        if (!tint && (FAILED(d->GetVertexShader(&vs)) || FAILED(d->GetVertexShaderConstantF(0,vc,9)) || FAILED(d->GetPixelShaderConstantF(0,pc,registers)))) return false;
        for (size_t i=0;i<12;++i) if (FAILED(d->GetRenderState(types[i],&values[i]))) return false;
        return captured=true;
    }
    ~ReplayState() {
        if (captured) {
            if (block) block->Apply();
            else {
                if (!tint) { d->SetVertexShader(vs); d->SetVertexShaderConstantF(0,vc,9); d->SetPixelShaderConstantF(0,pc,registers); }
                d->SetPixelShader(ps);
                for (size_t i=0;i<12;++i) d->SetRenderState(types[i],values[i]);
            }
        }
        if (block) block->Release(); if (vs) vs->Release(); if (ps) ps->Release();
    }
};
#include "BuildingWindows.h"
bool LightingConfigurationChanged() {
    struct Stamp { FILETIME write{}; DWORD low=0,high=0; bool exists=false; };
    static Stamp previous[3]{};
    static bool initialized=false;
    const std::wstring paths[]{iniPath,AreaPath(),hotPath};
    bool changed=!initialized;
    for(unsigned i=0;i<3;++i){
        WIN32_FILE_ATTRIBUTE_DATA data{};
        Stamp current{};
        if(GetFileAttributesExW(paths[i].c_str(),GetFileExInfoStandard,&data)){
            current={data.ftLastWriteTime,data.nFileSizeLow,data.nFileSizeHigh,true};
        }
        const auto& old=previous[i];
        if(current.exists!=old.exists||current.low!=old.low||current.high!=old.high||CompareFileTime(&current.write,&old.write)!=0)changed=true;
        previous[i]=current;
    }
    initialized=true;return changed;
}
void Report() {
    DWORD now = GetTickCount();
    if (now-lastReload < 2000) return;
    if(x360ReceiverDiagnostics&&x360Active){
        FILE* file=nullptr;const auto path=iniPath+L".receivers.txt";
        if(!_wfopen_s(&file,path.c_str(),L"w")&&file){
            fprintf(file,"MW Dynamic Lighting v0.80 X360 receiver status\nframe=%u catalog=%zu target=%ux%u back=%ux%u lampFactor=%.3f\n",frameIndex,x360Receivers.size(),targetWidth,targetHeight,backWidth,backHeight,lampFactor);
            fprintf(file,"grass lightGain=%.3f headlightGain=%.3f maxContribution=%.3f\n",x360GrassGain,x360GrassHeadGain,x360GrassCap);
            fprintf(file,"grass additiveLayers=%u minimumLayerScale=%.4f\n",x360GrassAdditiveDraws,x360GrassMinLayerScale);
            fprintf(file,"grass dispatchCalls=%u pixelMatches=%u vehiclePointDraws=%u\n",x360Stats.grassCalls,x360Stats.grassPixelMatches,x360Stats.vehiclePointDraws);
            fprintf(file,"grass vertexFallbackDraws=%u fallbackRejected=%u fallbackHRESULT=%08X\n",x360Stats.grassFallbackDraws,x360Stats.grassFallbackRejected,(unsigned)x360Stats.fallbackResult);
            fprintf(file,"grass matches=%u transformRejected=%u noLights=%u vsRejected=%u psRejected=%u constantsRejected=%u draws=%u failed=%u\nVS HRESULT=%08X PS HRESULT=%08X draw HRESULT=%08X PS fingerprint=%016llX\n",x360Stats.grass,x360Stats.grassTransform,x360Stats.grassNoLights,x360Stats.grassVS,x360Stats.grassPS,x360Stats.grassConstants,x360Stats.grassDraw,x360Stats.grassFailed,(unsigned)x360Stats.vsResult,(unsigned)x360Stats.psResult,(unsigned)x360Stats.drawResult,(unsigned long long)x360Stats.grassPSHash);
            fprintf(file,"vehicle candidates=%u noTransform=%u streetCandidates=%u streetEmpty=%u streetDraws=%u headlightDraws=%u maxStreetEnergy=%.4f\n",vehicleCandidates,vehicleNoTransform,x360Stats.vehicleStreetCandidates,x360Stats.vehicleStreetEmpty,x360Stats.vehicleStreetDraw,headlightCarReplays,x360Stats.vehicleMaxEnergy);
            fclose(file);
        }
    }
    if (cfg.diagnostics) Log("2s DX9: DIP=%u DP=%u Present=%u BeginScene=%u EndScene=%u OtherDevice=%u World=%u NoShader=%u State=%u Position=%u Matrix=%u Replay=%u Failed=%u",counters.dip,counters.dp,counters.present,counters.begin,counters.end,counters.otherDevice,counters.world,counters.noShader,counters.rejectedState,counters.rejectedPosition,counters.rejectedMatrix,counters.replay,counters.failure);
    if (cfg.diagnostics) Log("Optimization: Offscreen=%u BoundsCulled=%u BoundsUnknown=%u BudgetSkipped=%u Cache=%zu Target=%ux%u Back=%ux%u",counters.offscreen,counters.bounds,counters.boundsUnknown,counters.budget,boundsCache.size(),targetWidth,targetHeight,backWidth,backHeight);
    if (cfg.diagnostics&&cfg.streets) Log("StreetLights: database=%zu active=%u camera=%.2f %.2f %.2f noNearby=%u",streetLamps.size(),latestActive,latestEye[0],latestEye[1],latestEye[2],counters.noStreet);
    if (cfg.diagnostics) Log("Vehicles: candidates=%u replay=%u noTransform=%u views=%zu stableViews=%zu",vehicleCandidates,vehicleDraws,vehicleNoTransform,references.size(),stableReferences.size());
    if(cfg.diagnostics) {
        const auto material=NativeTOD::CurrentVehicleMaterial();
        Log("Vehicle material: diffuse=%.3f specular=%.3f power=%.2f total=%.3f timecycle=%d",material.diffuse,material.specular,material.power,material.total,cfg.vehicleTimecycleMaterials);
    }
    if(cfg.diagnostics) Log("NativeBrightness: valid=%d ambient=%.3f diffuse=%.3f lampFactor=%.3f flares=%u passes=%u failures=%u",nativeValid,nativeAmbient,nativeDiffuse,lampFactor,flareSprites,flarePasses,flareFailures);
    if(cfg.diagnostics) Log("Surface lighting: independent=%d textured=%u fallback=%u",cfg.independentLighting,texturedReplays,neutralReplays);
    if(cfg.diagnostics) Log("Headlights: captured=%u active=%zu held=%u replays=%u car=%u cutout=%u budgetSkipped=%u",headlightCaptures,activeHeadlights.size(),headlightHeld,headlightReplays,headlightCarReplays,headlightCutoutReplays,headlightBudgetSkipped);
    if(cfg.diagnostics) Log("Sun: calls=%u enqueueSuppressed=%u poolSuppressed=%u styled=%u VisualLookDraws=%u",sunCalls,sunSuppressed,sunPoolSuppressed,sunStyled,visualLookDraws);
    if(cfg.diagnostics)Log("Sun layers: calls=%u suppressed=%u",sunLayerCalls,sunLayerSuppressed);
    if(cfg.diagnostics) Log("World flares: observed=%u active=%zu sunSuppressed=%u amber=%u green=%u type16=%u type20=%u worldCalls=%u poolCalls=%u",nativeFlareObserved,nativeFlareActive.size(),worldSunSuppressed,nativeFlareTypes[14]+nativeFlareTypes[17],nativeFlareTypes[19],nativeFlareTypes[16],nativeFlareTypes[20],worldBeaconCalls,poolBeaconCalls);
    if(cfg.diagnostics) Log("Native RenderFlares: disabled=%d suppressed=%u",cfg.disableNativeRenderFlares,nativeFlareSuppressed);
    if(cfg.diagnostics) Log("Vehicle flares: native=%d observer=%d head=%u rear=%u reverse=%u police=%u sirenCaptured=%u activeSirens=%zu",vehicleFlareNativeReady,vehicleFlareObserverReady,vehicleFlareCounts[0],vehicleFlareCounts[1]+vehicleFlareCounts[2],vehicleFlareCounts[3]+vehicleFlareCounts[4],vehicleFlareCounts[5]+vehicleFlareCounts[6]+vehicleFlareCounts[7]+vehicleFlareCounts[8]+vehicleFlareCounts[9]+vehicleFlareCounts[10]+vehicleFlareCounts[11]+vehicleFlareCounts[12],sirenCaptures,activeSirens.size());
    memset(vehicleFlareCounts,0,sizeof(vehicleFlareCounts));sirenCaptures=0;
    nativeFlareSuppressed=0;
    if(cfg.diagnostics) Log("Shadow-safe replay: stencilReceivers=%u isolatedStencil=%u",stencilReceivers,stencilIsolated);
    stencilReceivers=stencilIsolated=worldBeaconCalls=poolBeaconCalls=0;
    nativeFlareObserved=worldSunSuppressed=0;memset(nativeFlareTypes,0,sizeof(nativeFlareTypes));
    if(cfg.diagnostics) Log("NightShadows: active=%d receiverDraws=%u overlays=%u failures=%u cachedShaders=%zu",NativeShadows::Night(),shadowBypassed,shadowOverlaySuppressed,shadowBypassFailures,NativeShadows::variants.size());
    if(cfg.diagnostics) NativeShadows::ReportNativeLevel();
    if(cfg.diagnostics) Log("BuildingWindows: factor=%.3f matches=%u replays=%u lockFailures=%u",windowFactor,windowMatches,windowReplays,windowLockFailures);
    if(cfg.diagnostics) Log("BuildingEmissive: factor=%.3f matches=%u candidates=%u replays=%u layoutRejected=%u stateRejected=%u shaderRejected=%u matrixRejected=%u budgetSkipped=%u drawFailed=%u",NativeTOD::BuildingEmissionFactor(),emissiveMatches,emissiveCandidates,emissiveReplays,emissiveLayoutRejected,emissiveStateRejected,emissiveShaderRejected,emissiveMatrixRejected,emissiveBudgetSkipped,emissiveDrawFailed);
    emissiveMatches=emissiveReplays=0;
    emissiveCandidates=emissiveLayoutRejected=emissiveStateRejected=emissiveShaderRejected=emissiveMatrixRejected=emissiveBudgetSkipped=emissiveDrawFailed=0;
    windowMatches=windowReplays=windowLockFailures=0;
    if(cfg.diagnostics) Log("View resolution: reconstructed=%u rejected=%u camera=%.2f %.2f %.2f receiver=%.2f %.2f %.2f",reconstructedWorldDraws,rejectedLocalViews,latestEye[0],latestEye[1],latestEye[2],latestSelection[0],latestSelection[1],latestSelection[2]);
    reconstructedWorldDraws=rejectedLocalViews=0;
    shadowBypassed=shadowBypassFailures=shadowOverlaySuppressed=0;
    headlightBudgetSkipped=sunCalls=sunPoolSuppressed=sunStyled=visualLookDraws=0;
    sunLayerCalls=sunLayerSuppressed=0;
    headlightCaptures=headlightReplays=headlightCarReplays=headlightCutoutReplays=sunSuppressed=0;
    texturedReplays=neutralReplays=0;
    flareSprites=flarePasses=flareFailures=0;
    vehicleCandidates=vehicleDraws=vehicleNoTransform=0;
    static DWORD lastCacheClear=0;
    if (now-lastCacheClear>10000) { ClearBounds(); lastCacheClear=now; }
    counters = {}; if(LightingConfigurationChanged())Reload(); lastReload = now;
    if (cfg.diagnostics) Log("Light: %.3f %.3f %.3f radius=%.2f TestTint=%d",cfg.position[0],cfg.position[1],cfg.position[2],cfg.position[3],cfg.testTint ? 1 : 0);
}
void ReportFrame() {
    static unsigned logged=0;
    if(!cfg.diagnostics||!cfg.frameDiagnostics||logged>=6000)return;
    if(!nativeValid||(!latestActive&&activeHeadlights.empty()))return;
    ++logged;
    Log("Frame %u: streetDraws=%u headlightDraws=%u activeStreet=%u beams=%zu lampFactor=%.3f native=%.3f/%.3f samples=%u sunNight=%d shadowNight=%d camera=%.2f %.2f %.2f receiver=%.2f %.2f %.2f",frameIndex,draws,headlightDraws,latestActive,activeHeadlights.size(),lampFactor,nativeAmbient,nativeDiffuse,nativeSamples,sunNight,shadowNight,latestEye[0],latestEye[1],latestEye[2],latestSelection[0],latestSelection[1],latestSelection[2]);
}
template<class ReplayCall> void Replay(IDirect3DDevice9* d, D3DPRIMITIVETYPE type, ReplayCall call, INT base=0, UINT min=0, UINT count=0) {
    if (d != owner) { ++counters.otherDevice; return; }
    if (type != D3DPT_TRIANGLELIST && type != D3DPT_TRIANGLESTRIP) return;
    if(!cfg.enabled) return;
    if (!cfg.testTint && (IsSmallTarget()||(cfg.mainSceneOnly&&backWidth&&backHeight&&!MainTarget()))) { ++counters.offscreen; return; }
    ShaderInfo shader = GetShader(d);
    if (!shader.hash) { ++counters.noShader; return; }
    if(shader.grass)return; // Native grass shells keep their original geometry and blending.
    bool vehicle=carHashes.count(shader.hash)!=0;
    if(vehicle&&!cfg.vehicles&&!cfg.testTint)return;
    const bool worldAccepted=worldHashes.count(shader.hash)!=0;
    if ((cfg.hash ? shader.hash != cfg.hash : (!worldAccepted&&!vehicle&&!emissiveHashes.count(shader.hash))) || shader.wvp.reg < 0) return;
    DWORD emissiveClassification=0xffffffffu;
    if(!vehicle&&!worldAccepted&&!cfg.hash){ReplayBuildingEmissive(d,shader,call,emissiveClassification);return;}
    if(vehicle) ++vehicleCandidates; else ++counters.world;
    if(!vehicle)ReplayBuildingEmissive(d,shader,call,emissiveClassification);
    bool cutout=false,nativeStencil=false,isolateStencil=false;
    if (!Opaque(d,cutout,nativeStencil,isolateStencil)|| (cutout&&cfg.testTint)) { ++counters.rejectedState; return; }
    if(!vehicle&&!cfg.testTint) SampleNativeLighting(d,shader);
    bool plainUV=false;
    if (!cfg.testTint && !PositionSupported(d,plainUV)) { ++counters.rejectedPosition; return; }
    if(!vehicle) ReplayBuildingWindow(d,shader,plainUV,cutout,nativeStencil,isolateStencil,call,emissiveClassification);
    float moonWeight=cfg.moonEnabled&&!cfg.testTint?NativeTOD::MoonFactor()*cfg.moonIntensity:0.f;
    if (!vehicle && !cfg.testTint && !cfg.streets && !cfg.headlights && moonWeight<=0.f && cfg.boundsCull && cfg.assumeWorld && shader.world.reg<0 && count) {
        CullResult result=BoundsCull(d,base,min,count);
        if (result==CullResult::Outside) { ++counters.bounds; return; }
        if (result==CullResult::Unknown) ++counters.boundsUnknown;
    }
    float wvp[16]{}, world[16]{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
    if (!cfg.testTint && (!Matrix(d, shader.wvp, wvp) || (!vehicle && (shader.world.reg >= 0 ? !Matrix(d, shader.world, world) : !cfg.assumeWorld)))) { ++counters.rejectedMatrix; return; }
    float lights[LightRegisterCount][4]{},eye[3]{};
    unsigned streetCount=0,headlightCount=0;
    if(vehicle&&!cfg.testTint && !VehicleWorld(d,shader,wvp,world,eye)) { ++vehicleNoTransform; return; }
    if (!cfg.testTint && (cfg.streets||cfg.headlights||moonWeight>0.f)) {
        bool localObject=false;
        if(!vehicle) {
            if(!ResolveWorldDraw(d,shader,wvp,world,eye,localObject)) { ++counters.rejectedMatrix; return; }
        }
        float selection[3]{eye[0],eye[1],eye[2]};
        if(vehicle||localObject) { selection[0]=world[3];selection[1]=world[7];selection[2]=world[11]; }
        Box receiver{};bool haveReceiver=false;
        if(!vehicle&&!localObject&&cfg.boundsCull&&(cfg.streets||moonWeight>0.f)&&count&&BoundsCull(d,base,min,count,&receiver)==CullResult::Overlap) {
            float center[3],extent=0;
            for(int i=0;i<3;++i) {center[i]=(receiver.lo[i]+receiver.hi[i])*.5f;extent=std::max(extent,receiver.hi[i]-receiver.lo[i]);}
            if(extent<140.f&&EyeDistanceSquared(center,eye)<800.f*800.f) {memcpy(selection,center,12);haveReceiver=true;}
        }
        float envelope=-1.f;
        if(haveReceiver) {float extent2=0;for(int k=0;k<3;++k){float half=(receiver.hi[k]-receiver.lo[k])*.5f;extent2+=half*half;}envelope=sqrtf(extent2)+2.f;}
        if(vehicle)envelope=8.f;
        float receiverWeight=1.f;
        if(haveReceiver||vehicle||localObject){
            float distance=std::max(0.f,sqrtf(EyeDistanceSquared(selection,eye))-std::max(0.f,envelope));
            receiverWeight=LightSelection::LinearFade(distance,cfg.receiverDistance,cfg.receiverFade);
            if(receiverWeight<=0.f){++counters.bounds;return;}
        }
        if(cfg.streets){
            // Determine the actual shader slot capacity before selecting lights.
            Compile(d);
            streetCount=StreetConstants(selection,lights,envelope,haveReceiver,!vehicle&&!localObject&&!haveReceiver);
        }
        else if(cfg.headlights) {
            memcpy(lights[0],cfg.position,16);memcpy(lights[16],cfg.color,16);
            for(int i=0;i<3;++i) { memcpy(lights[i+1],cfg.extraPos[i],16);memcpy(lights[i+17],cfg.extraColor[i],16); }
            lights[34][0]=4;streetCount=4;
        }
        if(haveReceiver&&streetCount) {
            bool overlap=false;
            for(unsigned i=0;i<streetCount;++i) {
                const float* p=lights[LightPosition(i)];const float* color=lights[LightColor(i)];
                if(color[3]<=0)continue;
                float d2=0;for(int k=0;k<3;++k) {float delta=std::max(0.f,std::max(receiver.lo[k]-p[k],p[k]-receiver.hi[k]));d2+=delta*delta;}
                if(d2<=p[3]*p[3]) {overlap=true;break;}
            }
            if(!overlap) {streetCount=0;++counters.bounds;}
        }
        headlightCount=HeadlightConstants(selection,lights,vehicle||localObject,vehicle,haveReceiver?envelope:-1.f);
        if(vehicle&&x360Active){++x360Stats.vehicleStreetCandidates;if(!streetCount)++x360Stats.vehicleStreetEmpty;for(unsigned i=0;i<streetCount;++i)x360Stats.vehicleMaxEnergy=std::max(x360Stats.vehicleMaxEnergy,lights[LightColor(i)][3]);}
        if(receiverWeight<1.f){
            for(unsigned i=0;i<streetCount;++i)lights[LightColor(i)][3]*=receiverWeight;
            for(unsigned i=0;i<headlightCount;++i)lights[51+i][3]*=receiverWeight;
        }
        moonWeight*=receiverWeight;
        if(!cfg.moonUnlitReceivers&&!streetCount)moonWeight=0.f;
        if(!streetCount&&!headlightCount&&moonWeight<=.001f) { ++counters.noStreet; return; }
    } else {
        if(!vehicle&&!cfg.testTint&&CameraPosition(d,shader,wvp,world,eye)) RememberView(d,shader,wvp,world,eye);
        memcpy(lights[0],cfg.position,16); memcpy(lights[16],cfg.color,16);
        for (int i=0;i<3;++i) { memcpy(lights[i+1],cfg.extraPos[i],16); memcpy(lights[i+17],cfg.extraColor[i],16); }
        lights[34][0]=4;streetCount=4;
        if(!cfg.testTint)headlightCount=HeadlightConstants(eye,lights);
    }
    bool streetPass=cfg.testTint||streetCount!=0||moonWeight>.001f,headPass=!cfg.testTint&&headlightCount!=0;
    if(streetPass&&cfg.limit&&draws>=cfg.limit+(vehicle?cfg.vehicleReserve:0u)) { ++counters.budget; streetPass=false; }
    if(headPass&&cfg.headlightLimit&&headlightDraws>=cfg.headlightLimit+(vehicle?cfg.vehicleReserve:0u)) { ++headlightBudgetSkipped; headPass=false; }
    const auto vehicleMaterial=vehicle?NativeTOD::CurrentVehicleMaterial():cfg.vehicleMaterial;
    if(vehicle&&!cfg.testTint) {
        streetPass=streetPass&&cfg.streetVehicleMax>0.f&&vehicleMaterial.total>0.f;
        headPass=headPass&&cfg.headlightVehicleMax>0.f&&vehicleMaterial.total>0.f;
    }
    if(!streetPass&&!headPass)return;
    Compile(d);
    if(!cfg.testTint&&!lightVS) { ++counters.failure; return; }
    if(vehicle) { memcpy(lights[32],eye,12); lights[33][0]=vehicleMaterial.diffuse;lights[33][1]=vehicleMaterial.specular;lights[33][2]=vehicleMaterial.power; }
    bool textured=false;
    if(!cfg.testTint&&cfg.independentLighting&&cfg.texturedLights&&plainUV&&texturedVS&&HasDiffuseSampler0(d)) {
        IDirect3DBaseTexture9* texture=nullptr;
        if(SUCCEEDED(d->GetTexture(0,&texture))&&texture) { textured=texture->GetType()==D3DRTYPE_TEXTURE; texture->Release(); }
    }
    lights[34][2]=vehicle?cfg.headlightVehicleMax:cfg.headlightWorldMax;
    lights[34][3]=cfg.headlightFalloff;
    lights[75][0]=vehicle?cfg.streetVehicleMax:cfg.streetWorldMax;
    // c59/c60 are free between headlight and point-light register ranges.
    MoonMath::Direction(cfg.moonAzimuth,cfg.moonElevation,lights[59]);
    lights[59][3]=moonWeight*.35f;
    memcpy(lights[60],cfg.moonRGB,12);
    lights[34][0]=static_cast<float>(streetCount);
    if(moonWeight>0.f)memcpy(lights[32],eye,12);
    if(!streetCount)for(unsigned i=0;i<32;++i)memset(lights[LightColor(i)],0,16);
    if(!vehicle&&textured){memcpy(lights[32],eye,12);lights[75][1]=(cfg.roadDrySpecular+(cfg.roadSpecular-cfg.roadDrySpecular)*wetSurface)*NativeTOD::BuildingEmissionFactor();lights[75][2]=cfg.roadSpecularPower;}
    if(vehicle&&!cfg.testTint) {
        const auto limits=VehicleContributionLimits(cfg.streetVehicleMax,cfg.headlightVehicleMax,vehicleMaterial.total);
        lights[75][0]=limits[0];
        lights[34][2]=limits[1];
        if(x360Active&&shader.x360&&cfg.streetVehicleMax>0.f&&vehicleMaterial.total>0.f){
            lights[75][0]=std::min(x360StreetVehicleCap,cfg.streetVehicleMax*x360StreetVehicleGain);
            lights[75][3]=1.f;
        }
    }
    if(x360Active&&!cfg.testTint){
        const float local=vehicle?x360StreetVehicleGain:x360WorldGain;
        for(unsigned i=0;i<streetCount;++i)lights[LightColor(i)][3]*=local;
        for(unsigned i=0;i<headlightCount;++i)lights[51+i][3]*=x360HeadGain;
        if(!vehicle||!shader.x360)lights[75][0]*=local;
        lights[34][2]*=x360HeadGain;
    }
    float replayWvp[16];memcpy(replayWvp,wvp,64);
    if(shader.x360&&shader.screen>=0&&!cfg.testTint){float offset[4]{};if(SUCCEEDED(d->GetVertexShaderConstantF(shader.screen,offset,1))&&std::isfinite(offset[0])&&std::isfinite(offset[1])&&fabsf(offset[0])<.1f&&fabsf(offset[1])<.1f)for(int c=0;c<4;++c){replayWvp[c]+=offset[0]*wvp[12+c];replayWvp[4+c]+=offset[1]*wvp[12+c];}}
    ReplayState state(d,cfg.fastState,cfg.testTint,streetPass?LightRegisterCount:76);
    if (!state.Capture()) { ++counters.failure; return; }
    if(cfg.shadowSafeReplay&&nativeStencil) {
        if(FAILED(d->SetRenderState(D3DRS_STENCILWRITEMASK,0))) {++counters.failure;return;}
        if(isolateStencil) {
            if(FAILED(d->SetRenderState(D3DRS_STENCILENABLE,FALSE))) {++counters.failure;return;}
            ++stencilIsolated;
        }
    }
    auto renderPass=[&](bool headlights) {
    const bool pointStreet=!headlights&&x360Active&&vehicle&&!cfg.testTint&&streetCount&&headlightCarPS;
    const bool spot=headlights||pointStreet;
    IDirect3DPixelShader9* plain=spot?(vehicle?headlightCarPS:headlightPS):(vehicle?carPS:lightPS);
    IDirect3DPixelShader9* material=spot?(vehicle?texturedHeadlightCarPS:texturedHeadlightPS):(vehicle?texturedCarPS:texturedWorldPS);
    bool useTexture=textured&&material;
    if(cutout&&!useTexture) { ++counters.rejectedState; return; }
    auto pixel=cfg.testTint?tintPS:(useTexture?material:plain);
    if(!pixel) { ++counters.failure; return; }
    float savedHead[27][4]{};unsigned pointCount=0;
    if(pointStreet){
        memcpy(savedHead,&lights[32][0],sizeof(savedHead));
        std::array<unsigned,MaxReceiverLights> order{};for(unsigned i=0;i<streetCount;++i)order[i]=i;
        const float center[3]{world[3],world[7],world[11]};
        auto score=[&](unsigned i){const float* p=lights[LightPosition(i)];const float* c=lights[LightColor(i)];float distance=sqrtf(EyeDistanceSquared(center,p));return c[3]*std::clamp(1.f-distance/std::max(p[3],.1f),0.f,1.f);};
        std::sort(order.begin(),order.begin()+streetCount,[&](unsigned a,unsigned b){float x=score(a),y=score(b);return x==y?a<b:x>y;});
        for(unsigned i=0;i<std::min(streetCount,8u);++i){unsigned k=order[i];if(lights[LightColor(k)][3]<=0)continue;memcpy(lights[35+pointCount],lights[LightPosition(k)],16);memset(lights[43+pointCount],0,16);lights[43+pointCount][3]=-2.f;memcpy(lights[51+pointCount],lights[LightColor(k)],16);++pointCount;}
        lights[34][2]=std::min(x360StreetVehicleCap,cfg.streetVehicleMax*x360StreetVehicleGain);
        lights[34][3]=cfg.headlightFalloff;
    }
    lights[34][1]=cfg.independentLighting?(useTexture?cfg.textureGain:(vehicle?cfg.vehicleAlbedo:cfg.worldAlbedo)):1.f;
    if(pointStreet)lights[34][1]=std::max(lights[34][1],.8f);
    lights[33][3]=static_cast<float>(pointStreet?pointCount:headlightCount);
    bool ok = cfg.testTint ? SUCCEEDED(d->SetPixelShader(pixel)) : (SUCCEEDED(d->SetVertexShader(useTexture?texturedVS:lightVS)) && SUCCEEDED(d->SetPixelShader(pixel)) &&
        SUCCEEDED(d->SetVertexShaderConstantF(0,replayWvp,4)) && SUCCEEDED(d->SetVertexShaderConstantF(4,world,4)) &&
        SUCCEEDED(d->SetPixelShaderConstantF(spot?32:0,&lights[spot?32:0][0],spot?27:35)));
    if(ok&&!cfg.testTint&&!spot)ok=SUCCEEDED(d->SetPixelShaderConstantF(75,&lights[75][0],LightRegisterCount-75));
    if(ok&&!cfg.testTint&&(!spot||pointStreet))ok=SUCCEEDED(d->SetPixelShaderConstantF(59,&lights[59][0],2));
    bool relaxed=!cfg.testTint&&(cfg.relaxedReplayDepth||vehicle);
    float configuredBias=vehicle?std::max(cfg.vehicleDepthBias,cfg.relaxedReplayDepth?cfg.worldDepthBias:0.f):cfg.worldDepthBias;
    const float clipBias[4]{relaxed&&cfg.clipReplayBias?configuredBias:0.f,0,0,0};
    if(ok&&!cfg.testTint)ok=SUCCEEDED(d->SetVertexShaderConstantF(8,clipBias,1));
    if(!cfg.testTint&&(cfg.relaxedReplayDepth||vehicle)) {
        // Keep native raster depth/slope bias with the clip-space method.
        // This avoids a disagreement with the original geometry's stored depth.
        if(!cfg.clipReplayBias){
            float bias=-configuredBias;DWORD bits=0;memcpy(&bits,&bias,4);
            ok=ok&&SUCCEEDED(d->SetRenderState(D3DRS_DEPTHBIAS,bits))&&SUCCEEDED(d->SetRenderState(D3DRS_SLOPESCALEDEPTHBIAS,0));
        }
    }
    ok = ok &&
        SUCCEEDED(d->SetRenderState(D3DRS_ZWRITEENABLE,FALSE)) && SUCCEEDED(d->SetRenderState(D3DRS_ZFUNC,relaxed?D3DCMP_LESSEQUAL:D3DCMP_EQUAL)) &&
        SUCCEEDED(d->SetRenderState(D3DRS_ALPHABLENDENABLE,TRUE)) && SUCCEEDED(d->SetRenderState(D3DRS_SEPARATEALPHABLENDENABLE,FALSE)) &&
        SUCCEEDED(d->SetRenderState(D3DRS_SRCBLEND,(cfg.testTint||cfg.independentLighting) ? D3DBLEND_ONE : D3DBLEND_DESTCOLOR)) && SUCCEEDED(d->SetRenderState(D3DRS_DESTBLEND,cfg.testTint ? D3DBLEND_ZERO : D3DBLEND_ONE)) &&
        SUCCEEDED(d->SetRenderState(D3DRS_BLENDOP,D3DBLENDOP_ADD)) && SUCCEEDED(d->SetRenderState(D3DRS_COLORWRITEENABLE,7));
    if (ok && SUCCEEDED(call())) {
        ++counters.replay;
        if(headlights) { ++headlightDraws; ++headlightReplays; if(vehicle)++headlightCarReplays; if(cutout)++headlightCutoutReplays; }
        else { ++draws; if(vehicle){++vehicleDraws;if(x360Active&&streetCount)++x360Stats.vehicleStreetDraw;if(pointStreet)++x360Stats.vehiclePointDraws;} }
        if(!cfg.testTint) { if(useTexture)++texturedReplays; else ++neutralReplays; }
    } else ++counters.failure;
    if(pointStreet)memcpy(&lights[32][0],savedHead,sizeof(savedHead));
    };
    if(streetPass)renderPass(false);
    if(headPass)renderPass(true);
}
template<class Call> HRESULT DrawX360Grass(IDirect3DDevice9* d,D3DPRIMITIVETYPE type,Call call,INT base=0,UINT min=0,UINT count=0){
    if(d!=owner||!x360Active||!cfg.enabled||cfg.testTint||!MainTarget()||NativeTOD::IsFrontend()||(type!=D3DPT_TRIANGLELIST&&type!=D3DPT_TRIANGLESTRIP&&type!=D3DPT_TRIANGLEFAN))return call();
    ++x360Stats.grassCalls;
    ShaderInfo info=GetShader(d);
    if(!info.grass){
        if(carHashes.count(info.hash))return call();
        IDirect3DPixelShader9* pixel=nullptr;if(FAILED(d->GetPixelShader(&pixel))||!pixel)return call();
        auto found=grassPixelIdentity.find(pixel);uint64_t id=0;
        if(found!=grassPixelIdentity.end())id=found->second;
        else {UINT bytes=0;if(SUCCEEDED(pixel->GetFunction(nullptr,&bytes))&&bytes>=8&&bytes<=65536&&bytes%4==0){std::vector<DWORD> input(bytes/4);if(SUCCEEDED(pixel->GetFunction(input.data(),&bytes)))id=X360Composite::Identify(input.data(),input.size());}if(grassPixelIdentity.size()<1024){pixel->AddRef();grassPixelIdentity.emplace(pixel,id);}}
        pixel->Release();if(!X360GrassShader::KnownPixel(id))return call();
        ++x360Stats.grassPixelMatches;x360Stats.grassPSHash=id;
        // Only accept a verified native projection and diffuse texture.
        IDirect3DBaseTexture9* texture=nullptr;bool textured=SUCCEEDED(d->GetTexture(0,&texture))&&texture&&texture->GetType()==D3DRTYPE_TEXTURE;if(texture)texture->Release();
        if(info.wvp.reg<0||!textured){++x360Stats.grassTransform;return call();}
    }
    ++x360Stats.grass;
    float wvp[16]{},world[16]{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1},eye[3]{};bool local=false;
    if(!Matrix(d,info.wvp,wvp)){++x360Stats.grassTransform;return call();}
    if(!ResolveWorldDraw(d,info,wvp,world,eye,local)){
        ShaderInfo derived=info;derived.eye=-1;
        const auto* ref=StableView();
        if(!ref||!CameraPosition(d,derived,wvp,world,eye)||EyeDistanceSquared(eye,ref->eye)>16.f){++x360Stats.grassTransform;return call();}
        local=false;
    }
    float selection[3]{eye[0],eye[1],eye[2]},envelope=-1.f;bool bounded=false;
    if(local){selection[0]=world[3];selection[1]=world[7];selection[2]=world[11];envelope=10.f;}
    // Static grass uses a shared camera packet so adjacent patches do not
    // independently select different lights at their geometry boundaries.
    float lights[LightRegisterCount][4]{};
    unsigned street=cfg.streets?StreetConstants(selection,lights,envelope,bounded,!local&&!bounded):0;
    unsigned head=HeadlightConstants(selection,lights,local,false,envelope);
    if(!street&&!head){++x360Stats.grassNoLights;return call();}
    float inv[16]{};if(!Invert4(world,inv))return call();
    float constants[X360GrassShader::Registers][4]{};
    constants[X360GrassShader::Registers-1][0]=1;constants[X360GrassShader::Registers-1][2]=.0001f;
    float layerScale=1.f;DWORD blend=0,dest=0;
    if(SUCCEEDED(d->GetRenderState(D3DRS_ALPHABLENDENABLE,&blend))&&blend&&SUCCEEDED(d->GetRenderState(D3DRS_DESTBLEND,&dest))&&dest==D3DBLEND_ONE){
        float shellCount[4]{};float layers=8.f;
        if(info.ambient!=20&&SUCCEEDED(d->GetVertexShaderConstantF(14,shellCount,1))&&std::isfinite(shellCount[0])&&shellCount[0]>=2.f&&shellCount[0]<=64.f)layers=shellCount[0];
        layerScale=1.f/layers;
        ++x360GrassAdditiveDraws;x360GrassMinLayerScale=std::min(x360GrassMinLayerScale,layerScale);
    }
    constants[X360GrassShader::Registers-1][3]=x360GrassCap*layerScale;
    unsigned slot=0;
    auto add=[&](const float* p,const float* color,const float* direction,float gain){
        if(slot>=X360GrassShader::Slots||p[3]<=0||color[3]<=0)return;
        float* pos=constants[slot*3],*rgb=constants[slot*3+1],*dir=constants[slot*3+2];
        for(int k=0;k<3;++k){pos[k]=inv[k*4]*p[0]+inv[k*4+1]*p[1]+inv[k*4+2]*p[2]+inv[k*4+3];rgb[k]=std::clamp(color[k]*color[3]*gain,0.f,.45f)*layerScale;if(direction)dir[k]=inv[k*4]*direction[0]+inv[k*4+1]*direction[1]+inv[k*4+2]*direction[2];}
        pos[3]=1.f/p[3];dir[3]=direction?direction[3]:-1.f;rgb[3]=1.f/std::max(.001f,1.f-dir[3]);if(!direction)rgb[3]=1;
        ++slot;
    };
    // Street packets reserve slots for rear/siren lights and are not sorted
    // by distance. Select the strongest relevant lights for this surface.
    std::array<unsigned,MaxReceiverLights> order{};for(unsigned i=0;i<street;++i)order[i]=i;
    auto score=[&](unsigned i){const float* p=lights[LightPosition(i)];const float* c=lights[LightColor(i)];float dx=selection[0]-p[0],dy=selection[1]-p[1],dz=local||bounded?selection[2]-p[2]:0.f;float distance=std::max(0.f,sqrtf(dx*dx+dy*dy+dz*dz)-std::max(0.f,envelope));return c[3]/(1.f+distance/std::max(p[3],.1f));};
    std::sort(order.begin(),order.begin()+street,[&](unsigned a,unsigned b){float x=score(a),y=score(b);return x==y?a<b:x>y;});
    for(unsigned i=0;i<std::min(street,head?4u:6u);++i){unsigned k=order[i];add(lights[LightPosition(k)],lights[LightColor(k)],nullptr,x360WorldGain*x360GrassGain);}
    for(unsigned i=0;i<head&&slot<X360GrassShader::Slots;++i)add(lights[35+i],lights[51+i],lights[43+i],x360HeadGain*x360GrassHeadGain);
    if(!slot)return call();
    IDirect3DVertexShader9* original=nullptr;if(FAILED(d->GetVertexShader(&original))||!original)return call();
    auto it=grassShaders.find(original);
    if(it==grassShaders.end()){
        IDirect3DVertexShader9* replacement=nullptr;UINT bytes=0;
        x360Stats.vsResult=E_FAIL;
        if(SUCCEEDED(original->GetFunction(nullptr,&bytes))&&bytes>=8&&bytes<=65536&&bytes%4==0){std::vector<DWORD> input(bytes/4),output;if(SUCCEEDED(original->GetFunction(input.data(),&bytes))&&X360GrassShader::BuildVertex(input,output))x360Stats.vsResult=d->CreateVertexShader(output.data(),&replacement);}
        it=grassShaders.emplace(original,replacement).first;
    }
    if(!it->second){++x360Stats.grassVS;original->Release();return call();}
    IDirect3DPixelShader9* nativePS=nullptr;if(FAILED(d->GetPixelShader(&nativePS))||!nativePS){++x360Stats.grassPS;original->Release();return call();}
    auto ps=grassPixelShaders.find(nativePS);
    if(ps==grassPixelShaders.end()){
        UINT bytes=0;IDirect3DPixelShader9* replacement=nullptr;
        x360Stats.psResult=E_FAIL;
        if(SUCCEEDED(nativePS->GetFunction(nullptr,&bytes))&&bytes>=8&&bytes<=65536&&bytes%4==0){std::vector<DWORD> input(bytes/4),output;if(SUCCEEDED(nativePS->GetFunction(input.data(),&bytes))){x360Stats.grassPSHash=X360Composite::Identify(input.data(),input.size());if(X360GrassShader::BuildPixel(input,output))x360Stats.psResult=d->CreatePixelShader(output.data(),&replacement);}}
        nativePS->AddRef();ps=grassPixelShaders.emplace(nativePS,replacement).first;
    }
    float saved[X360GrassShader::Registers][4]{};
    if(!ps->second){
        ++x360Stats.grassPS;
        // A driver may reject a patched pixel program. Keep the native
        // pixel program and its original textures/opacity in that case.
        auto fallback=grassVertexFallback.find(original);
        if(fallback==grassVertexFallback.end()){
            IDirect3DVertexShader9* replacement=nullptr;UINT bytes=0;x360Stats.fallbackResult=E_FAIL;
            if(SUCCEEDED(original->GetFunction(nullptr,&bytes))&&bytes>=8&&bytes<=65536&&bytes%4==0){std::vector<DWORD> input(bytes/4),output;if(SUCCEEDED(original->GetFunction(input.data(),&bytes))&&X360GrassShader::Build(input,output))x360Stats.fallbackResult=d->CreateVertexShader(output.data(),&replacement);}
            fallback=grassVertexFallback.emplace(original,replacement).first;
        }
        if(!fallback->second||FAILED(d->GetVertexShaderConstantF(X360GrassShader::First,&saved[0][0],X360GrassShader::Registers))){++x360Stats.grassFallbackRejected;nativePS->Release();original->Release();return call();}
        bool ok=SUCCEEDED(d->SetVertexShaderConstantF(X360GrassShader::First,&constants[0][0],X360GrassShader::Registers))&&SUCCEEDED(d->SetVertexShader(fallback->second));
        HRESULT hr=E_FAIL;if(ok){hr=call();if(SUCCEEDED(hr))++x360Stats.grassFallbackDraws;else ++x360Stats.grassFallbackRejected;}else ++x360Stats.grassFallbackRejected;
        d->SetVertexShader(original);d->SetVertexShaderConstantF(X360GrassShader::First,&saved[0][0],X360GrassShader::Registers);nativePS->Release();original->Release();return ok&&SUCCEEDED(hr)?hr:call();
    }
    if(FAILED(d->GetPixelShaderConstantF(X360GrassShader::PixelFirst,&saved[0][0],X360GrassShader::Registers))){++x360Stats.grassConstants;nativePS->Release();original->Release();return call();}
    bool ok=SUCCEEDED(d->SetPixelShaderConstantF(X360GrassShader::PixelFirst,&constants[0][0],X360GrassShader::Registers))&&SUCCEEDED(d->SetVertexShader(it->second))&&SUCCEEDED(d->SetPixelShader(ps->second));
    HRESULT hr=E_FAIL;if(ok){hr=call();x360Stats.drawResult=hr;if(SUCCEEDED(hr))++x360Stats.grassDraw;else ++x360Stats.grassFailed;}else ++x360Stats.grassConstants;
    d->SetPixelShader(nativePS);d->SetVertexShader(original);d->SetPixelShaderConstantF(X360GrassShader::PixelFirst,&saved[0][0],X360GrassShader::Registers);nativePS->Release();original->Release();return ok&&SUCCEEDED(hr)?hr:call();
}
HRESULT STDMETHODCALLTYPE Draw(IDirect3DDevice9* d, D3DPRIMITIVETYPE type, INT base, UINT min, UINT vertices, UINT start, UINT primitives) {
    ++counters.dip; Report();
    HRESULT hr = NativeShadows::Draw(d,[&]{return DrawX360Grass(d,type,[&]{return originalDraw(d,type,base,min,vertices,start,primitives);},base,min,vertices);});
    if (SUCCEEDED(hr)) Replay(d,type,[&] { return originalDraw(d,type,base,min,vertices,start,primitives); });
    return hr;
}
HRESULT STDMETHODCALLTYPE DrawPrimitive(IDirect3DDevice9* d, D3DPRIMITIVETYPE type, UINT start, UINT primitives) {
    ++counters.dp; Report();
    HRESULT hr = NativeShadows::Draw(d,[&]{return DrawX360Grass(d,type,[&]{return originalDrawPrimitive(d,type,start,primitives);});});
    if (SUCCEEDED(hr)) Replay(d,type,[&] { return originalDrawPrimitive(d,type,start,primitives); });
    return hr;
}
bool AttachDevice(IDirect3DDevice9* d);
void CheckDispatch(IDirect3DDevice9* d, const char* phase) {
    if (d != owner) return;
    void** table = *reinterpret_cast<void***>(d);
    if (table != attachedTable || table[82] != reinterpret_cast<void*>(&Draw)) {
        Log("DX9 dispatch changed after %s",phase);
        AttachDevice(d);
    }
}
HRESULT STDMETHODCALLTYPE EndScene(IDirect3DDevice9* d) {
    ++counters.end; Report();
    HRESULT hr=originalEndScene(d); CheckDispatch(d,"EndScene"); return hr;
}
HRESULT STDMETHODCALLTYPE Present(IDirect3DDevice9* d, const RECT* a, const RECT* b, HWND w, const RGNDATA* r) {
    ++counters.present; ReportFrame(); Report(); if (d == owner) ResetDrawBudgets();
    HRESULT hr=originalPresent(d,a,b,w,r); CheckDispatch(d,"Present"); return hr;
}
HRESULT STDMETHODCALLTYPE BeginScene(IDirect3DDevice9* d) {
    ++counters.begin; Report(); HRESULT hr=originalBeginScene(d); CheckDispatch(d,"BeginScene"); return hr;
}
HRESULT STDMETHODCALLTYPE Reset(IDirect3DDevice9* d, D3DPRESENT_PARAMETERS* params) {
    if(d==owner){ResetDrawBudgets();ClearLightSlots();ClearFlareBuffer();ClearMoonTexture();}
    Log("DX9 Reset requested");
    HRESULT hr=originalReset(d,params);
    Log("DX9 Reset result=%08X",static_cast<unsigned>(hr));
    if (SUCCEEDED(hr)) CheckDispatch(d,"Reset");
    return hr;
}
template<class T> bool ReplaceSlot(void** slot, T replacement, T& original) {
    if (*slot == reinterpret_cast<void*>(replacement)) return original != nullptr;
    if (original && *slot != reinterpret_cast<void*>(original)) return false;
    DWORD protection = 0;
    if (!VirtualProtect(slot,sizeof(void*),PAGE_READWRITE,&protection)) return false;
    original = reinterpret_cast<T>(*slot); *slot = reinterpret_cast<void*>(replacement);
    DWORD ignored = 0; VirtualProtect(slot,sizeof(void*),protection,&ignored);
    return true;
}
bool AttachDevice(IDirect3DDevice9* d) {
    void** table = *reinterpret_cast<void***>(d);
    bool dip=ReplaceSlot(&table[82],&Draw,originalDraw);
    bool present=ReplaceSlot(&table[17],&Present,originalPresent);
    bool dp=ReplaceSlot(&table[81],&DrawPrimitive,originalDrawPrimitive);
    bool es=ReplaceSlot(&table[42],&EndScene,originalEndScene);
    bool bs=ReplaceSlot(&table[41],&BeginScene,originalBeginScene);
    bool reset=ReplaceSlot(&table[16],&Reset,originalReset);
    if (dip && present) attachedTable=table;
    Log("DX9 attach table=%p DIP=%d DP=%d Present=%d BeginScene=%d EndScene=%d Reset=%d",static_cast<void*>(table),dip,dp,present,bs,es,reset);
    return dip && present;
}
void OnDeviceDestroyed(IDirect3DDevice9* d) {
    if (d!=owner) return;
    compactPointLights=false;
    ClearLightSlots();
    ClearFlareBuffer();
    ClearMoonTexture();
    ClearRainShaders();
    nativeFlarePending.clear();nativeFlareActive.clear();
    pendingSirens.clear();activeSirens.clear();sirenBudgetUntil=0;sirenBudgetActive=false;
    pendingRear.clear();activeRear.clear();rearTime=0;
    NativeShadows::Clear();
    if (lightVS) { lightVS->Release(); lightVS=nullptr; }
    if (lightPS) { lightPS->Release(); lightPS=nullptr; }
    if (tintPS) { tintPS->Release(); tintPS=nullptr; }
    if (carPS) { carPS->Release(); carPS=nullptr; }
    if (flarePS) { flarePS->Release(); flarePS=nullptr; }
    if (moonPS) {moonPS->Release();moonPS=nullptr;}
    if(texturedVS) { texturedVS->Release(); texturedVS=nullptr; }
    if(texturedWorldPS) { texturedWorldPS->Release(); texturedWorldPS=nullptr; }
    if(texturedCarPS) { texturedCarPS->Release(); texturedCarPS=nullptr; }
    if(windowPS) { windowPS->Release(); windowPS=nullptr; }
    if(emissivePS){emissivePS->Release();emissivePS=nullptr;}
    if(emissiveVS){emissiveVS->Release();emissiveVS=nullptr;}
    if(emissiveColorVS){emissiveColorVS->Release();emissiveColorVS=nullptr;}
    emissiveDraws=0;
    ClearNightWindowArt();
    windowFactor=0;windowDraws=windowChecks=0;
    for(auto shader:{&headlightPS,&headlightCarPS,&texturedHeadlightPS,&texturedHeadlightCarPS}) if(*shader) { (*shader)->Release(); *shader=nullptr; }
    for(auto& item:diffuseSamplerCache)item.first->Release();
    diffuseSamplerCache.clear();
    references.clear(); stableReferences.clear();frameVehicleReferences.clear();ClearHeadlights();
    for(auto& item:grassShaders)if(item.second)item.second->Release();grassShaders.clear();
    for(auto& item:grassVertexFallback)if(item.second)item.second->Release();grassVertexFallback.clear();
    for(auto& item:grassPixelShaders){item.first->Release();if(item.second)item.second->Release();}grassPixelShaders.clear();
    for(auto& item:grassPixelIdentity)item.first->Release();grassPixelIdentity.clear();
    for (auto& item : objectCache) item.first->Release();
    objectCache.clear(); ClearBounds(); compileAttempted=false; owner=nullptr;
}
#include "NativeTimeOfDay.h"
#include "FrontendLighting.h"
#include "NativeVisualLook.h"
#include "SkySun.h"
#include "SkyDiagnostics.h"
#include "SavedLights.h"
#include "NativeLampState.h"
#include "NativeHeadlights.h"
#include "X360Sun.h"
#include "DeviceForwarder.h"
HRESULT STDMETHODCALLTYPE CreateDevice(IDirect3D9* d3d, UINT adapter, D3DDEVTYPE type, HWND window, DWORD flags, D3DPRESENT_PARAMETERS* params, IDirect3DDevice9** device) {
    HRESULT hr = originalCreateDevice(d3d,adapter,type,window,flags,params,device);
    if (SUCCEEDED(hr) && device && *device) {
        IDirect3DDevice9* real=*device;
        auto wrapper=new(std::nothrow) DeviceForwarder(real);
        if (wrapper) {
            if (owner && owner!=real) OnDeviceDestroyed(owner);
            owner=real; *device=wrapper; LoadStreetLamps(); Reload(); SavedLights::LoadOnce(); NativeTOD::Install(gameRoot); SkyDiagnostics::Init(); NativeLampState::Install(); NativeHeadlights::Install();
            DiscoverWorldShaders(); NativeShadows::DiscoverOverlays(); NativeShadows::InstallNativeLevel(); Log("DX9 forwarding device installed wrapper=%p real=%p window=%p flags=%08X",static_cast<void*>(wrapper),static_cast<void*>(real),static_cast<void*>(window),flags);
        } else Log("DX9 wrapper allocation failed; original device retained");
    }
    return hr;
}
IDirect3D9* WINAPI Create9(UINT sdk) {
    IDirect3D9* d = originalCreate9(sdk);
    if (d) { void** table = *reinterpret_cast<void***>(d); ReplaceSlot(&table[16],&CreateDevice,originalCreateDevice); }
    return d;
}
bool Install() {
    BYTE* base = reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr));
    auto dos = reinterpret_cast<IMAGE_DOS_HEADER*>(base);
    if (!base || dos->e_magic != IMAGE_DOS_SIGNATURE) return false;
    auto nt = reinterpret_cast<IMAGE_NT_HEADERS32*>(base+dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE || nt->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR32_MAGIC) return false;
    auto directory = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!directory.VirtualAddress || !directory.Size) return false;
    auto entry = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(base+directory.VirtualAddress);
    for (; entry->Name; ++entry) {
        if (_stricmp(reinterpret_cast<const char*>(base+entry->Name),"d3d9.dll") || !entry->OriginalFirstThunk) continue;
        auto names = reinterpret_cast<IMAGE_THUNK_DATA32*>(base+entry->OriginalFirstThunk);
        auto slots = reinterpret_cast<IMAGE_THUNK_DATA32*>(base+entry->FirstThunk);
        for (; names->u1.AddressOfData; ++names,++slots) {
            if (IMAGE_SNAP_BY_ORDINAL32(names->u1.Ordinal)) continue;
            auto imported = reinterpret_cast<IMAGE_IMPORT_BY_NAME*>(base+names->u1.AddressOfData);
            if (!strcmp(reinterpret_cast<const char*>(imported->Name),"Direct3DCreate9")) return ReplaceSlot(reinterpret_cast<void**>(&slots->u1.Function),&Create9,originalCreate9);
        }
    }
    return false;
}
}

extern "C" __declspec(dllexport) void __cdecl MWDynamicLighting_SetLampIntact(uint32_t section,uint32_t instance,BOOL intact) {
    if(section) QueueLampState(LampOwnerKey(section,instance),intact!=FALSE);
}
extern "C" __declspec(dllexport) void __cdecl MWDynamicLighting_ResetLampStates() {
    QueueLampState(0,true);
}

BOOL WINAPI DllMain(HINSTANCE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(module);
        wchar_t path[MAX_PATH]{};
        if (!GetModuleFileNameW(module,path,MAX_PATH)) return TRUE;
        std::wstring folder(path); folder.resize(folder.find_last_of(L"\\/")+1);
        iniPath = folder + L"MWDynamicLighting.ini";
        shaderFolder=folder+L"MWDynamicLighting\\";
        wchar_t game[MAX_PATH]{}; GetModuleFileNameW(nullptr,game,MAX_PATH);
        gameRoot=game; gameRoot.resize(gameRoot.find_last_of(L"\\/")+1); hotPath=gameRoot+L"TRACKS\\HotPositionL2RA.HOT";
        Reload();
        Install();
    }
    return TRUE;
}
