float4 headlightPosition[8] : register(c35);
float4 headlightDirection[8] : register(c43);
float4 headlightColor[8] : register(c51);

float3 LimitHeadlight(float3 value)
{
    float peak=max(value.r,max(value.g,value.b));
#ifdef VEHICLE_RECEIVER
    return value*surfaceSettings.z/max(surfaceSettings.z+peak,0.000001);
#else
    return value/(1.0+peak/max(surfaceSettings.z,0.01));
#endif
}

float3 EvaluateHeadlight(float3 p,float3 n,float3 view,float4 origin,float4 direction,float4 color)
{
    float3 ray=p-origin.xyz;
    float d2=dot(ray,ray);
    float invDistance=rsqrt(max(d2,0.0001));
    float3 unitRay=ray*invDistance;
    float cone=saturate((dot(unitRay,direction.xyz)-direction.w)/max(0.001,1.0-direction.w));
#ifdef VEHICLE_RECEIVER
    // The X360 street pass shares this receiver shader. Its sentinel is
    // outside the valid cosine range of every real vehicle headlight.
    bool pointSource=direction.w < -1.5;
    if(pointSource)cone=1.0;
#endif
    float edge=saturate((origin.w-d2*invDistance)/max(origin.w*0.25,1.0));
    float attenuation=edge*edge/(1.0+d2/max(surfaceSettings.w*surfaceSettings.w,1.0));
#ifdef VEHICLE_RECEIVER
    float facing=saturate(-dot(n,unitRay));
    if(pointSource)facing=max(facing,0.12);
    float3 halfway=view-unitRay;
    halfway*=rsqrt(max(dot(halfway,halfway),1e-10));
    float specular=pow(saturate(dot(n,halfway)),vehicleSettings.z);
    facing*=vehicleSettings.x+specular*vehicleSettings.y;
#else
    float facing=max(abs(dot(n,unitRay)),0.20);
#endif
    return color.rgb*color.a*(cone*cone)*attenuation*facing;
}
