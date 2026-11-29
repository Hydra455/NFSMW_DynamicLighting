float4 cameraPosition : register(c32);
float4 vehicleSettings : register(c33);
float4 surfaceSettings : register(c34);
#include "HeadlightCommon.hlsl"
#ifdef TEXTURED
sampler2D diffuseTexture : register(s0);
#endif

float4 main(float3 p : TEXCOORD0
#ifdef TEXTURED
    , float2 uv : TEXCOORD1
#endif
) : COLOR0 {
    float3 n=cross(ddx(p),ddy(p));
    n*=rsqrt(max(dot(n,n),1e-10));
#ifdef VEHICLE_RECEIVER
    float3 view=cameraPosition.xyz-p;
    view*=rsqrt(max(dot(view,view),1e-10));
    if(dot(n,view)<0) n=-n;
#else
    float3 view=0;
#endif
    float3 sum=0;
    [unroll] for(int h=0;h<8;++h) {
        if(h<vehicleSettings.w)
            sum+=EvaluateHeadlight(p,n,view,headlightPosition[h],headlightDirection[h],headlightColor[h]);
    }
#ifdef TEXTURED
    float4 albedo=tex2D(diffuseTexture,uv);
#ifdef VEHICLE_RECEIVER
    sum*=albedo.rgb;
#else
    sum*=albedo.rgb;
#endif
    return float4(LimitHeadlight(sum*surfaceSettings.y),albedo.a);
#else
    return float4(LimitHeadlight(sum*surfaceSettings.y),0);
#endif
}
