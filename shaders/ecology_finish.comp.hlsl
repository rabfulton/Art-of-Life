#include "common.hlsl"
[[vk::binding(0,1)]] RWStructuredBuffer<EcologyStats> stats : register(u0,space1);
[[vk::binding(0,2)]] cbuffer Sim : register(b0,space2) { SIM_UNIFORMS };
[numthreads(128,1,1)]
void main(uint3 tid : SV_DispatchThreadID) {
    if (tid.x!=0) return;
    uint born=min(stats[0].candidates,counts.x-stats[0].parents);
    stats[0].alive=stats[0].parents+born;
    stats[0].births+=born; stats[0].tick+=1;
}
