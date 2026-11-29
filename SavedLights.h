#pragma once

namespace SavedLights {
bool loadedOnce=false;

std::wstring FilePath() {return shaderFolder+L"EditorLights.csv";}

bool Valid(const EditorLamp& e) {
    for(int i=0;i<3;++i)if(!std::isfinite(e.position[i])||fabsf(e.position[i])>(i==2?5000.f:20000.f)||!std::isfinite(e.original[i])||!std::isfinite(e.color[i])||e.color[i]<0||e.color[i]>1)return false;
    return std::isfinite(e.color[3])&&e.color[3]>=0&&e.color[3]<=20&&std::isfinite(e.radius)&&e.radius>=1&&e.radius<=140&&
        std::isfinite(e.flareScale)&&e.flareScale>=.05f&&e.flareScale<=2&&std::isfinite(e.flareIntensity)&&e.flareIntensity>=0&&e.flareIntensity<=1&&e.source>=-1;
}
void Load() {
    FILE* f=nullptr;auto path=FilePath();
    if(_wfopen_s(&f,path.c_str(),L"r")||!f) {Log("SavedLights: no saved EditorLights.csv found");return;}
    std::vector<EditorLamp> loaded;char line[512];unsigned rejected=0;
    std::unordered_set<int> overrides;
    while(fgets(line,sizeof(line),f)) {
        if(!strncmp(line,"Source,",7))continue;
        EditorLamp e{};int enabled=0,dynamic=0,flare=0,always=0;
        if(sscanf_s(line,"%d,%f,%f,%f,%f,%f,%f,%f,%f,%f,%f,%f,%f,%f,%d,%d,%d,%d,%63[^\r\n]",
            &e.source,&e.original[0],&e.original[1],&e.original[2],&e.position[0],&e.position[1],&e.position[2],
            &e.color[0],&e.color[1],&e.color[2],&e.color[3],&e.radius,&e.flareScale,&e.flareIntensity,&enabled,&dynamic,&flare,&always,e.name,static_cast<unsigned>(sizeof(e.name)))!=19||
            !Valid(e)||loaded.size()>=8192||(e.source>=0&&!overrides.insert(e.source).second)) {++rejected;continue;}
        e.enabled=enabled!=0;e.dynamic=dynamic!=0;e.flare=flare!=0;e.alwaysOn=always!=0;loaded.push_back(e);
    }
    bool readError=ferror(f)!=0;fclose(f);
    if(readError||rejected) {Log("SavedLights: rejected %u invalid rows; current edits retained",rejected);return;}
    editorLamps.swap(loaded);RefreshEditorLamps();
    Log("SavedLights: loaded %zu saved lights",editorLamps.size());
}
void LoadOnce() {if(!loadedOnce){loadedOnce=true;Load();}}
}
