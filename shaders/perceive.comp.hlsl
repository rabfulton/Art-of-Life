#include "common.hlsl"
[[vk::binding(0, 0)]] StructuredBuffer<Particle> particles : register(t0, space0);
[[vk::binding(1, 0)]] StructuredBuffer<uint> heads : register(t1, space0);
[[vk::binding(2, 0)]] StructuredBuffer<uint> links : register(t2, space0);
[[vk::binding(0, 1)]] RWStructuredBuffer<Perception> output : register(u0, space1);
[[vk::binding(0, 2)]] cbuffer Sim : register(b0, space2) { SIM_UNIFORMS };
[numthreads(128, 1, 1)]
void main(uint3 tid : SV_DispatchThreadID) {
    uint id=tid.x;
    if (id>=counts.x) return;
    Particle p=particles[id];
    if (p.life.x<=0) { output[id]=(Perception)0; return; }
    Perception s=(Perception)0;
    float mass=behavior.w!=0 ? p.life.x : 1;
    s.chemical=float4(1,p.state.x,p.state.y,1)*mass;
    s.geometry=float4(0,0,p.polarity.xy*mass);
    float nearWeight=mass;
    int2 cell=min(int2(p.motion.xy/world.xy*counts.yz),int2(counts.yz)-1);
    for (int y=-1;y<=1;++y) for (int x=-1;x<=1;++x) {
        int2 c=(cell+int2(x,y)+int2(counts.yz))%int2(counts.yz);
        uint j=heads[c.x+c.y*counts.y];
        while (j!=0xffffffff) {
            if (j!=id) {
                Particle q=particles[j];
                float2 delta=periodicDelta(q.motion.xy-p.motion.xy,world.xy);
                float dist=length(delta), r=dist/world.z;
                if (r<1) {
                    float m=behavior.w!=0 ? q.life.x : 1;
                    float w=(1-r)*(1-r)*m, near=max(0.0,1-r/.45);
                    float wn=near*near*m;
                    s.chemical+=float4(w,wn*q.state.x,w*q.state.y,w);
                    if (development.y>0) s.transport.x+=transportWeight(p,q,world.z,development.x!=0);
                    nearWeight+=wn;
                    if (dist>1e-4) s.geometry.xy-=delta/dist*w;
                    s.geometry.zw+=w*q.polarity.xy;
                }
            }
            j=links[j];
        }
    }
    s.chemical.y/=nearWeight;
    s.chemical.z/=s.chemical.w;
    s.geometry.zw/=s.chemical.w;
    output[id]=s;
}
