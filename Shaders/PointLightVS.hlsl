float4 wvp[4] : register(c0);
float4 world[4] : register(c4);
float4 replayDepth : register(c8);
struct Output {
    float4 position : POSITION;
    float3 worldPos : TEXCOORD0;
#ifdef TEXTURED
    float2 uv : TEXCOORD1;
#endif
};
Output main(float4 pos : POSITION0
#ifdef TEXTURED
    , float2 uv : TEXCOORD0
#endif
) {
    Output o;
    pos.w = 1;
    o.position = float4(dot(pos,wvp[0]),dot(pos,wvp[1]),dot(pos,wvp[2]),dot(pos,wvp[3]));
    o.position.z -= max(o.position.w,0.0)*replayDepth.x;
    o.worldPos = float3(dot(pos,world[0]),dot(pos,world[1]),dot(pos,world[2]));
#ifdef TEXTURED
    o.uv=uv;
#endif
    return o;
}
