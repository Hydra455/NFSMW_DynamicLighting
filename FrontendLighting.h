#pragma once

namespace FrontendLighting {
float environment[3][3]{};
bool environmentValid=false;
const float reference[3][3]{{.87f,.83f,.72f},{.30f,.34f,.40f},{.36f,.35f,.32f}};

float Channel(const NativeTOD::Grade& grade,size_t group,int channel){
    return (grade.absolute[group]?grade.rgb[group][channel]:reference[group][channel])*grade.tint[group][channel]*grade.gain[group];
}
float PhaseChannel(const NativeTOD::Phase& phase,float weather,size_t group,int channel){
    if(phase.custom)return Channel(phase.grade,group,channel);
    const bool day=phase.sunny==NativeTOD::StockKeys[0];
    const float a=Channel(NativeTOD::stockGrades[day?0:1],group,channel);
    const float b=Channel(NativeTOD::stockGrades[day?2:3],group,channel);
    return a+(b-a)*weather;
}
void Tick(){
    using namespace NativeTOD;
    if(!IsFrontend()){
        frontendWeight=0.f;frontendTickTime=0;frontendTickFrame=UINT_MAX;frontendAppearanceValid=false;
        environmentValid=false;return;
    }
    if(frontendTickFrame==frameIndex)return;
    frontendTickFrame=frameIndex;
    const ULONGLONG now=GetTickCount64();
    const float dt=frontendTickTime?std::min(.100f,float(now-frontendTickTime)/1000.f):0.f;
    frontendTickTime=now;
    frontendWeight=FrontendMath::Advance(frontendWeight,dt,cfg.frontendFade);
    const float time=frontendClockValid?frontendTime:cfg.frontendStartHour/24.f;
    const float weather=frontendClockValid?frontendWeather:0.f;
    Grade grade;
    frontendAppearanceValid=installed&&EvaluateAppearance(time,weather,grade);
    if(!frontendAppearanceValid){environmentValid=false;return;}
    frontendAppearance=MixAppearance(Grade{},grade,frontendWeight);
    frontendAppearance.vehicleMaterial=BlendVehicleMaterial(cfg.vehicleMaterial,grade.vehicleMaterial,frontendWeight);
    if(frontendRGBValid&&frontendClockValid){
        memcpy(environment,frontendRGB,sizeof(environment));
    }else{
        const auto t=Evaluate(time);
        if(!t.from||!t.to){environmentValid=false;return;}
        for(size_t group=0;group<3;++group)for(int c=0;c<3;++c){
            const float a=PhaseChannel(*t.from,weather,group,c),b=PhaseChannel(*t.to,weather,group,c);
            environment[group][c]=a+(b-a)*t.factor;
        }
        if(cfg.moonEnabled&&cfg.moonNativeEnvironment){
            float restore[3];const float night=cfg.forceNight?1.f:MoonMath::NightFactor(time);
            MoonMath::AddEnvironmental(environment[0],cfg.moonRGB,cfg.moonNativeDiffuse,night,restore);
            MoonMath::AddEnvironmental(environment[1],cfg.moonRGB,cfg.moonAmbient,night,restore);
        }
    }
    environmentValid=FrontendMath::ValidRGB(environment[0])&&FrontendMath::ValidRGB(environment[1])&&FrontendMath::ValidRGB(environment[2]);
}
template<class Call> HRESULT Draw(IDirect3DDevice9* d,Call&& call){
    using namespace NativeTOD;
    if(!IsFrontend()||!environmentValid||frontendWeight<=0.f||IsSmallTarget())return call();
    const ShaderInfo shader=GetShader(d);
    if(shader.wvp.reg<0)return call();
    const bool car=carHashes.count(shader.hash)!=0;
    if(!car&&!worldHashes.count(shader.hash))return call();
    int regs[5]{car?shader.carMin:shader.ambient,car?shader.carRange:shader.diffuse,
        car?shader.carSpecMin:-1,car?shader.carSpecRange:-1,car?shader.carPower:-1};
    float saved[5][4]{};bool changed[5]{};
    const auto material=frontendAppearance.vehicleMaterial;
    for(int i=0;i<5;++i){
        if(regs[i]<0||FAILED(d->GetVertexShaderConstantF(regs[i],saved[i],1)))continue;
        bool duplicate=false;for(int j=0;j<i;++j)if(regs[i]==regs[j])duplicate=true;
        if(duplicate)continue;
        float value[4];memcpy(value,saved[i],sizeof(value));
        if(i==4){
            if(!cfg.vehicleTimecycleMaterials||!std::isfinite(value[0])||value[0]<1.f||value[0]>128.f)continue;
            value[0]+=(material.power-value[0])*cfg.frontendStrength;
        }else{
            if(!FrontendMath::ValidRGB(value))continue;
            const int group=i==0?1:i==1?0:2;
            float materialScale=1.f;
            if(car&&cfg.vehicleTimecycleMaterials){
                const float baseline=i>=2?cfg.vehicleMaterial.specular:cfg.vehicleMaterial.diffuse;
                const float target=i>=2?material.specular:material.diffuse;
                if(baseline>.001f)materialScale=std::clamp(target/baseline,.5f,1.5f);
            }
            for(int c=0;c<3;++c){
                const float gain=FrontendMath::Gain(environment[group][c],reference[group][c],cfg.frontendStrength,frontendWeight);
                value[c]*=gain*(1.f+(materialScale-1.f)*cfg.frontendStrength);
            }
        }
        if(memcmp(value,saved[i],sizeof(value)))changed[i]=SUCCEEDED(d->SetVertexShaderConstantF(regs[i],value,1));
    }
    HRESULT result=call();
    for(int i=0;i<5;++i)if(changed[i])d->SetVertexShaderConstantF(regs[i],saved[i],1);
    return result;
}
}
