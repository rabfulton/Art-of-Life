#include "common.hlsl"
[[vk::binding(0, 0)]] StructuredBuffer<Particle> particles : register(t0, space0);
[[vk::binding(0, 1)]] RWStructuredBuffer<uint> heads : register(u0, space1);
[[vk::binding(1, 1)]] RWStructuredBuffer<uint> links : register(u1, space1);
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
}
