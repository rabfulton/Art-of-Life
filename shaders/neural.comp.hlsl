#include "common.hlsl"
[[vk::binding(0,0)]] StructuredBuffer<Particle> particles : register(t0,space0);
[[vk::binding(1,0)]] StructuredBuffer<Perception> perception : register(t1,space0);
[[vk::binding(2,0)]] StructuredBuffer<ResourceCell> resources : register(t2,space0);
[[vk::binding(3,0)]] StructuredBuffer<ControllerProgram> programs : register(t3,space0);
[[vk::binding(0,1)]] RWStructuredBuffer<NeuralProposal> proposals : register(u0,space1);
[[vk::binding(0,2)]] cbuffer Sim : register(b0,space2) { SIM_UNIFORMS };
#include "food.hlsl"
float activate(float x) { return x/(1+abs(x)); }
[numthreads(128,1,1)]
void main(uint3 tid:SV_DispatchThreadID) {
    uint id=tid.x; if (id>=counts.x) return;
    Particle p=particles[id];
    NeuralProposal proposal; proposal.memory=p.neuralMemory; proposal.actions=p.neuralActions; proposal.roles=p.neuralRoles;
    if (p.life.x<=0 || !controllerActive(p,controllerSettings)) { proposals[id]=proposal; return; }
    if (p.controllerMeta.y==0) {
        float3 food=sampleFood(p.motion.xy); float gradient=sqrt(dot(food.yz,food.yz)+.01);
        bool blind=(uint(controllerSettings.w)&1)!=0,noMemory=(uint(controllerSettings.w)&2)!=0;
        float inputs[16];
        inputs[0]=2*p.polarity.z-1; inputs[1]=blind ? 0 : 2*food.x-1;
        inputs[2]=blind ? 0 : dot(food.yz,p.polarity.xy)/gradient;
        inputs[3]=blind ? 0 : (food.z*p.polarity.x-food.y*p.polarity.y)/gradient;
        inputs[4]=2*p.state.z-1; inputs[5]=2*p.structureState.z/3-1;
        inputs[6]=2*min(1.0,p.structureState.y)-1;
        inputs[7]=2*p.state.x-1; inputs[8]=2*p.state.y-1; inputs[9]=clamp(p.energyFlux,-1.0,1.0);
        inputs[10]=clamp(dot(perception[id].geometry.zw,p.polarity.xy),-1.0,1.0); inputs[11]=p.life.x-1;
        for (uint m=0;m<4;++m) inputs[12+m]=noMemory ? 0 : p.neuralMemory[m];
        float hidden[12]; uint cursor=0;
        for (uint h=0;h<12;++h) {
            float sum=0; for (uint i=0;i<16;++i) sum+=programs[p.controllerMeta.x].weights[cursor++]*clamp(inputs[i],-1.0,1.0);
            hidden[h]=activate(sum+programs[p.controllerMeta.x].weights[cursor++]);
        }
        float outputs[12];
        for (uint o=0;o<12;++o) {
            float sum=0; for (uint j=0;j<12;++j) sum+=programs[p.controllerMeta.x].weights[cursor++]*hidden[j];
            outputs[o]=activate(sum+programs[p.controllerMeta.x].weights[cursor++]);
        }
        for (uint k=0;k<4;++k) {
            proposal.actions[k]=outputs[k]; proposal.roles[k]=outputs[4+k];
            proposal.memory[k]=noMemory ? 0 : .75*p.neuralMemory[k]+.25*outputs[8+k];
        }
    }
    if ((uint(controllerSettings.w)&4)!=0) { proposal.actions=float4(0,-1,-1,0); proposal.roles=float4(-1,0,0,0); }
    proposals[id]=proposal;
}
