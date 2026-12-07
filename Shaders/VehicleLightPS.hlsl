float4 lightPosRadius[16] : register(c0);
float4 lightColorIntensity[16] : register(c16);
float4 cameraPosition : register(c32);
float4 vehicleSettings : register(c33);
float4 surfaceSettings : register(c34);
float4 extraPosRadius[16] : register(c76);
float4 extraColorIntensity[16] : register(c92);
float4 exposureSettings : register(c75);
float4 moonDirectionStrength : register(c59);
float4 moonColor : register(c60);
#ifdef TEXTURED
sampler2D diffuseTexture : register(s0);
#endif

float3 Unit(float3 v) { return v * rsqrt(max(dot(v,v),1e-10)); }

float4 main(float3 p : TEXCOORD0
#ifdef TEXTURED
    , float2 uv : TEXCOORD1
#endif
) : COLOR0 {
    float3 view=Unit(cameraPosition.xyz-p);
    float3 n=Unit(cross(ddx(p),ddy(p)));
    if(dot(n,view)<0) n=-n;
    float3 sum=0;
    if(moonDirectionStrength.w>0) {
        float ndl=saturate(dot(n,moonDirectionStrength.xyz));
        float gloss=pow(saturate(dot(n,Unit(moonDirectionStrength.xyz+view))),vehicleSettings.z)*ndl;
        sum+=moonColor.rgb*moonDirectionStrength.w*((.12+.88*ndl)*vehicleSettings.x+gloss*vehicleSettings.y*.35);
    }
#ifdef COMPACT_LIGHTS
    [unroll] for(int i=0;i<8;++i) {
#else
    [loop] for(int i=0;i<16;++i) {
        if(i>=surfaceSettings.x)break;
#endif
        if(lightColorIntensity[i].a>0) {
            float3 delta=lightPosRadius[i].xyz-p;
            float d2=dot(delta,delta);
            if(d2>=lightPosRadius[i].w*lightPosRadius[i].w)continue;
            float att=saturate(1.0-sqrt(d2)/lightPosRadius[i].w);
            float3 l=delta*rsqrt(max(d2,1e-10));
            float ndl=saturate(dot(n,l));
            float glossy=pow(saturate(dot(n,Unit(l+view))),vehicleSettings.z)*ndl;
            float response=lerp(att*att,att,exposureSettings.w);
            sum+=lightColorIntensity[i].rgb*lightColorIntensity[i].a*response*((ndl+exposureSettings.w*.08)*vehicleSettings.x+glossy*vehicleSettings.y);
        }
    }
#ifndef COMPACT_LIGHTS
    [loop] for(int j=0;j<16;++j) {
        if(j+16>=surfaceSettings.x)break;
        float4 light=extraColorIntensity[j];
        if(light.a>0) {
            float3 delta=extraPosRadius[j].xyz-p;
            float d2=dot(delta,delta);
            if(d2>=extraPosRadius[j].w*extraPosRadius[j].w)continue;
            float att=saturate(1.0-sqrt(d2)/extraPosRadius[j].w);
            float3 l=delta*rsqrt(max(d2,1e-10));
            float ndl=saturate(dot(n,l));
            float glossy=pow(saturate(dot(n,Unit(l+view))),vehicleSettings.z)*ndl;
            float response=lerp(att*att,att,exposureSettings.w);
            sum+=light.rgb*light.a*response*((ndl+exposureSettings.w*.08)*vehicleSettings.x+glossy*vehicleSettings.y);
        }
    }
#endif
#ifdef TEXTURED
    float4 albedo=tex2D(diffuseTexture,uv);
    sum*=lerp(albedo.rgb,max(albedo.rgb,.22),exposureSettings.w)*surfaceSettings.y;
#else
    sum*=surfaceSettings.y;
#endif
    float peak=max(sum.r,max(sum.g,sum.b));
    float cap=max(0.000001,exposureSettings.x),knee=cap*.45;
    if(peak>knee)sum*=(knee+(cap-knee)*(peak-knee)/(cap-knee+peak-knee))/peak;
    sum*=step(0.000001,exposureSettings.x);
#ifdef TEXTURED
    return float4(sum,albedo.a);
#else
    return float4(sum,0);
#endif
}
