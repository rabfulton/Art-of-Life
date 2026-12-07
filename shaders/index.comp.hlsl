#include "common.hlsl"
[[vk::binding(0, 0)]] StructuredBuffer<Particle> particles : register(t0, space0);
[[vk::binding(0, 1)]] RWStructuredBuffer<uint> heads : register(u0, space1);
[[vk::binding(1, 1)]] RWStructuredBuffer<uint> links : register(u1, space1);
[[vk::binding(2, 1)]] RWStructuredBuffer<SocialCell> social : register(u2, space1);
[[vk::binding(3, 1)]] RWStructuredBuffer<uint2> idMap : register(u3, space1);
[[vk::binding(0, 2)]] cbuffer Sim : register(b0, space2) { SIM_UNIFORMS };
[numthreads(128, 1, 1)]
void main(uint3 tid : SV_DispatchThreadID) {
    uint id = tid.x;
    if (id >= counts.x) return;
    if (particles[id].life.x<=0) return;
    uint2 cell = min(uint2(particles[id].motion.xy / world.xy * counts.yz), counts.yz - 1);
    uint previous;
    InterlockedExchange(heads[cell.x + cell.y * counts.y], id, previous);
    links[id] = previous;
    if (structural.w>=0) {
        uint mask=uint(structural.w),slot=hash(particles[id].tags.y)&mask;
        for (uint probe=0;probe<=mask;++probe) {
            uint prior;
            InterlockedCompareExchange(idMap[slot].x,0xffffffff,particles[id].tags.y,prior);
            if (prior==0xffffffff) { idMap[slot].y=id; break; }
            slot=(slot+1)&mask;
        }
    }
    if (development.w>0) {
        Particle p=particles[id];
        uint2 c=min(uint2(p.motion.xy/16),uint2(63,39));
        uint key=(c.x+c.y*64)*4+p.tags.x;
        uint weight=uint(max(1.0,floor(p.life.x*16+.5)));
        uint2 moment=uint2((p.motion.xy-float2(c)*16)*32)*weight;
        InterlockedAdd(social[key].weight,weight);
        InterlockedAdd(social[key].momentX,moment.x); InterlockedAdd(social[key].momentY,moment.y);
        InterlockedAdd(social[key].count,1);
    }
}
