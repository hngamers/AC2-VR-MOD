// AC1's full-screen per-eye display pass, adapted to AC2's packed DX9 source.
Texture2D<float4> eye : register(t0);
struct Raster {float4 position:SV_Position;float2 uv:TEXCOORD0;};
Raster vertex(uint id : SV_VertexID) {
    float2 uv = float2((id << 1) & 2, id & 2);
    Raster v;v.position=float4(uv * float2(2,-2)+float2(-1,1),0,1);v.uv=uv;return v;
}
SamplerState linearClamp:register(s0);
cbuffer RoomView : register(b0) {
    float4 eyeOffset, orientation, bounds, heading;
};
float3 roomLocal(float3 a) {
    return float3(heading.x*a.x-heading.y*a.z,a.y,heading.y*a.x+heading.x*a.z);
}
float3 animus(float3 p,float3 ray) {
    // Project the ivory grid onto a room surrounding the tracked origin.
    float3 extent=float3(4.8,3.2,4.8);
    float3 origin=p+float3(0,-1.55,0);
    float3 dist=(extent-sign(ray)*origin)/max(abs(ray),.00001);
    float t=min(dist.x,min(dist.y,dist.z));
    float3 at=origin+ray*t;
    float2 uv=(dist.y<=min(dist.x,dist.z)?at.xz:(dist.x<dist.z?at.zy:at.xy))*1.25;
    float2 grid=abs(frac(uv+.5)-.5)/max(fwidth(uv),.001);
    float glow=exp2(-min(grid.x,grid.y)*.45);
    return lerp(float3(.53,.51,.48),float3(.89,.88,.84),saturate(.62+ray.y*.31))+.15*glow;
}
float4 display(Raster v) : SV_Target {
    // Zero-world-draw frames only. Preserve the original menu artwork
    // on a fixed plane and compute the room independently for each eye.
    if(eyeOffset.w>.5){
        float3 d=float3(lerp(bounds.x,bounds.y,v.uv.x),lerp(bounds.z,bounds.w,v.uv.y),-1);
        float3 ray=roomLocal(d+2*cross(orientation.xyz,cross(orientation.xyz,d)+orientation.w*d));
        float3 p=roomLocal(eyeOffset.xyz);
        float3 background=animus(p,ray);
        float t=(p.z+1.65)/max(-ray.z,.0001);
        float2 uv=(p.xy+ray.xy*t)/float2(2.46,-1.38375)+.5;
        float3 col=background;
        if(ray.z<0 && t>0 && all(uv>=0) && all(uv<=1))
            col=eye.SampleLevel(linearClamp,uv,0).rgb;
#ifdef ENCODE_BY_RTV
        col=lerp(col/12.92,pow(max((col+.055)/1.055,0),2.4),step(.04045,col));
#endif
        return float4(col,1);
    }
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
    float3 color = clamp(center.rgb + heading.z*(center.rgb-(l+r+t+b)*.25),lo,high);
#ifdef ENCODE_BY_RTV
    color = lerp(color/12.92,pow(max((color+.055)/1.055,0),2.4),step(.04045,color));
#endif
    return float4(color,center.a);
}
