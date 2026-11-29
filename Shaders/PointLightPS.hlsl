float4 lightPosRadius[16] : register(c0);
float4 lightColorIntensity[16] : register(c16);
float4 surfaceSettings : register(c34);
float4 extraPosRadius[16] : register(c76);
float4 extraColorIntensity[16] : register(c92);
float4 exposureSettings : register(c75);
float4 moonDirectionStrength : register(c59);
float4 moonColor : register(c60);
float4 cameraPosition : register(c32);
#ifdef TEXTURED
sampler2D diffuseTexture : register(s0);
#endif
void AccumulateLight(float3 p,float3 n,float3 view,float wet,float4 source,float4 color,inout float3 sum,inout float3 spec) {
    if(color.a<=0)return;
    float3 delta=source.xyz-p;
    float d2=dot(delta,delta);
    if(d2>=source.w*source.w)return;
    float inv=rsqrt(max(d2,1e-10));
    float3 l=delta*inv;
    float att=saturate(1-sqrt(d2)/max(source.w,.01));
    float3 energy=color.rgb*color.a*att*att;
    sum+=energy*abs(dot(n,l));
#if defined(TEXTURED) && !defined(COMPACT_LIGHTS) && !defined(DISABLE_SURFACE_HIGHLIGHTS)
    [branch] if(wet>.001) {
        float3 up=n*(n.z<0?-1:1);
        float3 h=l+view;h*=rsqrt(max(dot(h,h),1e-10));
        spec+=energy*pow(saturate(dot(up,h)),exposureSettings.z)*saturate(dot(up,l));
    }
#endif
}
float4 main(float3 p : TEXCOORD0
#ifdef TEXTURED
    , float2 uv : TEXCOORD1
#endif
) : COLOR0 {
    float3 n = cross(ddx(p),ddy(p));
    n *= rsqrt(max(dot(n,n),1e-10));
    float3 sum=0,spec=0,view=0;
    if(moonDirectionStrength.w>0) {
        float3 facing=n;
        if(dot(facing,cameraPosition.xyz-p)<0)facing=-facing;
        float incidence=saturate(dot(facing,moonDirectionStrength.xyz));
        sum+=moonColor.rgb*moonDirectionStrength.w*(.12+.88*incidence);
    }
    float wet=0;
#if defined(TEXTURED) && !defined(COMPACT_LIGHTS) && !defined(DISABLE_SURFACE_HIGHLIGHTS)
    wet=exposureSettings.y*smoothstep(.72,.95,abs(n.z));
    if(wet>.001){view=cameraPosition.xyz-p;view*=rsqrt(max(dot(view,view),1e-10));}
#endif
#ifdef COMPACT_LIGHTS
    [unroll] for (int i=0;i<8;++i) {
#else
    [loop] for (int i=0;i<16;++i) {
        if(i>=surfaceSettings.x)break;
#endif
        AccumulateLight(p,n,view,wet,lightPosRadius[i],lightColorIntensity[i],sum,spec);
    }
#ifndef COMPACT_LIGHTS
    [loop] for(int j=0;j<16;++j) {
        if(j+16>=surfaceSettings.x)break;
        AccumulateLight(p,n,view,wet,extraPosRadius[j],extraColorIntensity[j],sum,spec);
    }
#endif
#ifdef TEXTURED
    float4 albedo=tex2D(diffuseTexture,uv);
    sum*=albedo.rgb*surfaceSettings.y;
#if !defined(COMPACT_LIGHTS) && !defined(DISABLE_SURFACE_HIGHLIGHTS)
    sum+=spec*wet;
#endif
#else
    sum*=surfaceSettings.y;
#endif
    float peak=max(sum.r,max(sum.g,sum.b));
    float cap=max(.1,exposureSettings.x),knee=cap*.45;
    if(peak>knee)sum*=(knee+(cap-knee)*(peak-knee)/(cap-knee+peak-knee))/peak;
#ifdef TEXTURED
    return float4(sum,albedo.a);
#else
    return float4(sum,0);
#endif
}
