#include "common.hlsl"
[[vk::binding(0,1)]] RWStructuredBuffer<Particle> state : register(u0,space1);
[[vk::binding(1,1)]] RWStructuredBuffer<ResourceCell> resources : register(u1,space1);
[[vk::binding(2,1)]] RWStructuredBuffer<EcologyStats> stats : register(u2,space1);
[[vk::binding(0,2)]] cbuffer Sim : register(b0,space2) { SIM_UNIFORMS };
void recycle(Particle p,float amount) {
    InterlockedAdd(resources[resourceIndex(p.motion.xy)].recycled,uint(floor(max(0.0,amount)*4096)));
}
[numthreads(128,1,1)]
void main(uint3 tid : SV_DispatchThreadID) {
    if (tid.x>=counts.x) return;
    Particle p=state[tid.x];
    if (p.life.x<=0) return;
    if (p.life.y>1) {
        float lost=min(p.life.x,recycling.x*world.w);
        p.life.x-=lost;
        InterlockedAdd(resources[resourceIndex(p.motion.xy)].recycledFine,uint(floor(lost*lifecycle.w*16777216)));
    }
    if (p.life.y>=lifecycle.y || p.life.x<.25) {
        recycle(p,(p.life.x+p.polarity.z)*lifecycle.w);
        p.life.x=0;
        InterlockedAdd(stats[0].deaths,1);
    } else {
        if (reproduction.x>0) {
            p.organismState.x+=world.w;
            if (p.organism.w!=0) p.organismState.y=min(reproduction.z,p.organismState.y+world.w);
        }
        InterlockedAdd(stats[0].parents,1);
        InterlockedAdd(stats[0].lineages[p.tags.x],1);
    }
    state[tid.x]=p;
}
