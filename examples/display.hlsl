// AC1's full-screen per-eye display pass, adapted to AC2's packed DX9 source.
Texture2D<float4> eye : register(t0);
struct Raster {float4 position:SV_Position;float2 uv:TEXCOORD0;};
Raster vertex(uint id : SV_VertexID) {
    float2 uv = float2((id << 1) & 2, id & 2);
    Raster v;v.position=float4(uv * float2(2,-2)+float2(-1,1),0,1);v.uv=uv;return v;
}
SamplerState linearClamp:register(s0);
float4 display(Raster v) : SV_Target {
    uint w,h;
    eye.GetDimensions(w,h);
    int2 p=min(int2(v.uv*float2(w,h)),int2(w,h)-1);
    int2 hi = int2(w,h)-1;
    float4 center=eye.SampleLevel(linearClamp,v.uv,0);
    float3 l = eye.Load(int3(max(p-int2(1,0),0),0)).rgb;
    float3 r = eye.Load(int3(min(p+int2(1,0),hi),0)).rgb;
    float3 t = eye.Load(int3(max(p-int2(0,1),0),0)).rgb;
    float3 b = eye.Load(int3(min(p+int2(0,1),hi),0)).rgb;
    float3 lo = min(center.rgb,min(min(l,r),min(t,b)));
    float3 high = max(center.rgb,max(max(l,r),max(t,b)));
    float3 color = clamp(center.rgb + .32*(center.rgb-(l+r+t+b)*.25),lo,high);
#ifdef ENCODE_BY_RTV
    color = lerp(color/12.92,pow(max((color+.055)/1.055,0),2.4),step(.04045,color));
#endif
    return float4(color,center.a);
}
