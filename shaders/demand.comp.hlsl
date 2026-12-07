#include "common.hlsl"
[[vk::binding(0, 0)]] StructuredBuffer<Particle> particles : register(t0, space0);
[[vk::binding(0, 1)]] RWStructuredBuffer<ResourceCell> cells : register(u0, space1);
[[vk::binding(0, 2)]] cbuffer Sim : register(b0, space2) { SIM_UNIFORMS };
[numthreads(128,1,1)]
void main(uint3 tid : SV_DispatchThreadID) {
    if (tid.x>=counts.x) return;
    Particle p=particles[tid.x];
    if (p.life.x<=0) return;
    InterlockedAdd(cells[resourceIndex(p.motion.xy)].demand,energyDemand(p,energetics.x,world.w,behavior.w!=0,development.x!=0));
}
