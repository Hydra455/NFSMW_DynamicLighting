float4 main(float2 uv : TEXCOORD0, float4 color : COLOR0) : COLOR0
{
    float2 p = uv * 2.0 - 1.0;
    float r2 = dot(p, p);
    float edge = saturate(1.0 - r2);
    float halo = edge * edge * 0.45;
    float core = exp2(-r2 * 10.0) * edge;
    float3 coreColor = lerp(color.rgb, float3(1.0, 1.0, 1.0), 0.25);
    return float4((color.rgb * halo + coreColor * core) * (color.a * 4.0), 0.0);
}
