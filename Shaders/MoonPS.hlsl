sampler2D moonTexture : register(s0);
float4 moonTint : register(c0);
float4 strengths : register(c1);
float4 main(float2 uv : TEXCOORD0) : COLOR0 {
    float2 p=(uv*2-1)*3;
    float r=length(p);
    float4 tex=tex2D(moonTexture,p*.5+.5);
    float edge=1-smoothstep(.97,1.01,r);
    float halo=exp2(-r*r*2.2)*(1-smoothstep(2.5,3,r));
    float3 rgb=moonTint.rgb*(tex.rgb*tex.a*edge*strengths.x+halo*strengths.y);
    return float4(rgb*moonTint.a,0);
}
