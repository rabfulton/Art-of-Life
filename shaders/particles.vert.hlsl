#include "common.hlsl"
[[vk::binding(0, 0)]] StructuredBuffer<Particle> particles : register(t0, space0);
[[vk::binding(0, 1)]] cbuffer Camera : register(b0, space1) {
    float4 view; // centre XY, visible width/height
    float4 settings; // sprite radius, mode, unused, unused
};
struct Out {
    float4 position : SV_Position;
    float2 local : TEXCOORD0;
    nointerpolation float4 material : TEXCOORD1;
    nointerpolation float mode : TEXCOORD2;
};
Out main(uint vertex : SV_VertexID, uint instance : SV_InstanceID) {
    const float2 corners[6] = {
        float2(-1,-1), float2(1,-1), float2(1,1),
        float2(-1,-1), float2(1,1), float2(-1,1)
    };
    // Nine periodic images make the reconstruction continuous at world seams.
    Particle p = particles[instance / 9];
    if (p.life.x<=0) {
        Out empty=(Out)0; empty.position=float4(-3,-3,0,1); return empty;
    }
    uint image = instance % 9;
    float2 offset = float2(int(image % 3) - 1, int(image / 3) - 1) * float2(1024, 640);
    Out o;
    float2 corner = corners[vertex];
    float2 clip = (p.motion.xy + offset + corner * settings.x * sqrt(p.life.x) - view.xy) / (view.zw * 0.5);
    o.position = float4(clip.x, -clip.y, 0, 1);
    o.local = corner;
    o.mode=settings.y;
    o.material=0;
    o.material[p.tags.x]=1;
    if (settings.z>.5 && settings.z<1.5) {
        float a=p.state.x, i=p.state.y, m=p.state.z;
        o.material=float4(m,(1-m)*a*.35,(1-m)*(1-.35*a),i*.08);
        o.material/=max(dot(o.material,float4(1,1,1,1)),.0001);
    }
    if (settings.y>2.5 && settings.y<3.5) o.material=float4(p.state.xyz,1);
    if (settings.y>3.5 && settings.y<4.5) o.material=float4(p.polarity.zw,0,1);
    if (settings.y>5.5) o.material=float4(p.allocation,supportEffort(p),1);
    return o;
}
