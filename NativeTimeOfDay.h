#pragma once
#include "BuildingEmissionClock.h"

namespace NativeTOD {
constexpr uint32_t ClassKey=0x399ED882u;
constexpr std::array<uint32_t,8> StockKeys{0x3DCFA673u,0xB902CFADu,0x59C373C3u,0xD835D0C8u,0xA01A3942u,0x0E1C797Cu,0x94ABDFF0u,0x919B6689u};
using LookupFn=void* (__cdecl*)(uint32_t,uint32_t);
using ConstructFn=void* (__thiscall*)(void*,uint32_t,uint32_t,uint32_t);
using BlendFn=void (__thiscall*)(void*,float,void*,void*);
LookupFn lookup=nullptr;
ConstructFn construct=nullptr;
BlendFn blend=nullptr;
struct Collection { uint32_t key,parent; alignas(4) uint32_t instance[5]{}; bool loaded=false,attemptedLoad=false; };
std::vector<Collection> extras;
bool installed=false, attempted=false;

uint32_t Read32(const void* p) { uint32_t value; memcpy(&value,p,4); return value; }
bool Stock(uint32_t key) { return std::find(StockKeys.begin(),StockKeys.end(),key)!=StockKeys.end(); }
void Discover(const std::wstring& rootPath) {
    std::wstring path=rootPath+L"GLOBAL\\attributes.bin";
    FILE* f=nullptr;
    if(_wfopen_s(&f,path.c_str(),L"rb")||!f) { Log("NativeTOD: GLOBAL/attributes.bin unavailable"); return; }
    if(fseek(f,0,SEEK_END)!=0) { fclose(f);return; }
    long length=ftell(f); rewind(f);
    if(length<64||length>64*1024*1024) { fclose(f);return; }
    std::vector<BYTE> bytes(static_cast<size_t>(length));
    bool ok=fread(bytes.data(),1,bytes.size(),f)==bytes.size(); fclose(f);
    if(!ok||memcmp(bytes.data(),"VPAK",4)||Read32(bytes.data()+4)!=1) { Log("NativeTOD: unsupported VPAK header");return; }
    size_t trailer=Read32(bytes.data()+0x20),begin=0,end=0;
    for(size_t i=trailer;i+8<=bytes.size();) {
        size_t size=Read32(bytes.data()+i+4); if(size<8||size>bytes.size()-i)break;
        if(!memcmp(bytes.data()+i,"NtaD",4)) { begin=i+8;end=i+size;break; }
        i+=size;
    }
    if(!begin||end<=begin) { Log("NativeTOD: NtaD descriptor block missing");return; }
    std::unordered_set<uint32_t> seen; unsigned stockCount=0;
    size_t classHeader=0;
    for(size_t i=begin;i+32<=end;i+=4) if(Read32(bytes.data()+i)==ClassKey&&Read32(bytes.data()+i+16)==0x64&&Read32(bytes.data()+i+4)<=128) {classHeader=i;break;}
    if(!classHeader) { Log("NativeTOD: timeofdaylighting schema not found");return; }
    for(size_t i=classHeader+32;i+32<=end;i+=4) {
        if(Read32(bytes.data()+i+4)!=ClassKey)continue;
        uint32_t key=Read32(bytes.data()+i);
        if(!key||key==ClassKey||Read32(bytes.data()+i+12)>256||Read32(bytes.data()+i+20)>256||Read32(bytes.data()+i+24)!=2||!seen.insert(key).second)continue;
        if(Stock(key)) ++stockCount;
        else if(extras.size()<256) { uint32_t parent=Read32(bytes.data()+i+8);extras.push_back(Collection{key,parent}); Log("NativeTOD: extra collection %08X parent=%08X",key,parent); }
    }
    if(stockCount!=StockKeys.size()) { extras.clear(); Log("NativeTOD: stock descriptor verification failed (%u)",stockCount);return; }
    Log("NativeTOD: verified %u stock collections; discovered %zu additional collections",stockCount,extras.size());
}

void HashMix(uint32_t& a,uint32_t& b,uint32_t& c) {
    a-=b+c;a^=c>>13;b-=c+a;b^=a<<8;c-=a+b;c^=b>>13;
    a-=b+c;a^=c>>12;b-=c+a;b^=a<<16;c-=a+b;c^=b>>5;
    a-=b+c;a^=c>>3;b-=c+a;b^=a<<10;c-=a+b;c^=b>>15;
}
uint32_t CollectionHash(const std::string& name) {
    uint32_t a=0x9e3779b9u,b=a,c=0xabcdef00u;size_t i=0;
    auto byte=[&](size_t index){return static_cast<uint32_t>(static_cast<unsigned char>(name[index]));};
    while(name.size()-i>=12){
        a+=byte(i)|(byte(i+1)<<8)|(byte(i+2)<<16)|(byte(i+3)<<24);
        b+=byte(i+4)|(byte(i+5)<<8)|(byte(i+6)<<16)|(byte(i+7)<<24);
        c+=byte(i+8)|(byte(i+9)<<8)|(byte(i+10)<<16)|(byte(i+11)<<24);
        HashMix(a,b,c);i+=12;
    }
    c+=static_cast<uint32_t>(name.size());
    for(size_t j=0;i+j<name.size();++j){
        if(j<4)a+=byte(i+j)<<(8*j);
        else if(j<8)b+=byte(i+j)<<(8*(j-4));
        else c+=byte(i+j)<<(8*(j-7));
    }
    HashMix(a,b,c);return c;
}
Collection* FindExtra(uint32_t key) {
    auto it=std::find_if(extras.begin(),extras.end(),[&](const Collection& c){return c.key==key;});
    return it==extras.end()?nullptr:&*it;
}
uint32_t ConfigKey(const std::wstring& value) {
    if(value.empty()||_wcsicmp(value.c_str(),L"stock")==0)return 0;
    if(value.size()>2&&value[0]==L'0'&&(value[1]==L'x'||value[1]==L'X')){
        wchar_t* end=nullptr;auto key=wcstoul(value.c_str()+2,&end,16);return end!=value.c_str()+2&&!*end?static_cast<uint32_t>(key):0;
    }
    std::string name;for(auto c:value){if(c<32||c>126)return 0;name.push_back(static_cast<char>(c));}
    return CollectionHash(name);
}
constexpr size_t GradeCount=6;
constexpr size_t GradeOffsets[]{0x00,0x10,0x20,0x60,0x50,0x90};
constexpr size_t ScalarCount=7;
constexpr size_t ScalarOffsets[]{0x80,0x74,0x70,0x44,0x40,0x78,0x7c};
constexpr const wchar_t* ScalarKeys[]{L"FogDistanceScale",L"FogHazeColourScale",L"FogSkyColourScale",L"EnvSkyBrightness",L"CarSpecScale",L"FogInLightScatter",L"FogSunFalloff"};
struct Grade {
    float tint[GradeCount][3]{{1.f,1.f,1.f},{1.f,1.f,1.f},{1.f,1.f,1.f},{1.f,1.f,1.f},{1.f,1.f,1.f},{1.f,1.f,1.f}};
    float gain[GradeCount]{1.f,1.f,1.f,1.f,1.f,1.f};
    float rgb[GradeCount][3]{};
    bool absolute[GradeCount]{};
    float scalar[ScalarCount]{};
    bool scalarOverride[ScalarCount]{};
    float visual[8]{1.f,1.f,1.f,1.f,1.f,1.f,1.f,1.f};
    float visualAbsolute=0.f;
    float visualMultiply[8]{1.f,1.f,1.f,1.f,1.f,1.f,1.f,1.f};
    float visualTarget[8]{};
    float sun[5]{1.f,.82f,.48f,1.f,1.f};
    float skySunBlend=0.f;
    VehicleMaterial vehicleMaterial;
    std::array<bool,4> vehicleOverrides{};
};
struct ScheduleRow {
    std::wstring name,collection,overcast,fallback;
    int minute=0;
    bool enabled=true;
    Grade grade{};
};
struct Phase {
    int minute;
    uint32_t sunny,overcast;
    bool custom;
    Grade grade{};
    uint32_t fallback=0;
};
struct Transition { const Phase* from; const Phase* to; float factor; };
bool IsBaseStock(uint32_t key){return key==StockKeys[0]||key==StockKeys[1];}
bool AvailableCollection(uint32_t key){return IsBaseStock(key)||FindExtra(key)!=nullptr;}
std::vector<Phase> phases;
bool scheduleEnabled=true,hasCustomPhases=false,stockPresetsEnabled=false;
Grade stockGrades[4];
bool visualEnabled=false,sunEnabled=false,skySunEnabled=false,appearanceValid=false;
Grade appearance;
unsigned appearanceFrame=0;
float lastGameTime=0.f;
unsigned clockFrame=0;
bool clockValid=false;
const volatile uint32_t* frontendFlow=nullptr;
bool IsFrontend(){return installed&&cfg.enabled&&cfg.frontendLighting&&frontendFlow&&*frontendFlow==3u;}
bool frontendClockValid=false;
float frontendTime=0.f,frontendWeather=0.f;
float frontendRGB[3][3]{};
bool frontendRGBValid=false;
float frontendWeight=0.f;
Grade frontendAppearance;
bool frontendAppearanceValid=false;
unsigned frontendTickFrame=UINT_MAX;
ULONGLONG frontendTickTime=0;
void CaptureFrontendEnvironment(void* output,float time,float weather){
    if(!frontendFlow||*frontendFlow!=6u||!IsValidSunClock(time)||!std::isfinite(weather))return;
    frontendClockValid=true;
    frontendTime=time;frontendWeather=std::clamp(weather,0.f,1.f);
    frontendRGBValid=false;
    float rgb[3][3];
    for(size_t i=0;i<3;++i){
        memcpy(rgb[i],static_cast<BYTE*>(output)+GradeOffsets[i],12);
        if(!FrontendMath::ValidRGB(rgb[i]))return;
    }
    memcpy(frontendRGB,rgb,sizeof(rgb));
    frontendRGBValid=true;
}
bool ClockReady(){return clockValid&&frameIndex-clockFrame<=2;}
float BuildingEmissionFactor(){
    if(cfg.forceNight)return 1.f;
    if(!clockValid)return windowFactor;
    return BuildingEmissionClock(lastGameTime,windowFactor);
}
float MoonFactor(){
    if(cfg.forceNight)return 1.f;
    // Use one game-clock snapshot per presented frame for sky and receivers.
    static unsigned sampledFrame=UINT_MAX;
    static float sampled=0.f;
    if(sampledFrame!=frameIndex){sampledFrame=frameIndex;sampled=clockValid?MoonMath::NightFactor(lastGameTime):0.f;}
    return sampled;
}
float moonAmbientRestore[3]{1.f,1.f,1.f},moonDiffuseRestore[3]{1.f,1.f,1.f};
bool moonEnvironmentApplied=false;
unsigned moonEnvironmentFrame=0;
void RestoreMoonGateColors(float ambient[4],float diffuse[4]){
    if(!cfg.moonEnabled||!cfg.moonNativeEnvironment||!moonEnvironmentApplied||frameIndex-moonEnvironmentFrame>2)return;
    // Native material shaders may scale the environment colors. Undo the
    // environmental lift proportionally, rather than subtracting a constant.
    for(int i=0;i<3;++i){ambient[i]*=moonAmbientRestore[i];diffuse[i]*=moonDiffuseRestore[i];}
}
void ApplyMoonEnvironment(void* output,float gameTime) {
    moonEnvironmentApplied=false;
    if(!cfg.enabled||!cfg.moonEnabled||!cfg.moonNativeEnvironment||cfg.testTint)return;
    const float weight=cfg.forceNight?1.f:MoonMath::NightFactor(gameTime);
    if(weight<=0.f||(cfg.moonAmbient<=0.f&&cfg.moonNativeDiffuse<=0.f))return;
    // Same verified RGB offsets used by ApplyGrade; preserve the fourth
    // components and every other field, including fog and native sun direction.
    auto* bytes=static_cast<BYTE*>(output);
    float ambient[3],diffuse[3];
    memcpy(diffuse,bytes+GradeOffsets[0],12);
    memcpy(ambient,bytes+GradeOffsets[1],12);
    MoonMath::AddEnvironmental(ambient,cfg.moonRGB,cfg.moonAmbient,weight,moonAmbientRestore);
    MoonMath::AddEnvironmental(diffuse,cfg.moonRGB,cfg.moonNativeDiffuse,weight,moonDiffuseRestore);
    memcpy(bytes+GradeOffsets[0],diffuse,12);
    memcpy(bytes+GradeOffsets[1],ambient,12);
    moonEnvironmentApplied=true;moonEnvironmentFrame=frameIndex;
}
using FinalBlendFn=void (__thiscall*)(void*,float,void*,void*);
FinalBlendFn finalBlend=nullptr;

std::wstring PhaseValue(const wchar_t* section,const wchar_t* key) {
    wchar_t value[128]{};
    GetPrivateProfileStringW(section,key,L"",value,128,iniPath.c_str());
    std::wstring s=value;
    auto first=s.find_first_not_of(L" \t");
    return first==std::wstring::npos?L"":s.substr(first,s.find_last_not_of(L" \t")-first+1);
}
int ParseTime(const std::wstring& s) {
    if(s.size()!=5||s[2]!=L':')return -1;
    for(size_t i:{0u,1u,3u,4u})if(s[i]<L'0'||s[i]>L'9')return -1;
    int h=(s[0]-L'0')*10+s[1]-L'0',m=(s[3]-L'0')*10+s[4]-L'0';
    return h<24&&m<60?h*60+m:-1;
}
bool AddPhase(int minute,uint32_t sunny,uint32_t overcast,bool custom,const Grade& grade={},uint32_t fallback=0) {
    if(minute<0||minute>=1440)return false;
    if(std::any_of(phases.begin(),phases.end(),[&](const Phase& p){return p.minute==minute;}))return false;
    phases.push_back({minute,sunny,overcast,custom,grade,fallback});
    return true;
}
constexpr const wchar_t* GradeKeys[]{L"Diffuse",L"Ambient",L"Specular",L"FogHaze",L"FogSky",L"FixedFunctionSky"};
Grade ReadGrade(const wchar_t* section) {
    Grade result;
    for(size_t i=0;i<GradeCount;++i) {
        auto value=PhaseValue(section,GradeKeys[i]);
        float r,g,b,gain;wchar_t tail=0;
        if(swscanf_s(value.c_str(),L"%f,%f,%f,%f %lc",&r,&g,&b,&gain,&tail,1)==4&&
           std::isfinite(r)&&std::isfinite(g)&&std::isfinite(b)&&std::isfinite(gain)){
            result.tint[i][0]=std::clamp(r,0.f,1.f);result.tint[i][1]=std::clamp(g,0.f,1.f);result.tint[i][2]=std::clamp(b,0.f,1.f);
            result.gain[i]=std::clamp(gain,0.f,4.f);
        }
        auto key=std::wstring(GradeKeys[i])+L"RGB";
        value=PhaseValue(section,key.c_str());
        if(swscanf_s(value.c_str(),L"%f,%f,%f %lc",&r,&g,&b,&tail,1)==3&&
           std::isfinite(r)&&std::isfinite(g)&&std::isfinite(b)){
            result.rgb[i][0]=std::clamp(r,0.f,4.f);result.rgb[i][1]=std::clamp(g,0.f,4.f);result.rgb[i][2]=std::clamp(b,0.f,4.f);
            result.absolute[i]=true;
        }
    }
    for(size_t i=0;i<ScalarCount;++i){
        auto value=PhaseValue(section,ScalarKeys[i]);
        wchar_t* end=nullptr;
        float v=wcstof(value.c_str(),&end);
        if(end!=value.c_str()&&!*end&&std::isfinite(v)){
            result.scalar[i]=std::clamp(v,i==6?-20.f:0.f,20.f);
            result.scalarOverride[i]=true;
        }
    }
    const wchar_t* visualKeys[]{L"VisualBrightness",L"VisualSaturation",L"VisualBlackBloom",L"VisualColourBloom",L"VisualBloomRed",L"VisualBloomGreen",L"VisualBloomBlue",L"VisualVignette"};
    const wchar_t* sunKeys[]{L"SunRed",L"SunGreen",L"SunBlue",L"SunScale",L"SunIntensity"};
    auto read=[&](const wchar_t* key,float fallback,float maxValue){
        auto value=PhaseValue(section,key);wchar_t* end=nullptr;
        float v=wcstof(value.c_str(),&end);
        return end!=value.c_str()&&!*end&&std::isfinite(v)?std::clamp(v,0.f,maxValue):fallback;
    };
    for(size_t i=0;i<8;++i)result.visual[i]=read(visualKeys[i],result.visual[i],2.f);
    result.visualAbsolute=read(L"VisualAbsolute",0.f,1.f);
    for(size_t i=0;i<8;++i){
        result.visualMultiply[i]=result.visual[i]*(1.f-result.visualAbsolute);
        result.visualTarget[i]=result.visual[i]*result.visualAbsolute;
    }
    for(size_t i=0;i<5;++i)result.sun[i]=read(sunKeys[i],result.sun[i],i<3?1.f:2.f);
    result.skySunBlend=read(L"SkySunBlend",0.f,1.f);
    const wchar_t* materialKeys[]{L"VehicleDiffuseIntensity",L"VehicleSpecularIntensity",L"VehicleSpecularPower",L"VehicleMaxContribution"};
    float* materialValues[]{&result.vehicleMaterial.diffuse,&result.vehicleMaterial.specular,&result.vehicleMaterial.power,&result.vehicleMaterial.total};
    const float minimum[]{0.f,0.f,2.f,0.f},maximum[]{8.f,8.f,128.f,1.f};
    for(size_t i=0;i<4;++i) {
        auto value=PhaseValue(section,materialKeys[i]);wchar_t* end=nullptr;
        float v=wcstof(value.c_str(),&end);
        if(end!=value.c_str()&&!*end&&std::isfinite(v)) {
            *materialValues[i]=std::clamp(v,minimum[i],maximum[i]);
            result.vehicleOverrides[i]=true;
        }
    }
    return result;
}
bool ReadScheduleRows(std::vector<ScheduleRow>& rows,bool& enabled) {
    std::vector<wchar_t> sections(32768);
    DWORD count=GetPrivateProfileSectionNamesW(sections.data(),static_cast<DWORD>(sections.size()),iniPath.c_str());
    if(count>=sections.size()-2)return false;
    std::vector<ScheduleRow> loaded;
    for(const wchar_t* section=sections.data();*section;section+=wcslen(section)+1) {
        if(_wcsnicmp(section,L"Timecycle.",10)!=0)continue;
        if(loaded.size()>=256)return false;
        ScheduleRow row;row.name=section+10;row.minute=ParseTime(PhaseValue(section,L"Time"));
        row.collection=PhaseValue(section,L"Collection");row.overcast=PhaseValue(section,L"Overcast");
        row.fallback=PhaseValue(section,L"Fallback");
        row.enabled=GetPrivateProfileIntW(section,L"Enabled",1,iniPath.c_str())!=0;
        row.grade=ReadGrade(section);
        loaded.push_back(std::move(row));
    }
    enabled=GetPrivateProfileIntW(L"Timecycle",L"Enabled",1,iniPath.c_str())!=0;
    rows.swap(loaded);return true;
}
bool ApplySchedule(const std::vector<ScheduleRow>& rows,bool enabled) {
    scheduleEnabled=enabled;
    phases.clear();
    AddPhase(360,StockKeys[1],StockKeys[3],false);
    AddPhase(720,StockKeys[0],StockKeys[2],false);
    AddPhase(1080,StockKeys[1],StockKeys[3],false);
    for(const auto& row:rows){
        if(!row.enabled)continue;
        int minute=row.minute;
        uint32_t key=ConfigKey(row.collection);
        if(!AvailableCollection(key))key=ConfigKey(row.fallback);
        if(minute<0||!AvailableCollection(key)){
            continue;
        }
        uint32_t overcast=row.overcast.empty()?key:ConfigKey(row.overcast);
        if(IsBaseStock(key)||!FindExtra(overcast))overcast=key;
        AddPhase(minute,key,overcast,true,row.grade,ConfigKey(row.fallback));
    }
    std::sort(phases.begin(),phases.end(),[](const Phase& a,const Phase& b){return a.minute<b.minute;});
    hasCustomPhases=std::any_of(phases.begin(),phases.end(),[](const Phase& p){return p.custom;});
    return hasCustomPhases;
}
bool BuildSchedule() {
    std::vector<ScheduleRow> rows;bool enabled=true;
    if(!ReadScheduleRows(rows,enabled)){Log("NativeTOD: INI schedule could not be read");return false;}
    auto result=ApplySchedule(rows,enabled);
    for(const auto& row:rows)if(row.enabled)Log("NativeTOD: configured %ls %02d:%02d %ls available=%d fallback=%ls",row.name.c_str(),row.minute/60,row.minute%60,row.collection.c_str(),AvailableCollection(ConfigKey(row.collection)),row.fallback.c_str());
    return result;
}
Transition Evaluate(float gameTime) {
    if(phases.size()<2||!std::isfinite(gameTime)||gameTime<0.f||gameTime>1.f)return {};
    float minute=gameTime*1440.f;
    if(minute>=1440.f)minute=0.f;
    auto upper=std::upper_bound(phases.begin(),phases.end(),minute,[](float m,const Phase& p){return m<p.minute;});
    const Phase& to=upper==phases.end()?phases.front():*upper;
    const Phase& from=upper==phases.begin()?phases.back():*(upper-1);
    float a=static_cast<float>(from.minute),b=static_cast<float>(to.minute);
    if(b<=a)b+=1440.f;
    if(minute<a)minute+=1440.f;
    return {&from,&to,std::clamp((minute-a)/(b-a),0.f,1.f)};
}
Grade MixAppearance(const Grade& a,const Grade& b,float t) {
    Grade out;
    for(size_t i=0;i<8;++i)out.visual[i]=a.visual[i]+(b.visual[i]-a.visual[i])*t;
    out.visualAbsolute=a.visualAbsolute+(b.visualAbsolute-a.visualAbsolute)*t;
    for(size_t i=0;i<8;++i){
        out.visualMultiply[i]=a.visualMultiply[i]+(b.visualMultiply[i]-a.visualMultiply[i])*t;
        out.visualTarget[i]=a.visualTarget[i]+(b.visualTarget[i]-a.visualTarget[i])*t;
    }
    for(size_t i=0;i<5;++i)out.sun[i]=a.sun[i]+(b.sun[i]-a.sun[i])*t;
    out.skySunBlend=a.skySunBlend+(b.skySunBlend-a.skySunBlend)*t;
    out.vehicleMaterial=BlendVehicleMaterial(a.vehicleMaterial,b.vehicleMaterial,t);
    return out;
}
Grade ResolveVehicleDefaults(Grade grade) {
    if(!grade.vehicleOverrides[0])grade.vehicleMaterial.diffuse=cfg.vehicleMaterial.diffuse;
    if(!grade.vehicleOverrides[1])grade.vehicleMaterial.specular=cfg.vehicleMaterial.specular;
    if(!grade.vehicleOverrides[2])grade.vehicleMaterial.power=cfg.vehicleMaterial.power;
    if(!grade.vehicleOverrides[3])grade.vehicleMaterial.total=cfg.vehicleMaterial.total;
    return grade;
}
Grade PhaseAppearance(const Phase& phase,float weather) {
    if(phase.custom)return ResolveVehicleDefaults(phase.grade);
    bool day=phase.sunny==StockKeys[0];
    return MixAppearance(ResolveVehicleDefaults(stockGrades[day?0:1]),ResolveVehicleDefaults(stockGrades[day?2:3]),weather);
}
bool EvaluateAppearance(float gameTime,float weather,Grade& result) {
    if(!std::isfinite(weather))return false;
    weather=std::clamp(weather,0.f,1.f);
    auto t=Evaluate(gameTime);
    if(!t.from||!t.to)return false;
    result=MixAppearance(PhaseAppearance(*t.from,weather),PhaseAppearance(*t.to,weather),t.factor);
    if(!scheduleEnabled) {
        const float minute=gameTime*1440.f;
        const float daytime=std::clamp(1.f-std::fabs(minute-720.f)/360.f,0.f,1.f);
        const auto day=MixAppearance(ResolveVehicleDefaults(stockGrades[0]),ResolveVehicleDefaults(stockGrades[2]),weather);
        const auto dusk=MixAppearance(ResolveVehicleDefaults(stockGrades[1]),ResolveVehicleDefaults(stockGrades[3]),weather);
        result.vehicleMaterial=BlendVehicleMaterial(dusk.vehicleMaterial,day.vehicleMaterial,daytime);
    }
    return true;
}
void UpdateAppearance(float gameTime,float weather) {
    appearanceValid=EvaluateAppearance(gameTime,weather,appearance);
    if(!appearanceValid)return;
    appearanceFrame=frameIndex;
}
bool AppearanceReady() {return cfg.enabled&&appearanceValid&&frameIndex-appearanceFrame<=2;}
VehicleMaterial CurrentVehicleMaterial() {
    return cfg.vehicleTimecycleMaterials&&AppearanceReady()?appearance.vehicleMaterial:cfg.vehicleMaterial;
}
void* LoadExtra(uint32_t key) {
    auto* c=FindExtra(key);
    if(!c)return nullptr;
    if(!c->loaded&&!c->attemptedLoad){
        c->attemptedLoad=true;
        void* collection=lookup(ClassKey,c->key);
        if(collection){
            construct(c->instance,c->key,0,0);
            c->loaded=c->instance[1]==reinterpret_cast<uintptr_t>(collection)&&c->instance[2]!=0;
        }
        Log("NativeTOD: collection %08X %s",c->key,c->loaded?"loaded":"unavailable; stock fallback");
    }
    return c->loaded?static_cast<void*>(c->instance):nullptr;
}
void ApplyGrade(void* buffer,const Grade& grade) {
    for(size_t group=0;group<GradeCount;++group) {
        auto* address=static_cast<BYTE*>(buffer)+GradeOffsets[group];
        float rgb[3];memcpy(rgb,address,sizeof(rgb));
        for(int k=0;k<3;++k)rgb[k]=(grade.absolute[group]?grade.rgb[group][k]:rgb[k])*grade.tint[group][k]*grade.gain[group];
        memcpy(address,rgb,sizeof(rgb));
    }
    for(size_t i=0;i<ScalarCount;++i)
        if(grade.scalarOverride[i])memcpy(static_cast<BYTE*>(buffer)+ScalarOffsets[i],&grade.scalar[i],4);
}
void StockBlend(void* output,float factor,void* a,void* b,int sunny,int overcast) {
    blend(output,factor,a,b);
    if(IsFrontend()||!stockPresetsEnabled||!std::isfinite(factor))return;
    float weather=std::clamp(factor,0.f,1.f);
    if(weather<=0.f){ApplyGrade(output,stockGrades[sunny]);return;}
    if(weather>=1.f){ApplyGrade(output,stockGrades[overcast]);return;}
    alignas(16) BYTE aa[0xa0]{},bb[0xa0]{};
    auto endpoint=[&](BYTE* buffer,void* source,const Grade& grade){
        if(std::any_of(std::begin(grade.absolute),std::end(grade.absolute),[](bool v){return !v;})||
           std::any_of(std::begin(grade.scalarOverride),std::end(grade.scalarOverride),[](bool v){return !v;}))blend(buffer,0.f,source,source);
        ApplyGrade(buffer,grade);
    };
    endpoint(aa,a,stockGrades[sunny]);endpoint(bb,b,stockGrades[overcast]);
    for(size_t group=0;group<GradeCount;++group){
        auto offset=GradeOffsets[group];
        float x[3],y[3];memcpy(x,aa+offset,12);memcpy(y,bb+offset,12);
        for(int k=0;k<3;++k)x[k]+=(y[k]-x[k])*weather;
        memcpy(static_cast<BYTE*>(output)+offset,x,12);
    }
    for(size_t i=0;i<ScalarCount;++i){
        if(!stockGrades[sunny].scalarOverride[i]&&!stockGrades[overcast].scalarOverride[i])continue;
        const auto offset=ScalarOffsets[i];
        float x,y;memcpy(&x,aa+offset,4);memcpy(&y,bb+offset,4);
        x+=(y-x)*weather;
        memcpy(static_cast<BYTE*>(output)+offset,&x,4);
    }
}
void __fastcall NativeDayBlend(void* output,void*,float factor,void* a,void* b){StockBlend(output,factor,a,b,0,2);}
void __fastcall NativeDuskBlend(void* output,void*,float factor,void* a,void* b){StockBlend(output,factor,a,b,1,3);}
void* PhaseLighting(const Phase& phase,float weather,void* day,void* dusk,void* buffer) {
    if(!phase.custom)return phase.sunny==StockKeys[0]?day:dusk;
    if(IsBaseStock(phase.sunny)){
        void* base=phase.sunny==StockKeys[0]?day:dusk;
        finalBlend(buffer,0.f,base,base);
    }else{
        void* a=LoadExtra(phase.sunny);
        void* b=LoadExtra(phase.overcast);
        if(!a||!b){
            if(!IsBaseStock(phase.fallback))return nullptr;
            void* base=phase.fallback==StockKeys[0]?day:dusk;
            finalBlend(buffer,0.f,base,base);
        }else blend(buffer,weather,a,b);
    }
    ApplyGrade(buffer,phase.grade);
    return buffer;
}
void __fastcall NativeFinalBlend(void* output,void*,float stockFactor,void* day,void* dusk) {
    auto* timeOwner=static_cast<BYTE*>(output)-0x20;
    float gameTime=0.f,weather=0.f;
    memcpy(&gameTime,timeOwner+8,4);
    memcpy(&weather,timeOwner+0x160,4);
    if(IsFrontend()){
        finalBlend(output,stockFactor,day,dusk);
        return;
    }
    auto finish=[&](){ApplyMoonEnvironment(output,gameTime);CaptureFrontendEnvironment(output,gameTime,weather);};
    if(UpdateSunClock(gameTime,lastGameTime,clockValid)) {
        clockFrame=frameIndex;
        sunNight=IsNightClock(lastGameTime);
    }
    if(visualEnabled||sunEnabled||skySunEnabled||cfg.vehicleTimecycleMaterials)UpdateAppearance(gameTime,weather);
    if(!scheduleEnabled||!hasCustomPhases){finalBlend(output,stockFactor,day,dusk);finish();return;}
    auto transition=Evaluate(gameTime);
    if(!transition.from||!transition.to||!std::isfinite(weather)){
        finalBlend(output,stockFactor,day,dusk);
        finish();
        return;
    }
    weather=std::clamp(weather,0.f,1.f);
    alignas(16) unsigned char first[0xa0]{},second[0xa0]{};
    void* a=PhaseLighting(*transition.from,weather,day,dusk,first);
    void* b=PhaseLighting(*transition.to,weather,day,dusk,second);
    if(!a||!b){finalBlend(output,stockFactor,day,dusk);finish();return;}
    finalBlend(output,transition.factor,a,b);
    finish();
    static int lastFrom=-1,lastTo=-1;
    if(lastFrom!=transition.from->minute||lastTo!=transition.to->minute){
        lastFrom=transition.from->minute;lastTo=transition.to->minute;
        Log("NativeTOD: gameTime=%.5f phase %02d:%02d -> %02d:%02d blend=%.3f",gameTime,lastFrom/60,lastFrom%60,lastTo/60,lastTo%60,transition.factor);
    }
}
BYTE* UniqueBytes(BYTE* begin,size_t size,const BYTE* pattern,size_t length) {
    if(length>size)return nullptr; BYTE* found=nullptr;
    for(size_t i=0;i+length<=size;++i) if(begin[i]==pattern[0]&&!memcmp(begin+i,pattern,length)) { if(found)return nullptr;found=begin+i; }
    return found;
}
BYTE* CallTarget(BYTE* call) { if(*call!=0xE8)return nullptr; return reinterpret_cast<BYTE*>(reinterpret_cast<uintptr_t>(call+5)+static_cast<int32_t>(Read32(call+1))); }
bool InText(BYTE* p,BYTE* text,size_t size,size_t length) { auto a=reinterpret_cast<uintptr_t>(p),b=reinterpret_cast<uintptr_t>(text);return a>=b&&a-b<=size&&length<=size-(a-b); }
void ResolveFrontendFlow(BYTE* text,size_t size,BYTE* base,size_t imageSize){
    // Two independently observed state assignments must agree on the same writable global.
    const BYTE a[]{0x8b,0x0d,0xa8,0x1f,0x91,0x00,0xc7,0x05,0x90,0x5e,0x92,0x00,0x03,0,0,0,0xe8,0x5d,0x3a,0xe6,0xff,0xe8,0x18,0x04,0x08,0x00,0x84,0xc0};
    const BYTE b[]{0xa1,0x14,0x2c,0x9b,0x00,0x85,0xc0,0xc7,0x05,0x90,0x5e,0x92,0x00,0x06,0,0,0,0x74,0x18,0x6a,0x08};
    auto match=[&](const BYTE* p,size_t n,size_t operand)->BYTE*{
        BYTE* found=nullptr;
        for(size_t i=0;i+n<=size;++i) {
            if(text[i]!=p[0])continue;
            // Addresses and relative call displacements may vary between builds.
            bool same=true;
            for(size_t j=0;j<n;++j){
                if((j>=operand&&j<operand+4)||(p==a&&((j>=2&&j<6)||(j>=17&&j<21)||(j>=22&&j<26)))||(p==b&&j>=1&&j<5))continue;
                if(text[i+j]!=p[j]){same=false;break;}
            }
            if(same){if(found)return nullptr;found=text+i;}
        }
        return found;
    };
    BYTE* first=match(a,sizeof(a),8);BYTE* second=match(b,sizeof(b),9);
    if(!first||!second||Read32(first+8)!=Read32(second+9))return;
    const uintptr_t address=Read32(first+8),start=reinterpret_cast<uintptr_t>(base);
    if(address<start||imageSize<4||address-start>imageSize-4||(address&3))return;
    MEMORY_BASIC_INFORMATION mbi{};
    if(!VirtualQuery(reinterpret_cast<void*>(address),&mbi,sizeof(mbi))||mbi.State!=MEM_COMMIT||
       (mbi.Protect&(PAGE_GUARD|PAGE_NOACCESS))||!(mbi.Protect&(PAGE_READWRITE|PAGE_WRITECOPY)))return;
    frontendFlow=reinterpret_cast<const volatile uint32_t*>(address);
    Log("FrontendLighting: state adapter verified");
}
void Install(const std::wstring& rootPath) {
    if(attempted)return;attempted=true;
    scheduleEnabled=GetPrivateProfileIntW(L"Timecycle",L"Enabled",1,iniPath.c_str())!=0;
    stockPresetsEnabled=GetPrivateProfileIntW(L"LightingPresets",L"Enabled",0,iniPath.c_str())!=0;
    visualEnabled=GetPrivateProfileIntW(L"VisualLook",L"Enabled",0,iniPath.c_str())!=0;
    sunEnabled=GetPrivateProfileIntW(L"SunAppearance",L"Enabled",0,iniPath.c_str())!=0;
    skySunEnabled=GetPrivateProfileIntW(L"SkySun",L"Enabled",0,iniPath.c_str())!=0;
    if(!scheduleEnabled&&!stockPresetsEnabled&&!visualEnabled&&!sunEnabled&&!skySunEnabled&&!cfg.vehicleTimecycleMaterials&&!cfg.hideSunAtNight&&!cfg.moonEnabled)return;
    const wchar_t* sections[]{L"LightingPreset.Sunny",L"LightingPreset.DuskSunny",L"LightingPreset.Overcast",L"LightingPreset.DuskOvercast"};
    for(int i=0;i<4;++i)stockGrades[i]=ReadGrade(sections[i]);
    Discover(rootPath);
    bool available=BuildSchedule();
    if((!available||!scheduleEnabled)&&!stockPresetsEnabled&&!visualEnabled&&!sunEnabled&&!skySunEnabled&&!cfg.vehicleTimecycleMaterials&&!cfg.hideSunAtNight&&!cfg.moonEnabled){Log("NativeTOD: no active phases; native renderer unchanged");return;}
    BYTE* base=reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr)); if(!base)return;
    auto dos=reinterpret_cast<IMAGE_DOS_HEADER*>(base); if(dos->e_magic!=IMAGE_DOS_SIGNATURE)return;
    auto nt=reinterpret_cast<IMAGE_NT_HEADERS32*>(base+dos->e_lfanew); if(nt->Signature!=IMAGE_NT_SIGNATURE||nt->FileHeader.Machine!=IMAGE_FILE_MACHINE_I386)return;
    BYTE* text=nullptr;size_t size=0;auto section=IMAGE_FIRST_SECTION(nt);
    for(unsigned i=0;i<nt->FileHeader.NumberOfSections;++i) if(!memcmp(section[i].Name,".text",5)) {text=base+section[i].VirtualAddress;size=section[i].Misc.VirtualSize;break;}
    if(!text||!size)return;
    ResolveFrontendFlow(text,size,base,nt->OptionalHeader.SizeOfImage);
    const BYTE ctorPattern[]{0x8b,0x44,0x24,0x1c,0x8b,0x54,0x24,0x14,0x56,0x8b,0xf1,0x8b,0x4c,0x24,0x1c,0x50,0x51,0x52,0x68,0x82,0xd8,0x9e,0x39,0x89,0x74,0x24,0x14};
    const BYTE selectorPattern[]{0x55,0x8b,0xec,0x83,0xe4,0xf0,0x81,0xec,0x4c,0x01,0x00,0x00,0x56,0x8b,0xf1,0x8b,0x86,0x88,0x01,0x00,0x00,0x89,0x44,0x24};
    const BYTE blendPattern[]{0x53,0x8b,0x5c,0x24,0x0c,0x8b,0x43,0x08,0x55,0x83,0xc0,0x10,0x56,0x8b,0xf1,0x57,0x8b,0x7c,0x24,0x1c,0x8b,0x4f,0x08};
    BYTE* cp=UniqueBytes(text,size,ctorPattern,sizeof(ctorPattern));BYTE* selector=UniqueBytes(text,size,selectorPattern,sizeof(selectorPattern));BYTE* bp=UniqueBytes(text,size,blendPattern,sizeof(blendPattern));
    if(!cp||!selector||!bp||!InText(cp-0x16,text,size,0x40)||!InText(selector-0x17c,text,size,0x2b9)) { Log("NativeTOD: unsupported executable; lighting left stock");return; }
    BYTE* ctor=cp-0x16; BYTE* lookupAddress=CallTarget(cp+sizeof(ctorPattern));
    const BYTE lookupTail[]{0x56,0x8b,0x70,0x04,0x8b,0x44,0x24,0x08,0x83,0xc6,0x08};
    if(ctor[0]!=0x6a||ctor[1]!=0xff||!lookupAddress||!InText(lookupAddress,text,size,16)||lookupAddress[0]!=0xa1||memcmp(lookupAddress+5,lookupTail,sizeof(lookupTail))) { Log("NativeTOD: native constructor verification failed");return; }
    const BYTE timeRead[]{0xd9,0x46,0x08,0xd9,0x05};
    const BYTE finalCallPrefix[]{0x8b,0x96,0x64,0x01,0x00,0x00,0x8d,0x44,0x24,0x10,0x50,0x8d,0x8c,0x24,0xb4,0x00,0x00,0x00,0x51,0x8d,0x4e,0x20,0x52};
    const BYTE finalPattern[]{0x8b,0x44,0x24,0x08,0x8b,0x54,0x24,0x0c,0xd9,0x02,0xd8,0x20,0xd8,0x4c,0x24,0x04,0xd8,0x00,0xd9,0x19};
    BYTE* call=selector+0x118;
    BYTE* finalAddress=CallTarget(call);
    if(memcmp(selector-0x17c,timeRead,sizeof(timeRead))||
       CallTarget(selector+0xad)!=bp||CallTarget(selector+0xdb)!=bp||CallTarget(selector+0xfc)!=bp||
       memcmp(selector+0x101,finalCallPrefix,sizeof(finalCallPrefix))||
       !finalAddress||!InText(finalAddress,text,size,sizeof(finalPattern))||memcmp(finalAddress,finalPattern,sizeof(finalPattern))){
        Log("NativeTOD: native clock or lighting blend verification failed; stock retained");return;
    }
    lookup=reinterpret_cast<LookupFn>(lookupAddress);construct=reinterpret_cast<ConstructFn>(ctor);blend=reinterpret_cast<BlendFn>(bp);
    finalBlend=reinterpret_cast<FinalBlendFn>(finalAddress);
    DWORD protection=0;
    if(!VirtualProtect(selector,0x120,PAGE_EXECUTE_READWRITE,&protection)) { Log("NativeTOD: could not enable native blend adapter");return; }
    auto patch=[&](BYTE* at,uintptr_t fn){uint32_t relative=static_cast<uint32_t>(fn-reinterpret_cast<uintptr_t>(at+5));memcpy(at+1,&relative,4);};
    if(stockPresetsEnabled){
        patch(selector+0xad,reinterpret_cast<uintptr_t>(&NativeDuskBlend));
        patch(selector+0xdb,reinterpret_cast<uintptr_t>(&NativeDuskBlend));
        patch(selector+0xfc,reinterpret_cast<uintptr_t>(&NativeDayBlend));
    }
    patch(call,reinterpret_cast<uintptr_t>(&NativeFinalBlend));
    FlushInstructionCache(GetCurrentProcess(),selector,0x120);DWORD ignored=0;VirtualProtect(selector,0x120,protection,&ignored);
    installed=true;Log("NativeTOD: native game-time schedule ready (%zu phases); stock presets=%d",phases.size(),stockPresetsEnabled);
}
}
