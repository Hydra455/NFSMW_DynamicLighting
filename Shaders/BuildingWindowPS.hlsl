sampler2D nightTexture : register(s0);
float4 emission : register(c0);

float4 main(float2 uv : TEXCOORD1) : COLOR0 {
    float4 artwork = tex2D(nightTexture, uv);
    return float4(saturate(artwork.rgb * emission.rgb), artwork.a * saturate(emission.a));
}
