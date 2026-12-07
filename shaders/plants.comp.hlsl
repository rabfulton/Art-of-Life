#include "common.hlsl"
[[vk::binding(0,0)]] StructuredBuffer<ResourceCell> before : register(t0,space0);
[[vk::binding(0,1)]] RWStructuredBuffer<ResourceCell> output : register(u0,space1);
[[vk::binding(0,2)]] cbuffer Sim : register(b0,space2) { SIM_UNIFORMS };
float plantAt(int2 p) {
    p=(p+int2(64,40))%int2(64,40);
    return before[p.x+p.y*64].plants;
}
[numthreads(128,1,1)]
void main(uint3 tid : SV_DispatchThreadID) {
    if (tid.x>=2560) return;
    ResourceCell c=before[tid.x];
    int2 p=int2(tid.x%64,tid.x/64);
    float neighbors=plantAt(p+int2(1,0))+plantAt(p-int2(1,0))+plantAt(p+int2(0,1))+plantAt(p-int2(0,1));
    c.plants+=habitat.z*world.w*(neighbors-4*c.plants);
    float growth=min(c.fuel,min(8-c.plants,habitat.y*world.w*c.supply*c.plants*(1-c.plants/8)));
    c.plants+=growth; c.fuel-=growth; c.produced+=growth;
    output[tid.x]=c;
}
