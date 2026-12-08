#include "model.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <limits>

namespace al {
Traits traits(std::uint32_t g) {
    return {(g&255)/255.0f,((g>>8)&255)/255.0f,((g>>16)&255)/255.0f,((g>>24)&255)/255.0f};
}
std::uint32_t packGenome(float a,float b,float c,float d) {
    const auto byte=[](float x) { return static_cast<unsigned>(std::clamp(x,0.0f,1.0f)*255+.5f); };
    return byte(a)|(byte(b)<<8)|(byte(c)<<16)|(byte(d)<<24);
}
std::vector<Particle> seedEcosystem(std::uint32_t count,std::uint32_t seed) {
    auto result=seedParticles(count,seed,false);
    constexpr std::array<std::array<float,4>,4> founders{{
        {{.08f,.18f,.3f,.95f}},{{.92f,.30f,.45f,.8f}},
        {{.3f,.9f,.85f,.4f}},{{.7f,.25f,.15f,.95f}}
    }};
    // A specified generator keeps randomized inocula repeatable across runs.
    std::uint32_t state=seed^0xa511e9b3u;
    const auto random=[&]() {
        state=state*1664525u+1013904223u;
        return static_cast<float>(state>>8)*(1.0f/16777216.0f);
    };
    std::array<unsigned,4> remaining{};
    for (unsigned i=0;i<4;++i) remaining[(i+seed%4)%4]=count/4+(i<count%4);
    struct Inoculum { float x,y,radius; };
    std::vector<Inoculum> placed;
    for (unsigned begin=0;begin<count;) {
        unsigned family=static_cast<unsigned>(random()*4);
        while (!remaining[family]) family=(family+1)%4;
        unsigned n=std::min(remaining[family],112u+static_cast<unsigned>(random()*240));
        if (remaining[family]-n<80) n=remaining[family];
        remaining[family]-=n;
        const float stretch=std::exp((random()-.5f)*.65f);
        const float spacing=1.52f+.24f*random();
        const float bound=spacing*std::sqrt(static_cast<float>(n))*std::max(stretch,1/stretch)*1.3f;
        float cx=0,cy=0,best=-std::numeric_limits<float>::infinity();
        // Bounded rejection with a best-clearance fallback avoids pathological
        // stacking without imposing a lattice or hanging at high populations.
        for (unsigned attempt=0;attempt<32;++attempt) {
            const float x=random()*WorldWidth,y=random()*WorldHeight;
            float clearance=std::numeric_limits<float>::infinity();
            for (const auto& q : placed) clearance=std::min(clearance,
                std::hypot(displacement(x-q.x,WorldWidth),displacement(y-q.y,WorldHeight))-bound-q.radius);
            if (clearance>best) { best=clearance; cx=x; cy=y; }
            if (clearance>10) break;
        }
        placed.push_back({cx,cy,bound});
        const float rotation=random()*6.283185307f,phase=random()*6.283185307f;
        const float a=.19f+.15f*random(),inhibitor=.12f+.12f*random();
        const auto& g=founders[family];
        for (unsigned j=0;j<n;++j) {
            auto& p=result[begin+j];
            const float angle=j*2.39996323f+rotation+.22f*(random()-.5f);
            const float lobes=1+.12f*std::sin(3*angle+phase)+.06f*std::sin(5*angle-phase);
            const float r=spacing*std::sqrt(j+.5f)*lobes*(.94f+.12f*random());
            const float x=std::cos(angle)*r*stretch,y=std::sin(angle)*r/stretch;
            p.x=wrap(cx+std::cos(rotation)*x-std::sin(rotation)*y,WorldWidth);
            p.y=wrap(cy+std::sin(rotation)*x+std::cos(rotation)*y,WorldHeight);
            p.species=family; p.genome=packGenome(g[0],g[1],g[2],g[3]); p.biomass=.9f;
            p.activator=a+.04f*(random()-.5f); p.inhibitor=inhibitor+.025f*(random()-.5f);
            const float heading=random()*6.283185307f;
            p.polarityX=std::cos(heading); p.polarityY=std::sin(heading);
        }
        begin+=n;
    }
    return result;
}
void grow(Particle& p,const Parameters& params) {
    p.growth=0;
    if (!params.ecology) return;
    const float food=std::clamp((p.food-.1f)/.25f,0.0f,1.0f);
    const float opportunity=(params.structure ? food*food*(3-2*food) : 1)*(neuralActive(p,params) ? .5f*(1+p.neuralRoles[0]) : 1);
    const float growth=std::min({std::max(0.0f,2-p.biomass),params.growthRate*TickDt*p.activity*opportunity,
        std::max(0.0f,p.energy-params.growthReserve)/BiomassCost});
    p.biomass+=growth; p.energy=std::max(0.0f,p.energy-growth*BiomassCost);
    p.growth=growth/TickDt;
    if (p.energy<.015f && p.activity<.2f) p.starvation+=TickDt;
    else p.starvation=std::max(0.0f,p.starvation-2*TickDt);
}
std::uint64_t crossFamilyContacts(const std::vector<Particle>& particles,float radius) {
    if (particles.empty()) return 0;
    const int nx=static_cast<int>(WorldWidth/radius),ny=static_cast<int>(WorldHeight/radius);
    std::vector<int> heads(nx*ny,-1),next(particles.size(),-1);
    const auto cell=[&](const Particle& p) {
        return std::array<int,2>{std::min(nx-1,static_cast<int>(p.x/WorldWidth*nx)),std::min(ny-1,static_cast<int>(p.y/WorldHeight*ny))};
    };
    for (unsigned i=0;i<particles.size();++i) { const auto c=cell(particles[i]); next[i]=heads[c[0]+c[1]*nx]; heads[c[0]+c[1]*nx]=static_cast<int>(i); }
    std::uint64_t contacts=0;
    for (unsigned i=0;i<particles.size();++i) {
        const auto c=cell(particles[i]);
        for (int y=-1;y<=1;++y) for (int x=-1;x<=1;++x)
            for (int j=heads[(c[0]+x+nx)%nx+((c[1]+y+ny)%ny)*nx];j>=0;j=next[j]) {
                if (static_cast<unsigned>(j)<=i || particles[i].species==particles[j].species) continue;
                const float dx=displacement(particles[i].x-particles[j].x,WorldWidth),dy=displacement(particles[i].y-particles[j].y,WorldHeight);
                contacts+=dx*dx+dy*dy<radius*radius;
            }
    }
    return contacts;
}
namespace {
std::uint32_t hash(std::uint32_t x) { x^=x>>16; x*=0x7feb352du; x^=x>>15; x*=0x846ca68bu; return x^(x>>16); }
}
bool readyToBud(const Particle& p,const Parameters& params) {
    return params.propagules && params.budding && params.growthRate>0 && p.germline && p.organism!=NoCell &&
        p.organismAge>=params.budPeriod && p.budClock>=params.budPeriod && p.biomass>=1.8f && p.energy>=.85f && p.activity>=.8f;
}
void releasePropagule(Particle& p,Particle& child) {
    const float heading=growthHeading(p),dx=4*std::cos(heading),dy=4*std::sin(heading);
    Particle newborn;
    newborn.id=child.id; newborn.parentId=p.id; newborn.generation=p.generation+1;
    newborn.species=p.species; newborn.genome=child.genome; newborn.regulatoryGenome=child.regulatoryGenome;
    newborn.controller=p.controller; newborn.energy=child.energy; newborn.biomass=child.biomass;
    newborn.x=wrap(p.x+dx,WorldWidth); newborn.y=wrap(p.y+dy,WorldHeight);
    newborn.vx=p.vx; newborn.vy=p.vy;
    newborn.polarityX=std::cos(heading); newborn.polarityY=std::sin(heading);
    newborn.organism=newborn.id; newborn.organismParent=p.organism;
    newborn.organismGeneration=p.organismGeneration+1; newborn.germline=1;
    p.x=wrap(p.x-dx,WorldWidth); p.y=wrap(p.y-dy,WorldHeight); p.budClock=0;
    child=newborn;
}
void ecologyStep(std::vector<Particle>& state,const Parameters& params,ResourceField& resources,
                 EcologyStats& stats,unsigned capacity) {
    if (!params.ecology || capacity<state.size() || capacity>MaxParticles) throw std::invalid_argument("invalid ecological capacity");
    const auto recycle=[&](const Particle& p,float amount,bool fine=false) {
        auto& c=resources[resourceIndex(p.x,p.y)];
        const auto quantity=static_cast<unsigned>(std::floor(std::max(0.0f,amount)*(fine ? FineRecycleScale : RecycleScale)));
        if (fine) c.recycledFine+=quantity; else c.recycled+=quantity;
    };
    for (auto& p : state) {
        if (p.starvation>1) {
            const float lost=std::min(p.biomass,params.decayRate*TickDt);
            p.biomass-=lost; recycle(p,lost*BiomassCost*params.recycleYield,true);
        }
        if (p.starvation>=params.deathDelay || p.biomass<.25f) {
            recycle(p,(p.biomass*BiomassCost+p.energy)*params.recycleYield);
            p.biomass=0; ++stats.deaths;
        }
    }
    std::erase_if(state,[](const auto& p) { return p.biomass<=0; });
    if (params.propagules) for (auto& p:state) {
        p.organismAge+=TickDt;
        if (p.germline) p.budClock=std::min(params.budPeriod,p.budClock+TickDt);
    }
    const unsigned parents=static_cast<unsigned>(state.size());
    for (unsigned i=0;i<parents;++i) {
        const bool bud=readyToBud(state[i],params);
        if (!bud && (state[i].biomass<1.8f || state[i].energy<.18f || (params.structure && bondDegree(state[i])>=3))) continue;
        if (state.size()>=capacity || stats.nextId==0xffffffffu) { ++stats.capacityHits; continue; }
        auto& p=state[i];
        Particle child=p;
        child.id=stats.nextId++; child.parentId=p.id; child.generation=p.generation+1;
        child.neuralTicks=0; child.neuralPaid=0;
        child.intake=child.growth=child.energyFlux=0; // This tick's work belongs to the pre-division patch.
        const auto h=hash(child.id^p.genome^(stats.tick*0x9e3779b9u));
        if ((!params.propagules || bud) && (h&65535)/65536.0f<params.mutationRate) {
            const unsigned shift=((h>>16)&3)*8;
            auto& genome=(h&(1u<<18)) ? child.regulatoryGenome : child.genome;
            const int old=(genome>>shift)&255,delta=(h&0x80000000u) ? 12 : -12;
            const auto next=static_cast<unsigned>(std::clamp(old+delta,0,255));
            genome=(genome&~(255u<<shift))|(next<<shift);
            stats.mutations+=child.genome!=p.genome || child.regulatoryGenome!=p.regulatoryGenome;
        }
        p.biomass*=.5f; child.biomass=p.biomass;
        p.energy=(p.energy-(bud ? BudCost : .04f))*.5f; child.energy=p.energy;
        child.germline=0; // Somatic growth never duplicates the reproductive cell.
        // Separate daughters along the local director. No body centre or shape
        // is used, and splitting conserves biomass and pair mean position.
        const float offset=.9f*std::sqrt(p.biomass);
        if (bud) { releasePropagule(p,child); ++stats.propagules; }
        else if (params.structure) attachDaughter(p,child,neuralActive(p,params));
        else {
            child.x=wrap(p.x+offset*p.polarityX,WorldWidth); child.y=wrap(p.y+offset*p.polarityY,WorldHeight);
            p.x=wrap(p.x-offset*p.polarityX,WorldWidth); p.y=wrap(p.y-offset*p.polarityY,WorldHeight);
        }
        child.starvation=p.starvation=0;
        state.push_back(child); ++stats.births;
    }
    stats.alive=static_cast<unsigned>(state.size()); stats.lineages.fill(0); ++stats.tick;
    for (const auto& p : state) ++stats.lineages[p.species];
}
} // namespace al
