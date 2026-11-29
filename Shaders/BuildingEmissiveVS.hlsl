float4 wvp[4] : register(c0);

struct Output {
    float4 position : POSITION;
    float2 uv : TEXCOORD0;
    float4 tint : COLOR0;
};

Output main(float4 pos : POSITION0, float2 uv : TEXCOORD0
#ifdef TEXTURED
    , float4 tint : COLOR0
#endif
) {
    Output o;
    pos.w=1;
    o.position=float4(dot(pos,wvp[0]),dot(pos,wvp[1]),dot(pos,wvp[2]),dot(pos,wvp[3]));
    o.uv=uv;
#ifdef TEXTURED
    o.tint=tint;
#else
    o.tint=1;
#endif
    return o;
}
