#include "common.hlsl"
[[vk::binding(0, 1)]] RWStructuredBuffer<ResourceCell> cells : register(u0, space1);
[[vk::binding(0, 2)]] cbuffer Sim : register(b0, space2) { SIM_UNIFORMS };
[numthreads(128,1,1)]
void main(uint3 tid : SV_DispatchThreadID) {
    if (tid.x>=2560) return;
    ResourceCell c=cells[tid.x];
    float demand=c.demand/65536.0;
    float food=habitat.x!=0 ? c.plants : c.fuel;
    float taken=min(max(0.0,food-(habitat.x!=0 ? feeding.w : 0)),demand);
    c.allocation=demand>0 ? paidFraction(taken,demand) : 0;
    if (habitat.x!=0) c.plants=max(0.0,c.plants-taken); else c.fuel=max(0.0,c.fuel-taken);
    c.grazed+=taken;
    cells[tid.x]=c;
}
