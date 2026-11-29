sampler2D sourceTexture : register(s0);
float4 emission : register(c0);

float4 main(float2 uv : TEXCOORD0, float4 tint : COLOR0) : COLOR0 {
    float4 artwork=tex2D(sourceTexture,uv);
    float3 rgb=artwork.rgb;
    float alpha=artwork.a*saturate(emission.y);
    if(emission.z > 5.5) {
        // Concession atlas: illuminate only the sign fascia, not the shutters or brick.
        float2 t=frac(uv);
        alpha*=1-smoothstep(.225,.25,t.y);
    } else if(emission.z > 3.5) {
        float2 t=frac(uv);
        if(emission.z<4.5) {
            float strip=1-smoothstep(.015,.04,min(abs(t.x-.43),abs(t.x-.70)));
            alpha*=strip*(1-smoothstep(.20,.44,abs(frac(t.y*8)-.5)));
            rgb=lerp(float3(1,.20,.32),float3(.12,.78,1),step(.56,t.x));
        } else {
            float strip=1-smoothstep(.014,.04,min(abs(t.y-.12),abs(t.y-.87)));
            alpha*=strip*(1-smoothstep(.20,.44,abs(frac(t.x*8)-.5)));
            rgb=lerp(float3(.14,.78,1),float3(1,.53,.14),step(.5,t.y));
        }
    } else if(emission.z > 0.5 && emission.z < 1.5) {
        rgb*=tint.rgb;
    } else if(emission.z > 1.5 && emission.z < 2.5) {
        float peak=max(rgb.r,max(rgb.g,rgb.b));
        alpha*=smoothstep(0.25,0.7,peak);
    }
    return float4(saturate(rgb*emission.x),alpha);
}
