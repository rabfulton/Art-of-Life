#include "common.hlsl"
[[vk::binding(0,0)]] StructuredBuffer<Particle> particles : register(t0,space0);
[[vk::binding(1,0)]] StructuredBuffer<uint> heads : register(t1,space0);
[[vk::binding(2,0)]] StructuredBuffer<uint> links : register(t2,space0);
[[vk::binding(3,0)]] StructuredBuffer<Perception> perception : register(t3,space0);
[[vk::binding(0,1)]] RWStructuredBuffer<Particle> output : register(u0,space1);
[[vk::binding(0,2)]] cbuffer Sim : register(b0,space2) { SIM_UNIFORMS };
[numthreads(128,1,1)]
void main(uint3 tid : SV_DispatchThreadID) {
    uint id=tid.x;
    if (id>=counts.x) return;
    Particle p=particles[id];
    if (p.life.x<=0) { output[id]=p; return; }
    float flux=0;
    int2 cell=min(int2(p.motion.xy/world.xy*counts.yz),int2(counts.yz)-1);
    for (int y=-1;y<=1;++y) for (int x=-1;x<=1;++x) {
        int2 c=(cell+int2(x,y)+int2(counts.yz))%int2(counts.yz);
        uint j=heads[c.x+c.y*counts.y];
        while (j!=0xffffffff) {
            if (j!=id) {
                Particle q=particles[j];
                float weight=transportWeight(p,q,world.z,development.x!=0,reproduction.x>0);
                float degree=max(1.0,max(perception[id].transport.x,perception[j].transport.x));
                flux+=development.y*weight/degree*(q.polarity.z-p.polarity.z);
            }
            j=links[j];
        }
    }
    // Symmetric pair weights cancel globally. Degree normalization makes this
    // a convex combination of old reserves: no atomics, clipping or overflow.
    p.polarity.z+=world.w*flux; p.energyFlux=flux;
    output[id]=p;
}
