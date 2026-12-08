#include "common.hlsl"
[[vk::binding(0,0)]] StructuredBuffer<Particle> state : register(t0,space0);
[[vk::binding(0,1)]] RWStructuredBuffer<Particle> output : register(u0,space1);
[[vk::binding(1,1)]] RWStructuredBuffer<EcologyStats> stats : register(u1,space1);
[[vk::binding(0,2)]] cbuffer Sim : register(b0,space2) { SIM_UNIFORMS };
[numthreads(128,1,1)]
void main(uint3 tid : SV_DispatchThreadID) {
    if (tid.x>=counts.x) return;
    Particle p=state[tid.x];
    if (p.life.x<=0) return;
    uint index; InterlockedAdd(stats[0].emitted,1,index);
    bool bud=reproduction.x>0 && reproduction.y>0 && lifecycle.x>0 && p.organism.w!=0 && p.organism.x!=0xffffffff &&
        p.organismState.x>=reproduction.z && p.organismState.y>=reproduction.z && p.life.x>=1.8 && p.polarity.z>=.85 && p.polarity.w>=.8;
    if (stats[0].nextId<0xffffffff-counts.x && (bud || (p.life.x>=1.8 && p.polarity.z>=.18 && (structural.w<0 || bondDegree(p)<3)))) {
        uint ticket; InterlockedAdd(stats[0].candidates,1,ticket);
        if (ticket<counts.x-stats[0].parents) {
            Particle child=p;
            uint id; InterlockedAdd(stats[0].nextId,1,id);
            child.tags.y=id; child.parentId=p.tags.y; child.generation=p.generation+1;
            child.controllerMeta.y=0; child.controllerWork.x=0;
            child.feedingStats.xy=0; child.energyFlux=0;
            uint h=hash(id^p.genome^(stats[0].tick*0x9e3779b9));
            if ((reproduction.x<=0 || bud) && (h&65535)/65536.0<lifecycle.z) {
                uint shift=((h>>16)&3)*8;
                bool regulatory=(h&(1u<<18))!=0;
                uint genome=regulatory ? child.regulatoryGenome : child.genome;
                int old=(genome>>shift)&255;
                uint next=uint(clamp(old+((h&0x80000000)!=0 ? 12 : -12),0,255));
                genome=(genome&~(255u<<shift))|(next<<shift);
                if (regulatory) child.regulatoryGenome=genome; else child.genome=genome;
                if (child.genome!=p.genome || child.regulatoryGenome!=p.regulatoryGenome) InterlockedAdd(stats[0].mutations,1);
            }
            p.life.x*=.5; child.life.x=p.life.x;
            p.polarity.z=(p.polarity.z-(bud ? reproduction.w : .04))*.5; child.polarity.z=p.polarity.z;
            float2 offset=.9*sqrt(p.life.x)*p.polarity.xy;
            child.organism.w=0;
            if (bud) {
                float a=growthHeading(p,false); float2 d=4*float2(cos(a),sin(a));
                Particle newborn=(Particle)0;
                newborn.motion=float4(p.motion.xy+d,p.motion.zw);
                newborn.tags=child.tags; newborn.genome=child.genome; newborn.regulatoryGenome=child.regulatoryGenome;
                newborn.state=float4(.25,.15,.5,0); newborn.polarity=float4(cos(a),sin(a),child.polarity.z,1);
                newborn.life=float2(child.life.x,0); newborn.parentId=p.tags.y; newborn.generation=p.generation+1;
                newborn.allocation=1.0/3;
                newborn.controllerMeta=uint2(p.controllerMeta.x,0);
                newborn.organism=uint4(child.tags.y,p.organism.x,p.organism.z+1,1);
                for (uint b=0;b<8;++b) newborn.bonds[b]=0xffffffff;
                p.motion.xy-=d; p.organismState.y=0; child=newborn;
                InterlockedAdd(stats[0].propagules,1);
            }
            else if (structural.w>=0) attachDaughter(p,child,controllerActive(p,controllerSettings));
            else { child.motion.xy=p.motion.xy+offset; p.motion.xy-=offset; }
            child.motion.xy-=floor(child.motion.xy/world.xy)*world.xy;
            p.motion.xy-=floor(p.motion.xy/world.xy)*world.xy;
            child.motion.xy=float2(child.motion.x>=world.x ? 0 : max(0.0,child.motion.x),child.motion.y>=world.y ? 0 : max(0.0,child.motion.y));
            p.motion.xy=float2(p.motion.x>=world.x ? 0 : max(0.0,p.motion.x),p.motion.y>=world.y ? 0 : max(0.0,p.motion.y));
            child.life.y=0; p.life.y=0;
            output[stats[0].parents+ticket]=child;
            InterlockedAdd(stats[0].lineages[child.tags.x],1);
        } else InterlockedAdd(stats[0].capacityHits,1);
    }
    output[index]=p;
}
