struct Particle {
    float4 motion; // x, y, vx, vy
    uint2 tags;    // species, stable ID
    float tension;
    uint genome;
    float4 state; // activator, inhibitor, membrane character, measured density
    float4 polarity; // unit direction XY, stored energy Z, paid activity fraction W
    float2 life; // biomass, starvation duration
    uint parentId;
    uint generation;
    float2 allocation; // feeding, movement; support is the remaining effort
    float energyFlux; // signed reserve transfer per simulated second
    uint regulatoryGenome;
    float4 feedingStats; // uptake/s, growth/s, sampled edible concentration, alignment to food
    uint bonds[8];
    float bondLengths[8];
    float bondAngles[8];
    float4 structureState; // material frame angle, mean length strain, live degree, padding
    float4 neuralMemory;
    float4 neuralActions; // turn, motor, contraction, growth direction
    float4 neuralRoles; // growth request, feeding, movement, signal
    uint2 controllerMeta; // shared program ID, countdown
    float2 controllerWork; // paid neural cost/s, padding
    uint4 organism; // developmental lineage ID, parent lineage, generation, germline flag
    float4 organismState; // lineage age/s, reproductive cooldown/s, padding, padding
};

struct ResourceCell {
    float fuel; float allocation; uint demand; float supply;
    float detritus; uint recycled; float injected; uint recycledFine;
    float plants; float grazed; float produced; float reserved;
};
struct ControllerProgram { float weights[360]; };
struct NeuralProposal { float4 memory; float4 actions; float4 roles; };
bool controllerActive(Particle p,float4 settings) { return settings.x>0 && p.controllerMeta.x<uint(settings.z); }
struct SocialCell { uint weight; uint momentX; uint momentY; uint count; };
struct EcologyStats {
    uint alive, parents, candidates, emitted;
    uint nextId, births, deaths, mutations;
    uint capacityHits, tick, propagules, reserved1;
    uint4 lineages;
};
float4 traits(uint g) { return float4(g&255,(g>>8)&255,(g>>16)&255,(g>>24)&255)/255.0; }
float supportEffort(Particle p) { return max(0.0,1-p.allocation.x-p.allocation.y); }
float transportWeight(Particle p,Particle q,float radius,bool differentiation,bool separateOrganisms) {
    if (p.tags.x!=q.tags.x || (separateOrganisms && (p.organism.x==0xffffffff || p.organism.x!=q.organism.x))) return 0;
    float2 d=q.motion.xy-p.motion.xy;
    d-=floor(d/float2(1024,640)+.5)*float2(1024,640);
    float r=length(d)/(radius*.35);
    if (r>=1) return 0;
    float structure=differentiation ? .3+.7*sqrt(supportEffort(p)*supportEffort(q)) : 1;
    return (1-r)*(1-r)*structure;
}
uint hash(uint x) { x^=x>>16; x*=0x7feb352d; x^=x>>15; x*=0x846ca68b; return x^(x>>16); }
float paidFraction(float paid, float requested) {
    // Native GPU division can otherwise produce 1.00000012 for full payment.
    if (requested<=0 || paid>=requested) return 1.0;
    return saturate(paid/requested);
}
uint resourceIndex(float2 position) {
    uint2 cell=min(uint2(position/float2(1024,640)*uint2(64,40)),uint2(63,39));
    return cell.x+cell.y*64;
}
uint energyDemand(Particle p, float uptakeRate, float dt,bool ecology,bool differentiation) {
    float surface=ecology ? sqrt(p.life.x)*(.7+.9*traits(p.genome).z) : 1;
    float feeding=differentiation ? (.2+2.6*p.allocation.x)*(.25+.75*p.state.z) : .6+.4*p.state.z;
    return uint(max(0.0,floor(min(1-p.polarity.z,uptakeRate*surface*dt*feeding)*65536)));
}

struct Perception {
    float4 chemical; // density, short-range activator mean, long-range inhibitor mean, weight
    float4 geometry; // outward density gradient XY, local mean polarity ZW
    float4 transport; // summed contact conductance, social drive XY, foreign weight
};

// Constant buffer fields are packed in complete 16-byte rows in C++ and HLSL.
#define SIM_UNIFORMS \
    uint4 counts; /* particles, cells X, cells Y, unused */ \
    float4 world; /* width, height, radius, dt */ \
    float4 dynamics; /* strength, damping, max speed, repulsion */ \
    float4 interaction[4]; \
    float4 mechanics; /* target density, pressure, anisotropy, alignment */ \
    float4 regulation; /* diffusion, response, motility, signals enabled */ \
    float4 energetics; /* uptake, maintenance, signal cost, motion cost */ \
    float4 feeding; /* source rate, enabled, capacity, protected plant biomass */ \
    float4 behavior; /* contraction, chemotaxis, activation/recovery enabled, ecology */ \
    float4 lifecycle; /* growth, starvation delay, mutation probability, recycle yield */ \
    float4 recycling; /* decay, mineralization, reserved, reserved */ \
    float4 development; /* differentiation enabled, energy sharing rate, role response, pursuit */ \
    float4 habitat; /* vegetation enabled, plant growth, plant spread, consumer retained reserve */ \
    float4 structural; /* spring stiffness, angular stiffness, stretch limit, ID hash mask (-1 disables) */ \
    float4 controllerSettings; /* enabled, cost/s, program count, ablation flags */ \
    float4 reproduction; /* lineage lifecycle enabled, budding enabled, period/s, bud cost */

float2 periodicDelta(float2 d, float2 extent) {
    return d - floor(d / extent + 0.5) * extent;
}
float wrapAngle(float a) { return a-floor(a/6.28318530718+.5)*6.28318530718; }
uint bondDegree(Particle p) {
    uint degree=0;
    for (uint i=0;i<8;++i) degree+=p.bonds[i]!=0xffffffff;
    return degree;
}
float growthHeading(Particle p,bool controlled) {
    float bias=controlled ? 1.04719755*p.neuralActions.w : 0;
    float2 sum=0; float first=0; uint degree=0;
    for (uint i=0;i<8;++i) if (p.bonds[i]!=0xffffffff) {
        sum+=float2(cos(p.bondAngles[i]),sin(p.bondAngles[i])); first=p.bondAngles[i]; ++degree;
    }
    if (!degree) return atan2(p.polarity.y,p.polarity.x);
    if (degree==1) return p.structureState.x+first+3.14159265359+.35*(traits(p.genome).x-.5)+bias;
    if (length(sum)<.05) return p.structureState.x+first+((p.tags.y&1)!=0 ? 1.57079632679 : -1.57079632679)+bias;
    return p.structureState.x+atan2(-sum.y,-sum.x)+bias;
}
void attachDaughter(inout Particle p,inout Particle child,bool controlled) {
    float a=growthHeading(p,controlled); float2 d=2.5*float2(cos(a),sin(a));
    child.motion.xy=p.motion.xy+d; p.motion.xy-=d;
    uint slot=0;
    for (uint i=0;i<8;++i) { child.bonds[i]=0xffffffff; child.bondLengths[i]=child.bondAngles[i]=0; }
    for (uint j=0;j<8;++j) if (p.bonds[j]==0xffffffff) { slot=j; break; }
    p.bonds[slot]=child.tags.y; child.bonds[0]=p.tags.y;
    p.bondLengths[slot]=child.bondLengths[0]=5;
    p.bondAngles[slot]=wrapAngle(a-p.structureState.x);
    child.bondAngles[0]=wrapAngle(a+3.14159265359-child.structureState.x);
    p.structureState.z=bondDegree(p); child.structureState.yz=float2(0,1);
}
