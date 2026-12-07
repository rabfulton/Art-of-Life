#include "common.hlsl"
[[vk::binding(0, 1)]] RWStructuredBuffer<uint> heads : register(u0, space1);
[[vk::binding(1, 1)]] RWStructuredBuffer<SocialCell> social : register(u1, space1);
[[vk::binding(0, 2)]] cbuffer Sim : register(b0, space2) { SIM_UNIFORMS };
[numthreads(128, 1, 1)]
void main(uint3 tid : SV_DispatchThreadID) {
    if (tid.x < counts.y * counts.z) heads[tid.x] = 0xffffffff;
    if (development.w>0 && tid.x<10240) social[tid.x]=(SocialCell)0;
}
