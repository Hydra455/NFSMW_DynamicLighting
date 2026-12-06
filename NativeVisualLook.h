#pragma once
#include "X360Composite.h"

namespace NativeVisualLook {
enum Field { BlackBloom, ColourBloom, BloomTint, Desaturation, Brightness, Vignette, LegacyBlack0, LegacyBlack1, LegacyDesat0, LegacyDesat1, Count };
struct Layout { int reg[Count]{-1,-1,-1,-1,-1,-1,-1,-1,-1,-1}; bool active=false,x360=false; };
std::unordered_map<IDirect3DPixelShader9*,Layout> layouts;
std::unordered_map<IDirect3DPixelShader9*,IDirect3DPixelShader9*> x360Programs;
IDirect3DPixelShader9* selected=nullptr;
Layout current;
Layout Inspect(IDirect3DPixelShader9* shader) {
    Layout result;
    UINT bytes=0;
    if(FAILED(shader->GetFunction(nullptr,&bytes))||bytes<8||bytes>262144||bytes%4)return result;
    std::vector<DWORD> code(bytes/4);
    if(FAILED(shader->GetFunction(code.data(),&bytes)))return result;
    if(x360Active){
        const auto id=X360Composite::Identify(code.data(),code.size());
        if(id==X360Composite::HDR||id==X360Composite::Combined){
            result.active=result.x360=true;
            const bool hdr=id==X360Composite::HDR;
            result.reg[Brightness]=hdr?1:10;result.reg[Vignette]=hdr?2:1;
            result.reg[Desaturation]=hdr?3:2;result.reg[ColourBloom]=hdr?6:4;
            return result;
        }
    }
    const char* names[]{ "BlackBloomIntensity","ColourBloomIntensity","ColourBloomTint","Desaturation","VisualEffectBrightness","VisualEffectVignette","BlackBloomIntensity_0","BlackBloomIntensity_1","Desaturation_0","Desaturation_1" };
    int x360Bloom=-1,x360Brightness=-1,x360Saturation=-1,x360Vignette=-1;
    unsigned curve=0;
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
            if(nameOff>=length||!memchr(table+nameOff,0,length-nameOff)||U16(entry+4)!=2||U16(entry+8)!=1||U16(entry+6)>31)continue;
            const char* name=reinterpret_cast<const char*>(table+nameOff);
            for(int k=0;k<Count;++k)if(!_stricmp(name,names[k]))result.reg[k]=U16(entry+6);
            if(x360Active){
                for(unsigned c=0;c<4;++c){char key[]="Coeffs0";key[6]=static_cast<char>('0'+c);if(!_stricmp(name,key))curve|=1u<<c;}
                uint32_t type=U32(entry+12);
                if(type>length||length-type<16||U16(table+type)!=0||U16(table+type+2)!=3||
                   U16(table+type+4)!=1||U16(table+type+6)!=1||U16(table+type+8)!=1)continue;
                const int reg=U16(entry+6);
                if(!_stricmp(name,"g_fBloomScale"))x360Bloom=reg;
                else if(!_stricmp(name,"VisualEffectBrightness")||!_stricmp(name,"CombinedBrightness"))x360Brightness=reg;
                else if(!_stricmp(name,"Desaturation"))x360Saturation=reg;
                else if(!_stricmp(name,"VisualEffectVignette"))x360Vignette=reg;
            }
        }
        break;
    }
    result.active=(result.reg[ColourBloom]>=0&&result.reg[BloomTint]>=0)||
                  (result.reg[LegacyBlack0]>=0&&result.reg[LegacyBlack1]>=0&&result.reg[LegacyDesat0]>=0&&result.reg[LegacyDesat1]>=0);
    if(x360Active&&curve==15&&x360Bloom>=0&&x360Brightness>=0&&x360Saturation>=0&&x360Vignette>=0){
        result=Layout{};result.active=result.x360=true;
        result.reg[ColourBloom]=x360Bloom;result.reg[Brightness]=x360Brightness;
        result.reg[Desaturation]=x360Saturation;result.reg[Vignette]=x360Vignette;
    }
    if(result.active)Log("VisualLook: recognized native composite brightness=c%d desaturation=c%d blackBloom=c%d colourBloom=c%d tint=c%d vignette=c%d",result.reg[Brightness],result.reg[Desaturation],result.reg[BlackBloom],result.reg[ColourBloom],result.reg[BloomTint],result.reg[Vignette]);
    return result;
}
void Select(IDirect3DPixelShader9* shader) {
    selected=shader;current=Layout{};
    if(!shader||!NativeTOD::visualEnabled)return;
    auto it=layouts.find(shader);
    if(it==layouts.end()){
        shader->AddRef();
        it=layouts.emplace(shader,Inspect(shader)).first;
    }
    current=it->second;
}
void Clear() {
    selected=nullptr;current=Layout{};
    for(auto& entry:x360Programs)if(entry.second)entry.second->Release();
    x360Programs.clear();
    for(auto& entry:layouts)entry.first->Release();
    layouts.clear();
}
IDirect3DPixelShader9* X360Program(IDirect3DDevice9* d,IDirect3DPixelShader9* source){
    auto it=x360Programs.find(source);if(it!=x360Programs.end())return it->second;
    IDirect3DPixelShader9* shader=nullptr;UINT bytes=0;
    if(SUCCEEDED(source->GetFunction(nullptr,&bytes))&&bytes>=8&&bytes<=262144&&bytes%4==0){
        std::vector<DWORD> code(bytes/4),extended;
        if(SUCCEEDED(source->GetFunction(code.data(),&bytes))&&bytes/4==code.size()&&X360Composite::Extend(code.data(),code.size(),extended))
            d->CreatePixelShader(extended.data(),&shader);
    }
    x360Programs.emplace(source,shader);return shader;
}
template<class Call> HRESULT Draw(IDirect3DDevice9* d,Call&& call) {
    const bool frontend=NativeTOD::IsFrontend();
    if(!current.active||!NativeTOD::visualEnabled||
        (frontend?!NativeTOD::frontendAppearanceValid:!NativeTOD::AppearanceReady()))return call();
    IDirect3DPixelShader9* actual=nullptr;
    if(FAILED(d->GetPixelShader(&actual))||!actual)return call();
    bool same=actual==selected;actual->Release();
    if(!same)return call();
    const auto& grade=frontend?NativeTOD::frontendAppearance:NativeTOD::appearance;
    const float* profile=grade.visual;
    const float absolute=grade.visualAbsolute;
    const auto treatment=[&](float native,int i){return native*grade.visualMultiply[i]+grade.visualTarget[i];};
    float saved[Count][4]{};
    bool changed[Count]{};
    for(int k=0;k<Count;++k){
        int reg=current.reg[k];
        if(absolute==0.f&&(k==BlackBloom||k==LegacyBlack0||k==LegacyBlack1)&&profile[2]==1.f)continue;
        if(absolute==0.f&&(k==Desaturation||k==LegacyDesat0||k==LegacyDesat1)&&profile[1]==1.f)continue;
        if(reg<0||FAILED(d->GetPixelShaderConstantF(reg,saved[k],1)))continue;
        float value[4];memcpy(value,saved[k],sizeof(value));
        if(!std::all_of(value,value+4,[](float v){return std::isfinite(v);}))continue;
        if(k==BlackBloom){
            value[0]=std::clamp(treatment(value[0],2),0.f,1.f);
            value[1]=value[2]=1.f-value[0];
        }else if(k==ColourBloom)value[0]=treatment(value[0],3);
        else if(k==BloomTint)for(int c=0;c<3;++c)value[c]=treatment(value[c],4+c);
        else if(k==Desaturation&&current.x360)value[0]=std::clamp(treatment(value[0],1),0.f,1.f);
        else if(k==Desaturation){
            value[1]=std::clamp(treatment(value[1],1),0.f,1.f);
            value[0]=1.f-value[1];
        }else if(k==Brightness)value[0]*=profile[0];
        else if(k==Vignette)value[0]*=profile[7];
        else if(k==LegacyBlack0||k==LegacyBlack1||k==LegacyDesat0||k==LegacyDesat1){
            for(int c=0;c<3;++c){
                if(k==LegacyBlack0)value[c]=std::clamp(treatment(value[c],2),0.f,1.f);
                else if(k==LegacyBlack1)value[c]=1.f-std::clamp(treatment(1.f-value[c],2),0.f,1.f);
                else if(k==LegacyDesat0)value[c]=1.f-std::clamp(treatment(1.f-value[c],1),0.f,1.f);
                else value[c]=std::clamp(treatment(value[c],1),0.f,1.f);
            }
        }
        if(memcmp(value,saved[k],sizeof(value)))changed[k]=SUCCEEDED(d->SetPixelShaderConstantF(reg,value,1));
    }
    float savedTint[4]{};
    bool tintApplied=false;
    if(current.x360&&x360Active){
        const float night=NativeTOD::MoonFactor();
        if(night>.001f){
            auto* shader=X360Program(d,selected);
            float tint[4]{1.f+(x360NightTint[0]-1.f)*night,1.f+(x360NightTint[1]-1.f)*night,1.f+(x360NightTint[2]-1.f)*night,1.f};
            if(shader&&SUCCEEDED(d->GetPixelShaderConstantF(31,savedTint,1))&&SUCCEEDED(d->SetPixelShaderConstantF(31,tint,1))){
                tintApplied=SUCCEEDED(d->SetPixelShader(shader));
                if(!tintApplied)d->SetPixelShaderConstantF(31,savedTint,1);
            }
        }
    }
    HRESULT hr=call();
    if(tintApplied){d->SetPixelShader(selected);d->SetPixelShaderConstantF(31,savedTint,1);}
    if(SUCCEEDED(hr)&&std::any_of(changed,changed+Count,[](bool v){return v;})){
        ++visualLookDraws;
        static bool reportedAbsolute=false;
        if(!reportedAbsolute&&absolute>=.99f&&current.reg[ColourBloom]>=0){
            reportedAbsolute=true;
            Log("VisualLook: absolute native treatment active saturation=%.3f blackBloom=%.3f colourBloom=%.3f tint=%.3f,%.3f,%.3f",profile[1],profile[2],profile[3],profile[4],profile[5],profile[6]);
        }
    }
    for(int k=0;k<Count;++k)if(changed[k])d->SetPixelShaderConstantF(current.reg[k],saved[k],1);
    return hr;
}
}
