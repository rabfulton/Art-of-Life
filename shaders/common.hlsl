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
};

struct ResourceCell {
    float fuel; float allocation; uint demand; float supply;
    float detritus; uint recycled; float injected; uint recycledFine;
    float plants; float grazed; float produced; float reserved;
};
struct SocialCell { uint weight; uint momentX; uint momentY; uint count; };
struct EcologyStats {
    uint alive, parents, candidates, emitted;
    uint nextId, births, deaths, mutations;
    uint capacityHits, tick, reserved0, reserved1;
    uint4 lineages;
};
float4 traits(uint g) { return float4(g&255,(g>>8)&255,(g>>16)&255,(g>>24)&255)/255.0; }
float supportEffort(Particle p) { return max(0.0,1-p.allocation.x-p.allocation.y); }
float transportWeight(Particle p,Particle q,float radius,bool differentiation) {
    if (p.tags.x!=q.tags.x) return 0;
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
    float4 feeding; /* source rate, enabled, capacity, reserved */ \
    float4 behavior; /* contraction, chemotaxis, activation/recovery enabled, ecology */ \
    float4 lifecycle; /* growth, starvation delay, mutation probability, recycle yield */ \
    float4 recycling; /* decay, mineralization, reserved, reserved */ \
    float4 development; /* differentiation enabled, energy sharing rate, role response, pursuit */ \
    float4 habitat; /* vegetation enabled, plant growth, plant spread, consumer retained reserve */

float2 periodicDelta(float2 d, float2 extent) {
    return d - floor(d / extent + 0.5) * extent;
}
