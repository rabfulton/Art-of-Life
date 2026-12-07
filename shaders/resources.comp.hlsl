#include "common.hlsl"
[[vk::binding(0, 1)]] RWStructuredBuffer<ResourceCell> cells : register(u0, space1);
[[vk::binding(0, 2)]] cbuffer Sim : register(b0, space2) { SIM_UNIFORMS };
[numthreads(128,1,1)]
void main(uint3 tid : SV_DispatchThreadID) {
    if (tid.x>=2560) return;
    ResourceCell c=cells[tid.x];
    c.detritus+=c.recycled/4096.0+c.recycledFine/16777216.0;
    c.recycled=0; c.recycledFine=0;
    float mineral=min(c.detritus,min(feeding.z-c.fuel,recycling.y*world.w));
    c.detritus-=mineral; c.fuel+=mineral;
    float added=min(feeding.z-c.fuel,feeding.x*world.w*c.supply);
    c.fuel+=added; c.injected+=added;
    c.demand=0; c.allocation=0;
    cells[tid.x]=c;
}
