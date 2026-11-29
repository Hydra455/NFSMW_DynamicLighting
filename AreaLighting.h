#pragma once

struct AreaRule {
    std::wstring name;
    std::unordered_set<uint32_t> sections;
    bool allSections=false,hasBounds=false;
    unsigned kinds=0xfffffu;
    int priority=0;
    float lower[3]{-20000,-20000,-5000},upper[3]{20000,20000,5000};
    float rgb[3]{-1,-1,-1},radius=-1,intensity=-1,flareScale=-1,flareIntensity=-1;
    int enabled=-1,dynamic=-1,flare=-1,always=-1;
};
std::vector<AreaRule> areaRules;
std::vector<EditorLamp> areaStyles;
bool AreaDynamicEligible(const StreetLamp& p) {
    return p.areaIndex<0||(areaStyles[p.areaIndex].enabled&&areaStyles[p.areaIndex].dynamic&&areaStyles[p.areaIndex].color[3]>0.f);
}
std::wstring AreaPath() {return iniPath.substr(0,iniPath.find_last_of(L"\\/")+1)+L"MWDynamicLighting.Areas.ini";}
std::wstring AreaValue(const std::wstring& path,const std::wstring& section,const wchar_t* key) {
    wchar_t value[4096]{};GetPrivateProfileStringW(section.c_str(),key,L"",value,4096,path.c_str());return value;
}
std::wstring AreaTrim(std::wstring value) {
    auto first=value.find_first_not_of(L" \t\r\n");if(first==std::wstring::npos)return {};
    value=value.substr(first,value.find_last_not_of(L" \t\r\n")-first+1);
    for(auto& c:value)c=static_cast<wchar_t>(towlower(c));return value;
}
std::vector<std::wstring> AreaTokens(const std::wstring& value) {
    std::vector<std::wstring> out;size_t start=0;
    for(size_t i=0;i<=value.size();++i)if(i==value.size()||value[i]==L',') {auto token=AreaTrim(value.substr(start,i-start));if(!token.empty())out.push_back(token);start=i+1;}
    return out;
}
bool AreaNumber(const std::wstring& value,float& result) {
    auto text=AreaTrim(value);if(text.empty())return false;
    wchar_t* end=nullptr;float n=wcstof(text.c_str(),&end);
    if(end==text.c_str()||*end||!std::isfinite(n))return false;
    result=n;return true;
}
float AreaFloat(const std::wstring& path,const std::wstring& section,const wchar_t* key,float fallback,float lo,float hi) {
    float n;if(!AreaNumber(AreaValue(path,section,key),n))return fallback;return std::clamp(n,lo,hi);
}
int AreaFlag(const std::wstring& path,const std::wstring& section,const wchar_t* key,int fallback) {
    float n;if(!AreaNumber(AreaValue(path,section,key),n))return fallback;
    return n==0.f?0:n==1.f?1:fallback;
}
unsigned AreaKinds(const std::wstring& value) {
    if(AreaTrim(value).empty()||AreaTrim(value)==L"*")return 0xfffffu;
    const wchar_t* names[]{L"street",L"fixture",L"signal",L"tunnel_running",L"tunnel_long",L"tunnel_round",L"flood",L"gas",L"amber_beacon",L"flood_bulb",L"ceiling_bulb",L"facade",L"sign",L"hazard",L"neon",L"marquee",L"billboard_spot",L"emissive_spill",L"park_decor",L"window_spill"};
    unsigned mask=0;for(const auto& token:AreaTokens(value)) {
        if(token==L"tunnel")mask|=(1u<<3)|(1u<<4)|(1u<<5);
        else for(unsigned i=0;i<sizeof(names)/sizeof(names[0]);++i)if(token==names[i])mask|=1u<<i;
    }return mask;
}
EditorLamp BaseAreaStyle(const StreetLamp& lamp) {
    EditorLamp e{};
    const float* color=cfg.streetColor;e.radius=cfg.streetRadius;e.flareScale=1.f;
    if(lamp.kind==LampKind::Signal){color=cfg.signalColor;e.radius=cfg.signalRadius;e.enabled=cfg.signals;e.alwaysOn=true;e.flareScale=.45f;}
    else if(lamp.kind==LampKind::Fixture){color=cfg.fixtureColor;e.radius=cfg.fixtureRadius;e.enabled=cfg.fixtures;e.flareScale=.5f;}
    else if(const auto* profile=ProfileFor(lamp)){
        color=profile->color;e.radius=profile->radius;e.flareScale=profile->flareScale;e.alwaysOn=profile->alwaysOn;
        e.enabled=profile->enabled&&(lamp.kind==LampKind::AmberBeacon||cfg.fixtures);
    }
    memcpy(e.color,color,16);
    if((ColoredEmission(lamp.kind)||(lamp.kind==LampKind::Neon&&cfg.nativeNeonColors))&&lamp.nativeRGB){e.color[0]=((lamp.nativeRGB>>16)&255)/255.f;e.color[1]=((lamp.nativeRGB>>8)&255)/255.f;e.color[2]=(lamp.nativeRGB&255)/255.f;}
    e.flareIntensity=lamp.kind==LampKind::FloodBulb?1.f:std::clamp(color[3],0.f,1.f);return e;
}
void ApplyAreaRules() {
    areaStyles.clear();
    for(auto& p:streetLamps){
        p.areaIndex=-1;if(p.editorIndex>=0||p.iniIndex>=0)continue;
        EditorLamp style{};bool matched=false;uint32_t section=static_cast<uint32_t>(p.ownerKey>>32);
        for(const auto& rule:areaRules){
            if(!(rule.kinds&(1u<<static_cast<unsigned>(p.kind))))continue;
            if(!rule.allSections&&!rule.sections.empty()&&!rule.sections.count(section))continue;
            if(rule.hasBounds&&(p.x<rule.lower[0]||p.x>rule.upper[0]||p.y<rule.lower[1]||p.y>rule.upper[1]||p.z<rule.lower[2]||p.z>rule.upper[2]))continue;
            if(!matched){style=BaseAreaStyle(p);matched=true;}
            for(int k=0;k<3;++k)if(rule.rgb[k]>=0)style.color[k]=rule.rgb[k];
            if(rule.radius>=0)style.radius=rule.radius;
            if(rule.intensity>=0)style.color[3]=rule.intensity;
            if(rule.flareScale>=0)style.flareScale=rule.flareScale;
            if(rule.flareIntensity>=0)style.flareIntensity=rule.flareIntensity;
            if(rule.enabled>=0)style.enabled=rule.enabled!=0;
            if(rule.dynamic>=0)style.dynamic=rule.dynamic!=0;
            if(rule.flare>=0)style.flare=rule.flare!=0;
            if(rule.always>=0)style.alwaysOn=rule.always!=0;
        }
        if(matched){p.areaIndex=static_cast<int>(areaStyles.size());areaStyles.push_back(style);}
    }
}
void ReloadAreaRules() {
    const auto path=AreaPath();
    static FILETIME previousWrite{};
    static DWORD previousSize=0;
    static bool loaded=false,previousExists=false;
    WIN32_FILE_ATTRIBUTE_DATA attr{};
    bool exists=GetFileAttributesExW(path.c_str(),GetFileExInfoStandard,&attr)!=FALSE;
    if(loaded&&exists==previousExists&&(!exists||(CompareFileTime(&previousWrite,&attr.ftLastWriteTime)==0&&previousSize==attr.nFileSizeLow))){
        ApplyAreaRules();return;
    }
    std::vector<wchar_t> names(65536);
    const DWORD n=GetPrivateProfileSectionNamesW(names.data(),static_cast<DWORD>(names.size()),path.c_str());
    if(n>=names.size()-2){Log("Area lighting: INI section list too large; previous settings retained");return;}
    std::vector<AreaRule> rules;std::vector<EditorLamp> lights;
    const wchar_t* channels[]{L"Red",L"Green",L"Blue"};
    const wchar_t* lows[]{L"MinX",L"MinY",L"MinZ"},*highs[]{L"MaxX",L"MaxY",L"MaxZ"};
    for(const wchar_t* name=names.data();*name;name+=wcslen(name)+1){
        std::wstring section=name;auto lower=AreaTrim(section);
        if(lower.rfind(L"area.",0)==0&&AreaFlag(path,section,L"Override",0)==1){
            AreaRule r;r.name=section;r.priority=static_cast<int>(AreaFloat(path,section,L"Priority",0,-10000,10000));
            auto raw=AreaTrim(AreaValue(path,section,L"Sections"));r.allSections=raw==L"*";
            if(!raw.empty()&&!r.allSections){
                bool valid=true;for(const auto& token:AreaTokens(raw)){
                    wchar_t* end=nullptr;auto id=wcstoul(token.c_str(),&end,10);
                    if(end==token.c_str()||*end||id==0||id>65535){valid=false;break;}r.sections.insert(static_cast<uint32_t>(id));
                }
                if(!valid||r.sections.empty()){Log("Area lighting: invalid section selector %ls",section.c_str());continue;}
            }
            bool boundsValid=true;
            for(int k=0;k<3;++k){
                float f;auto lo=AreaTrim(AreaValue(path,section,lows[k])),hi=AreaTrim(AreaValue(path,section,highs[k]));
                if(!lo.empty()){if(AreaNumber(lo,f)){r.lower[k]=f;r.hasBounds=true;}else boundsValid=false;}
                if(!hi.empty()){if(AreaNumber(hi,f)){r.upper[k]=f;r.hasBounds=true;}else boundsValid=false;}
            }
            if(!boundsValid||(!r.allSections&&r.sections.empty()&&!r.hasBounds)||r.lower[0]>r.upper[0]||r.lower[1]>r.upper[1]||r.lower[2]>r.upper[2]){Log("Area lighting: missing or invalid bounds %ls",section.c_str());continue;}
            r.kinds=AreaKinds(AreaValue(path,section,L"Kinds"));if(!r.kinds)continue;
            for(int k=0;k<3;++k)r.rgb[k]=AreaFloat(path,section,channels[k],-1,0,1);
            r.radius=AreaFloat(path,section,L"Radius",-1,1,140);r.intensity=AreaFloat(path,section,L"Intensity",-1,0,20);
            r.flareScale=AreaFloat(path,section,L"FlareScale",-1,.05f,2);r.flareIntensity=AreaFloat(path,section,L"FlareIntensity",-1,0,1);
            r.enabled=AreaFlag(path,section,L"Enabled",-1);r.dynamic=AreaFlag(path,section,L"Dynamic",-1);
            r.flare=AreaFlag(path,section,L"Flare",-1);r.always=AreaFlag(path,section,L"AlwaysOn",-1);
            rules.push_back(std::move(r));
        }else if(lower.rfind(L"light.",0)==0&&AreaFlag(path,section,L"Enabled",0)==1&&lights.size()<8192){
            EditorLamp e{};const wchar_t* xyz[]{L"X",L"Y",L"Z"};bool valid=true;
            for(int k=0;k<3;++k)if(!AreaNumber(AreaValue(path,section,xyz[k]),e.position[k])||fabsf(e.position[k])>(k==2?5000.f:20000.f))valid=false;
            if(!valid){Log("Area lighting: invalid named light position %ls",section.c_str());continue;}
            for(int k=0;k<3;++k)e.color[k]=AreaFloat(path,section,channels[k],e.color[k],0,1);
            e.radius=AreaFloat(path,section,L"Radius",e.radius,1,140);e.color[3]=AreaFloat(path,section,L"Intensity",e.color[3],0,20);
            e.flareScale=AreaFloat(path,section,L"FlareScale",e.flareScale,.05f,2);e.flareIntensity=AreaFloat(path,section,L"FlareIntensity",e.flareIntensity,0,1);
            e.dynamic=AreaFlag(path,section,L"Dynamic",1)==1;e.flare=AreaFlag(path,section,L"Flare",1)==1;e.alwaysOn=AreaFlag(path,section,L"AlwaysOn",0)==1;
            lights.push_back(e);
        }
    }
    std::stable_sort(rules.begin(),rules.end(),[](const AreaRule& a,const AreaRule& b){return a.priority<b.priority;});
    areaRules.swap(rules);iniLamps.swap(lights);RefreshEditorLamps();
    loaded=true;previousExists=exists;previousWrite=attr.ftLastWriteTime;previousSize=attr.nFileSizeLow;
    if(cfg.diagnostics)Log("Area lighting: %zu enabled rules, %zu matched lamps, %zu custom INI lamps",areaRules.size(),areaStyles.size(),iniLamps.size());
}
