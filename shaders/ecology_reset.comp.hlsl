#include "common.hlsl"
[[vk::binding(0,1)]] RWStructuredBuffer<Particle> output : register(u0,space1);
[[vk::binding(1,1)]] RWStructuredBuffer<EcologyStats> stats : register(u1,space1);
[[vk::binding(0,2)]] cbuffer Sim : register(b0,space2) { SIM_UNIFORMS };
[numthreads(128,1,1)]
void main(uint3 tid : SV_DispatchThreadID) {
    if (tid.x<counts.x) output[tid.x]=(Particle)0;
    if (tid.x==0) {
        stats[0].parents=0; stats[0].candidates=0; stats[0].emitted=0;
        stats[0].lineages=0;
    }
}
