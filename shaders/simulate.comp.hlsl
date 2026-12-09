#include "common.hlsl"
[[vk::binding(0, 0)]] StructuredBuffer<Particle> particles : register(t0, space0);
[[vk::binding(1, 0)]] StructuredBuffer<uint> heads : register(t1, space0);
[[vk::binding(2, 0)]] StructuredBuffer<uint> links : register(t2, space0);
[[vk::binding(3, 0)]] StructuredBuffer<Perception> perception : register(t3, space0);
[[vk::binding(4, 0)]] StructuredBuffer<ResourceCell> resources : register(t4, space0);
[[vk::binding(5, 0)]] StructuredBuffer<uint2> idMap : register(t5, space0);
[[vk::binding(6, 0)]] StructuredBuffer<NeuralProposal> proposals : register(t6, space0);
[[vk::binding(0, 1)]] RWStructuredBuffer<Particle> output : register(u0, space1);
[[vk::binding(0, 2)]] cbuffer Sim : register(b0, space2) { SIM_UNIFORMS };
#include "structure.hlsl"
#include "food.hlsl"
[numthreads(128, 1, 1)]
void main(uint3 tid : SV_DispatchThreadID) {
    uint id = tid.x;
    if (id >= counts.x) return;
    Particle p = particles[id];
    if (p.life.x<=0) { output[id]=p; return; }
    bool ecology=behavior.w!=0;
    bool differentiated=development.x!=0;
    if (development.y<=0) p.energyFlux=0;
    float movementEffort=differentiated ? .15+2.55*p.allocation.y : 1;
    float4 gp=traits(p.genome);
    int2 cell = min(int2(p.motion.xy / world.xy * counts.yz), int2(counts.yz) - 1);
    float2 force = 0;
    for (int y = -1; y <= 1; ++y) {
        for (int x = -1; x <= 1; ++x) {
            int2 c = (cell + int2(x, y) + int2(counts.yz)) % int2(counts.yz);
            uint j = heads[c.x + c.y * counts.y];
            while (j != 0xffffffff) {
                if (j != id) {
                    Particle q = particles[j];
                    float2 d = periodicDelta(q.motion.xy - p.motion.xy, world.xy);
                    float d2 = dot(d, d);
                    if (d2 >= 1e-8 && d2 < world.z * world.z) {
                        float dist = sqrt(d2);
                        float r = dist / world.z;
                        float beta=.22*(habitat.x!=0 ? sqrt((p.life.x+q.life.x)*.5) : 1);
                        float active=feeding.y!=0 ? (p.polarity.w+q.polarity.w)*.5 : 1;
                        float a=(p.state.x+q.state.x)*.5;
                        float scale=1-behavior.x*(p.tension+q.tension)*.5;
                        float rest=min(1.0,r/scale);
                        float f = rest < beta ? dynamics.w * (rest / beta - 1.0)
                            : interaction[p.tags.x][q.tags.x] * (1.0 - abs(2.0 * rest - 1.0 - beta) / (1.0 - beta));
                        float4 gq=traits(q.genome);
                        if (ecology && rest>=beta) {
                            float difference=dot(abs(gp-gq),float4(.25,.25,.25,.25));
                            float compatibility=smoothstep(.18,.45,difference);
                            f*=((.55+.65*(gp.w+gq.w))*(1-compatibility)-.5*compatibility);
                            if (differentiated && f>0) f*=.65+.525*(supportEffort(p)+supportEffort(q));
                        }
                        if (counts.w!=0) {
                            float w=(1-r)*(1-r);
                            float target=mechanics.x/(scale*scale);
                            float pressure=max(0.0,perception[id].chemical.x/target-1)
                                +max(0.0,perception[j].chemical.x/target-1);
                            float m=(p.state.z+q.state.z)*.5;
                            f*=.65+.45*a+.25*m;
                            f-=mechanics.y*pressure*w;
                            float cp=dot(d/dist,p.polarity.xy), cq=dot(d/dist,q.polarity.xy);
                            float anisotropy=structural.w>=0 ? 0 : ecology ? .05+.475*(gp.x+gq.x) : mechanics.z;
                            f-=active*anisotropy*w*(cp*cp+cq*cq-1);
                        }
                        force += d / dist * f*(ecology ? q.life.x : 1);
                    }
                }
                j = links[j];
            }
        }
    }
    if (structural.w>=0) applyStructure(p,force);
    // Keep social temporaries outside the neighbor traversal's live ranges.
    // Earlier placement reproduced device loss on NVIDIA 615.71.09 in long runs.
    float2 socialForce=0;
    if (development.w>0) socialForce=development.w*(.5+.5*gp.y)*movementEffort*perception[id].transport.yz;
    bool controlled=controllerActive(p,controllerSettings);
    NeuralProposal neural=(NeuralProposal)0;
    if (controlled) { neural=proposals[id]; p.neuralActions=neural.actions; p.neuralRoles=neural.roles; }
    float motor=controlled ? .75*(1+p.neuralActions.y) : 1;
    float work=1;
    p.feedingStats=0;
    if (feeding.y!=0) {
        float uptake=energyDemand(p,energetics.x,world.w,ecology,differentiated)/65536.0*resources[resourceIndex(p.motion.xy)].allocation;
        p.feedingStats.x=uptake/world.w;
        float available=min(1.0,p.polarity.z+uptake);
        float maintenance=energetics.y*world.w*(ecology ? p.life.x*(.6+1.3*gp.z) : 1);
        float paidMaintenance=min(available,maintenance); available-=paidMaintenance;
        float chemical=regulation.w!=0 ? dot(p.state.xy,p.state.xy) : 0;
        float motility=regulation.z*(ecology ? .1+2*gp.y : 1)*movementEffort*motor;
        float specialization=differentiated ? energetics.y*.4*p.life.x*(p.allocation.x+.5*supportEffort(p)) : 0;
        float contraction=controlled ? .5*(1+p.neuralActions.z) : p.state.x;
        float cost=world.w*(energetics.z*(.5+chemical)+energetics.w*(dot(p.motion.zw,p.motion.zw)/(dynamics.z*dynamics.z)+motility+length(socialForce)+behavior.x*contraction*contraction)+specialization+(controlled ? controllerSettings.y : 0));
        float paidWork=min(available,cost); available-=paidWork;
        work=saturate(paidFraction(paidMaintenance,maintenance)*paidFraction(paidWork,cost));
        p.polarity.z=saturate(available); p.polarity.w=work;
    }
    if (controlled) {
        p.neuralMemory=(uint(controllerSettings.w)&2)!=0 ? 0 : lerp(p.neuralMemory,neural.memory,work);
        p.controllerMeta.y=p.controllerMeta.y>0 ? p.controllerMeta.y-1 : 5;
        p.controllerWork.x=controllerSettings.y*work;
    } else { p.controllerMeta.y=0; p.controllerWork.x=0; }
    force+=work*socialForce;
    if (counts.w!=0) {
        Perception s=perception[id];
        float3 food=feeding.y!=0 ? sampleFood(p.motion.xy) : float3(.5,0,0);
        float exposure=saturate(length(s.geometry.xy)/max(s.chemical.w-(ecology ? p.life.x : 1),1.0));
        if (regulation.w!=0) {
            float a=p.state.x;
            float reaction=behavior.z!=0
                ? 10*a*(1-a)*(a-.5)-3*(p.state.y-.5)+.04+.08*exposure+.08*(food.x-.5)
                : 6*a*(1-a)*(a-.2)-.8*p.state.y+.08+.08*exposure;
            p.state.x=saturate(a+world.w*(regulation.x*(s.chemical.y-a)+work*regulation.y*reaction));
            p.state.y=saturate(p.state.y+world.w*((behavior.z!=0 ? .5 : 3)*regulation.x*(s.chemical.z-p.state.y)+work*(behavior.z!=0 ? .2 : .25)*regulation.y*(p.state.x-p.state.y)));
        }
        p.state.z=saturate(p.state.z+world.w*work*regulation.y*(smoothstep(.12,.38,exposure)-p.state.z));
        float tensionTarget=behavior.x>0 ? work*(controlled ? .5*(1+p.neuralActions.z) : p.state.x) : 0;
        p.tension=saturate(p.tension+world.w*2*(tensionTarget-p.tension));
        if (controlled && regulation.w!=0) p.state.x=saturate(p.state.x+world.w*work*.2*p.neuralRoles.w);
        p.state.w=s.chemical.x;
        float anisotropy=ecology ? .05+.95*gp.x : mechanics.z;
        float edge=max(0.0,1-anisotropy)*p.state.z*(behavior.z!=0 || structural.w>=0 ? .15 : 1);
        float gradient=length(food.yz);
        float seeking=habitat.x!=0 ? 0 : 1;
        float2 polarity=p.polarity.xy+world.w*work*mechanics.w*(s.geometry.zw-p.polarity.xy+edge*s.geometry.xy/max(length(s.geometry.xy),1e-5)+behavior.y*seeking*food.yz);
        if (length(polarity)>1e-5) p.polarity.xy=normalize(polarity);
        if (!controlled && habitat.x!=0 && gradient>1e-6) {
            float angle=atan2(p.polarity.x*food.z-p.polarity.y*food.y,dot(p.polarity.xy,food.yz));
            float limit=world.w*work*behavior.y*(.25+1.75*(1-p.polarity.z))*gradient/sqrt(gradient*gradient+.01);
            float turn=clamp(angle,-limit,limit),c=cos(turn),s=sin(turn);
            p.polarity.xy=float2(c*p.polarity.x-s*p.polarity.y,s*p.polarity.x+c*p.polarity.y);
        }
        if (controlled) {
            float turn=3*world.w*work*p.neuralActions.x,c=cos(turn),sn=sin(turn);
            p.polarity.xy=float2(c*p.polarity.x-sn*p.polarity.y,sn*p.polarity.x+c*p.polarity.y);
        }
        p.feedingStats.z=food.x;
        p.feedingStats.w=gradient>1e-6 ? clamp(dot(p.polarity.xy,food.yz)/gradient,-1.0,1.0) : 0;
        force+=work*regulation.z*(ecology ? .1+2*gp.y : 1)*movementEffort*motor*(structural.w>=0 && behavior.z==0 ? 1 : p.state.x)*p.polarity.xy;
        if (differentiated) {
            if (controlled) {
                float feed=.05+.475*(1+p.neuralRoles.y),move=.05+.475*(1+p.neuralRoles.z);
                p.allocation+=min(1.0,world.w*development.z*work)*(float2(feed,move)/(feed+move+.5)-p.allocation);
            } else {
            float4 rg=traits(p.regulatoryGenome);
            float feed=max(.08,.65+1.2*(rg.x-.5)+2.4*rg.z*(p.state.z-.5)+.45*(1-p.polarity.z)+.2*food.x);
            float move=max(.08,.55+1.2*(rg.y-.5)+2.4*rg.w*(p.state.x-p.state.y)+.35*p.polarity.z);
            float support=.35+.75*(1-p.state.z)+.3*p.state.y;
            p.allocation+=min(1.0,world.w*development.z*work)*(float2(feed,move)/(feed+move+support)-p.allocation);
            }
        }
    }
    if (ecology) {
        float opportunity=(structural.w>=0 ? smoothstep(.1,.35,p.feedingStats.z) : 1)*(controlled ? .5*(1+p.neuralRoles.x) : 1);
        float growth=min(max(0.0,2-p.life.x),min(lifecycle.x*world.w*work*opportunity,max(0.0,p.polarity.z-habitat.w)));
        p.life.x+=growth; p.polarity.z=max(0.0,p.polarity.z-growth);
        p.feedingStats.y=growth/world.w;
        p.life.y=p.polarity.z<.015 && work<.2 ? p.life.y+world.w : max(0.0,p.life.y-2*world.w);
    }
    float2 velocity = (p.motion.zw + force * dynamics.x * world.w) * dynamics.y;
    float speed = length(velocity);
    if (speed > dynamics.z) velocity *= dynamics.z / speed;
    float2 position = p.motion.xy + velocity * world.w;
    position -= floor(position / world.xy) * world.xy;
    position=float2(position.x>=world.x ? 0 : max(0.0,position.x),position.y>=world.y ? 0 : max(0.0,position.y));
    p.motion = float4(position, velocity);
    output[id] = p;
}
