#pragma once

namespace NativeVisualLook {
enum Field { BlackBloom, ColourBloom, BloomTint, Desaturation, Brightness, Vignette, LegacyBlack0, LegacyBlack1, LegacyDesat0, LegacyDesat1, Count };
struct Layout { int reg[Count]{-1,-1,-1,-1,-1,-1,-1,-1,-1,-1}; bool active=false; };
std::unordered_map<IDirect3DPixelShader9*,Layout> layouts;
IDirect3DPixelShader9* selected=nullptr;
Layout current;
Layout Inspect(IDirect3DPixelShader9* shader) {
    Layout result;
    UINT bytes=0;
    if(FAILED(shader->GetFunction(nullptr,&bytes))||bytes<8||bytes>262144||bytes%4)return result;
    std::vector<DWORD> code(bytes/4);
    if(FAILED(shader->GetFunction(code.data(),&bytes)))return result;
    const char* names[]{ "BlackBloomIntensity","ColourBloomIntensity","ColourBloomTint","Desaturation","VisualEffectBrightness","VisualEffectVignette","BlackBloomIntensity_0","BlackBloomIntensity_1","Desaturation_0","Desaturation_1" };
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
            for(int k=0;k<Count;++k)if(!_stricmp(reinterpret_cast<const char*>(table+nameOff),names[k]))result.reg[k]=U16(entry+6);
        }
        break;
    }
    result.active=(result.reg[ColourBloom]>=0&&result.reg[BloomTint]>=0)||
                  (result.reg[LegacyBlack0]>=0&&result.reg[LegacyBlack1]>=0&&result.reg[LegacyDesat0]>=0&&result.reg[LegacyDesat1]>=0);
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
    for(auto& entry:layouts)entry.first->Release();
    layouts.clear();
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
    HRESULT hr=call();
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
