#include "model.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <iomanip>
#include <sstream>
#include <utility>
#include <stdexcept>

namespace al {
std::string_view presetName(Preset preset) {
    switch (preset) {
    case Preset::Membranes: return "MEMBRANES";
    case Preset::Pursuit: return "PURSUIT";
    case Preset::Symbiosis: return "SYMBIOSIS";
    case Preset::Protocells: return "PROTOCELLS";
    case Preset::Filaments: return "FILAMENTS";
    case Preset::Ecosystem: return "ECOSYSTEM";
    case Preset::Tissue: return "TISSUE";
    }
    return "CUSTOM";
}

Parameters parametersFor(Preset preset) {
    Parameters p;
    switch (preset) {
    case Preset::Membranes:
        p.attraction = { .55f, -.35f, .12f, -.25f,
                         .12f, .40f, -.35f, .25f,
                        -.30f, .18f, .50f, -.25f,
                         .20f, -.28f, .12f, .45f };
        break;
    case Preset::Pursuit:
        p.attraction = { .20f, .70f, -.30f, -.55f,
                        -.55f, .20f, .70f, -.30f,
                        -.30f, -.55f, .20f, .70f,
                         .70f, -.30f, -.55f, .20f };
        p.friction = 2.3f;
        break;
    case Preset::Symbiosis:
        p.attraction = { -.12f, .65f, -.40f, .05f,
                          .65f, -.12f, .05f, -.40f,
                         -.40f, .05f, -.12f, .65f,
                          .05f, -.40f, .65f, -.12f };
        p.friction = 5.0f;
        break;
    case Preset::Protocells:
    case Preset::Filaments:
    case Preset::Ecosystem:
    case Preset::Tissue:
        p.morphogenesis = true;
        p.energyEnabled = true;
        p.radius = 18;
        p.strength = 32;
        p.friction = 8;
        p.maxSpeed = 24;
        p.repulsion = 4;
        p.attraction.fill(.45f);
        p.active = true;
        p.contraction = .38f;
        p.chemotaxis = .5f;
        p.motility = .65f;
        p.friction = 5;
        p.diffusion = .6f;
        p.feedRate = 4;
        if (preset == Preset::Filaments) {
            p.anisotropy = .9f;
            p.alignment = 6;
            p.contraction = .28f;
            p.motility = .45f;
            p.chemotaxis = .25f;
        }
        if (preset == Preset::Ecosystem || preset == Preset::Tissue) {
            p.ecology=true; p.anisotropy=1; p.motility=1; p.alignment=5;
            p.feedRate=2; p.uptakeRate=.28f; p.maintenance=.025f;
            p.signalCost=.006f; p.motionCost=.008f;
            p.growthRate=.075f; p.targetDensity=12; p.pressure=2.8f;
            p.maxSpeed=35; p.friction=4.5f;
            p.differentiation=true; p.sharingRate=12;
            p.vegetation=true; p.chemotaxis=2.5f;
            p.growthRate=.12f; p.growthReserve=.35f;
            p.pursuit=1.8f; p.motility=1.6f; p.friction=3.2f; p.maxSpeed=45;
        }
        break;
    }
    if (preset==Preset::Tissue) {
        p.structure=true; p.active=false; p.motility=.8f; p.attraction.fill(0); p.repulsion=1;
        p.targetDensity=6; p.pressure=1; p.pursuit=.8f; p.contraction=.12f;
        p.growthRate=.08f; p.growthReserve=.65f;
        p.maintenance=.012f; p.motionCost=.003f; p.signalCost=.002f; p.deathDelay=35;
        p.plantRefuge=.4f; p.controllers=defaultControllers();
    }
    return p;
}

std::vector<Particle> seedParticles(std::uint32_t count, std::uint32_t seed, bool bodies) {
    if (count == 0 || count > MaxParticles) throw std::invalid_argument("particle count must be 1..262144");
    // Specified integer generator: same initial state across standard libraries.
    std::uint32_t state = seed;
    const auto random = [&state]() {
        state = state * 1664525u + 1013904223u;
        return static_cast<float>(state >> 8) * (1.0f / 16777216.0f);
    };
    std::vector<Particle> particles(count);
    for (std::uint32_t i = 0; i < count; ++i) {
        auto& p = particles[i];
        p.x = random() * WorldWidth;
        p.y = random() * WorldHeight;
        p.species = i % SpeciesCount;
        p.id = i;
    }
    if (bodies) {
        constexpr unsigned patches = 256;
        const unsigned groups = (count + patches - 1) / patches;
        const unsigned nx = static_cast<unsigned>(std::ceil(std::sqrt(groups * WorldWidth / WorldHeight)));
        const unsigned ny = (groups + nx - 1) / nx;
        for (unsigned group = 0; group < groups; ++group) {
            const float cx = (group % nx + .5f + .25f*(random()-.5f)) * WorldWidth / nx;
            const float cy = (group / nx + .5f + .25f*(random()-.5f)) * WorldHeight / ny;
            const float rotation = random() * 6.283185307f;
            const unsigned n = std::min(patches, count - group * patches);
            for (unsigned j = 0; j < n; ++j) {
                auto& p = particles[group * patches + j];
                // A compact inoculum, with no boundary types or target body shape.
                const float angle = j * 2.39996323f + rotation;
                const float radius = 1.65f * std::sqrt(j + .5f);
                p.x = wrap(cx + std::cos(angle) * radius, WorldWidth);
                p.y = wrap(cy + std::sin(angle) * radius, WorldHeight);
                p.species = 0;
                p.activator = .25f + .08f * (random() - .5f);
                p.inhibitor = .15f;
                p.membrane = .5f;
                const float heading = random() * 6.283185307f;
                p.polarityX = std::cos(heading); p.polarityY = std::sin(heading);
            }
        }
    }
    return particles;
}

float wrap(float value, float extent) {
    const float result=value-std::floor(value/extent)*extent;
    // A tiny negative value can round to exactly extent during addition.
    return result>=extent ? 0.0f : std::max(0.0f,result);
}
float displacement(float value, float extent) { return value - std::floor(value / extent + 0.5f) * extent; }

void validateParameters(const Parameters& p) {
    const auto bounded = [](float v, float lo, float hi) { return std::isfinite(v) && v >= lo && v <= hi; };
    if (!bounded(p.radius, 4, 80) || !bounded(p.strength, 0, 200) || !bounded(p.friction, 0, 30) ||
        !bounded(p.maxSpeed, 1, 200) || !bounded(p.repulsion, 0, 20))
        throw std::invalid_argument("invalid simulation parameters");
    for (float a : p.attraction)
        if (!bounded(a, -1, 1)) throw std::invalid_argument("interaction coefficients must be in [-1, 1]");
    if (!bounded(p.targetDensity, 1, 100) || !bounded(p.pressure, 0, 10) || !bounded(p.anisotropy, 0, 2) ||
        !bounded(p.alignment, 0, 12) || !bounded(p.diffusion, 0, 12) || !bounded(p.response, 0, 12) || !bounded(p.motility, 0, 5))
        throw std::invalid_argument("invalid morphogenesis parameters");
    if (!bounded(p.contraction,0,.65f) || !bounded(p.chemotaxis,0,12))
        throw std::invalid_argument("invalid active tissue parameters");
    if (!bounded(p.uptakeRate,0,2) || !bounded(p.maintenance,0,2) || !bounded(p.signalCost,0,2) || !bounded(p.motionCost,0,2) || !bounded(p.feedRate,0,10))
        throw std::invalid_argument("invalid energy parameters");
    if (!bounded(p.growthRate,0,.5f) || !bounded(p.deathDelay,1,120) || !bounded(p.mutationRate,0,1) ||
        !bounded(p.recycleYield,0,1) || !bounded(p.decayRate,0,.1f) || !bounded(p.mineralization,0,10) || (p.ecology && !p.energyEnabled))
        throw std::invalid_argument("invalid ecological parameters");
    if (!bounded(p.sharingRate,0,30) || !bounded(p.roleResponse,0,12) ||
        ((p.differentiation || p.sharingRate>0) && (!p.ecology || !p.morphogenesis)))
        throw std::invalid_argument("differentiation and sharing require ecological tissue and bounded rates");
    if (!bounded(p.plantGrowth,0,4) || !bounded(p.plantSpread,0,2) || !bounded(p.growthReserve,0,1) || !bounded(p.plantRefuge,0,2) ||
        (p.vegetation && !p.ecology)) throw std::invalid_argument("invalid vegetation or growth reserve parameters");
    if (!bounded(p.neuralCost,0,.1f) || (p.neural && (!p.structure || !p.controllers || p.controllers->empty() || p.controllers->size()>MaxControllers)))
        throw std::invalid_argument("neural control requires structural tissue and a bounded controller library");
    if (!bounded(p.budPeriod,5,300) || (p.propagules && (!p.structure || !p.ecology)))
        throw std::invalid_argument("propagules require structural ecology and a period of 5..300 seconds");
    if (p.controllers) {
        if (p.controllers->empty() || p.controllers->size()>MaxControllers) throw std::invalid_argument("controller library must contain 1..16 programs");
        for (const auto& program:*p.controllers) validateController(program);
    }
    if (!bounded(p.bondStrength,0,10) || !bounded(p.bendStrength,0,30) || !bounded(p.bondBreak,1.2f,6) ||
        (p.structure && (!p.ecology || !p.morphogenesis))) throw std::invalid_argument("invalid structural tissue parameters");
    if (!bounded(p.pursuit,0,4) || (p.pursuit>0 && (!p.ecology || !p.morphogenesis)))
        throw std::invalid_argument("pursuit requires ecological tissue and bounded strength");
}

void validateParticles(const std::vector<Particle>& particles,bool allowEmpty) {
    if ((!allowEmpty && particles.empty()) || particles.size() > MaxParticles) throw std::invalid_argument("invalid particle count");
    for (const auto& p : particles) {
        if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.vx) || !std::isfinite(p.vy) ||
            p.x < 0 || p.x >= WorldWidth || p.y < 0 || p.y >= WorldHeight || p.species >= SpeciesCount || p.id==NoCell)
            throw std::invalid_argument("particle state is non-finite or outside the periodic world");
        if (!std::isfinite(p.bondFrame) || !std::isfinite(p.bondStrain) || p.bondStrain<0 ||
            !std::isfinite(p.bondCount) || p.bondCount<0 || p.bondCount>BondSlots)
            throw std::invalid_argument("invalid structural diagnostics");
        for (unsigned i=0;i<BondSlots;++i) if (p.bonds[i]!=NoCell) {
            if (p.bonds[i]==p.id || !std::isfinite(p.bondLengths[i]) || p.bondLengths[i]<.1f || p.bondLengths[i]>80 ||
                !std::isfinite(p.bondAngles[i]) || std::abs(p.bondAngles[i])>3.142f ||
                std::find(p.bonds.begin(),p.bonds.begin()+i,p.bonds[i])!=p.bonds.begin()+i)
                throw std::invalid_argument("invalid structural connection");
        }
        if (p.neuralTicks>=NeuralPeriod || !std::isfinite(p.neuralPaid) || p.neuralPaid<0 || p.neuralPaid>.10001f)
            throw std::invalid_argument("invalid neural clock or work diagnostic");
        for (unsigned i=0;i<4;++i) if (!std::isfinite(p.neuralMemory[i]) || std::abs(p.neuralMemory[i])>1.00001f ||
            !std::isfinite(p.neuralActions[i]) || std::abs(p.neuralActions[i])>1.00001f ||
            !std::isfinite(p.neuralRoles[i]) || std::abs(p.neuralRoles[i])>1.00001f)
            throw std::invalid_argument("invalid neural state or action");
        if (p.germline>1 || !std::isfinite(p.organismAge) || p.organismAge<0 || !std::isfinite(p.budClock) || p.budClock<0 ||
            (p.germline && p.organism==NoCell) || (p.organism!=NoCell && (p.organism>p.id ||
            (p.organismGeneration && (p.organismParent==NoCell || p.organismParent>=p.organism)))))
            throw std::invalid_argument("invalid developmental lineage or reproductive clock");
        const std::array<std::pair<const char*,float>,6> regulatory{{
            {"activator",p.activator},{"inhibitor",p.inhibitor},{"membrane",p.membrane},{"energy",p.energy},{"activity",p.activity},{"tension",p.tension}}};
        for (const auto& [name,value] : regulatory)
            if (!std::isfinite(value) || value < 0 || value > 1) {
                std::ostringstream detail;
                detail<<"particle "<<p.id<<": "<<name<<" outside [0,1]: "<<std::setprecision(std::numeric_limits<float>::max_digits10)<<value;
                throw std::invalid_argument(detail.str());
            }
        if (!std::isfinite(p.density) || p.density < 0 || p.density > 2*MaxParticles ||
            !std::isfinite(p.polarityX) || !std::isfinite(p.polarityY) || std::abs(std::hypot(p.polarityX,p.polarityY)-1) > .002f)
            throw std::invalid_argument("invalid density or polarity");
        if (!std::isfinite(p.biomass) || p.biomass<=0 || p.biomass>2.001f || !std::isfinite(p.starvation) || p.starvation<0 || p.starvation>100000)
            throw std::invalid_argument("invalid biomass or starvation state");
        if (!std::isfinite(p.feeding) || !std::isfinite(p.movement) || p.feeding<0 || p.movement<0 ||
            p.feeding+p.movement>1.000001f || !std::isfinite(p.energyFlux) || std::abs(p.energyFlux)>120.001f)
            throw std::invalid_argument("invalid functional allocation or energy flux");
        if (!std::isfinite(p.intake) || p.intake<0 || p.intake>100 || !std::isfinite(p.growth) || p.growth<0 || p.growth>1 ||
            !std::isfinite(p.food) || p.food<0 || p.food>1.000001f || !std::isfinite(p.foraging) || std::abs(p.foraging)>1.000001f)
            throw std::invalid_argument("invalid feeding, growth or food-sensing diagnostics");
    }
}

namespace {
float smooth(float lo, float hi, float x) {
    const float t = std::clamp((x-lo)/(hi-lo),0.0f,1.0f);
    return t*t*(3-2*t);
}

void sense(const Particle& p, const Particle& q, const Parameters& params, Perception& s, float& nearWeight) {
    const float dx=displacement(q.x-p.x,WorldWidth), dy=displacement(q.y-p.y,WorldHeight);
    const float d=std::hypot(dx,dy), r=d/params.radius;
    if (r>=1) return;
    const float mass=params.ecology ? q.biomass : 1;
    const float w=(1-r)*(1-r)*mass, near=std::max(0.0f,1-r/.45f);
    const float wn=near*near*mass;
    s.density+=w; s.activator+=wn*q.activator; s.inhibitor+=w*q.inhibitor;
    s.weight+=w; nearWeight+=wn;
    if (params.sharingRate>0) s.conductance+=transportWeight(p,q,params);
    if (d>1e-4f) { s.outwardX-=dx/d*w; s.outwardY-=dy/d*w; }
    s.polarityX+=w*q.polarityX; s.polarityY+=w*q.polarityY;
}

Particle develop(Particle p, const Perception& s, const Parameters& params, FoodSample food) {
    const float work=params.energyEnabled ? p.activity : 1;
    const float outLength=std::hypot(s.outwardX,s.outwardY);
    const float exposure=std::clamp(outLength/std::max(s.weight-(params.ecology ? p.biomass : 1),1.0f),0.0f,1.0f);
    if (params.signals) {
        const float a=p.activator;
        const float reaction=params.active
            ? 10*a*(1-a)*(a-.5f)-3*(p.inhibitor-.5f)+.04f+.08f*exposure+.08f*(food.concentration-.5f)
            : 6*a*(1-a)*(a-.2f)-.8f*p.inhibitor+.08f+.08f*exposure;
        p.activator=std::clamp(a+TickDt*(params.diffusion*(s.activator-a)+work*params.response*reaction),0.0f,1.0f);
        p.inhibitor=std::clamp(p.inhibitor+TickDt*((params.active ? .5f : 3.0f)*params.diffusion*(s.inhibitor-p.inhibitor)+work*(params.active ? .2f : .25f)*params.response*(p.activator-p.inhibitor)),0.0f,1.0f);
    }
    p.membrane=std::clamp(p.membrane+TickDt*work*params.response*(smooth(.12f,.38f,exposure)-p.membrane),0.0f,1.0f);
    // Building contractile stress requires paid work. Existing stress releases
    // passively, with finite memory rather than switching each budget tick.
    const bool controlled=neuralActive(p,params);
    const float target=params.contraction>0 ? work*(controlled ? .5f*(1+p.neuralActions[2]) : p.activator) : 0;
    p.tension=std::clamp(p.tension+TickDt*2*(target-p.tension),0.0f,1.0f);
    if (controlled && params.signals) p.activator=std::clamp(p.activator+TickDt*work*.2f*p.neuralRoles[3],0.0f,1.0f);
    p.density=s.density;
    const float anisotropy=params.ecology ? .05f+.95f*traits(p.genome).elongation : params.anisotropy;
    const float edge=std::max(0.0f,1-anisotropy)*p.membrane*((params.active || params.structure) ? .15f : 1.0f);
    const float gradient=std::hypot(food.gradientX,food.gradientY);
    const float seeking=params.vegetation ? 0 : 1;
    const float px=p.polarityX+TickDt*work*params.alignment*(s.polarityX-p.polarityX+edge*s.outwardX/std::max(outLength,1e-5f)+params.chemotaxis*seeking*food.gradientX);
    const float py=p.polarityY+TickDt*work*params.alignment*(s.polarityY-p.polarityY+edge*s.outwardY/std::max(outLength,1e-5f)+params.chemotaxis*seeking*food.gradientY);
    const float length=std::hypot(px,py);
    if (length>1e-5f) { p.polarityX=px/length; p.polarityY=py/length; }
    if (!controlled && params.vegetation && gradient>1e-6f) {
        // Bounded angular steering can turn around from an exactly opposite
        // heading; normalizing a vector sum alone gets stuck in that case.
        const float angle=std::atan2(p.polarityX*food.gradientY-p.polarityY*food.gradientX,
            p.polarityX*food.gradientX+p.polarityY*food.gradientY);
        const float limit=TickDt*work*params.chemotaxis*(.25f+1.75f*(1-p.energy))*gradient/std::sqrt(gradient*gradient+.01f);
        const float turn=std::clamp(angle,-limit,limit),c=std::cos(turn),sine=std::sin(turn),oldX=p.polarityX;
        p.polarityX=c*oldX-sine*p.polarityY; p.polarityY=sine*oldX+c*p.polarityY;
    }
    if (controlled) {
        const float turn=3*TickDt*work*p.neuralActions[0],c=std::cos(turn),sine=std::sin(turn),oldX=p.polarityX;
        p.polarityX=c*oldX-sine*p.polarityY; p.polarityY=sine*oldX+c*p.polarityY;
    }
    p.food=food.concentration;
    p.foraging=gradient>1e-6f ? std::clamp((p.polarityX*food.gradientX+p.polarityY*food.gradientY)/gradient,-1.0f,1.0f) : 0;
    return p;
}

void accumulate(const Particle& p, const Particle& q, const Parameters& params, float& ax, float& ay,
                const Perception& sp, const Perception& sq) {
    const float dx = displacement(q.x - p.x, WorldWidth);
    const float dy = displacement(q.y - p.y, WorldHeight);
    const float d2 = dx * dx + dy * dy;
    if (d2 < 1e-8f || d2 >= params.radius * params.radius) return;
    const float d = std::sqrt(d2);
    const float r = d / params.radius;
    const float active=params.energyEnabled ? (p.activity+q.activity)*.5f : 1;
    const float a=(p.activator+q.activator)*.5f;
    const float scale=1-params.contraction*(p.tension+q.tension)*.5f;
    const float rest=std::min(1.0f,r/scale);
    const float beta = .22f*(params.vegetation ? std::sqrt((p.biomass+q.biomass)*.5f) : 1);
    float force = rest < beta ? params.repulsion * (rest / beta - 1.0f)
        : params.attraction[p.species * SpeciesCount + q.species] *
            (1.0f - std::abs(2.0f * rest - 1.0f - beta) / (1.0f - beta));
    const auto gp=traits(p.genome),gq=traits(q.genome);
    if (params.ecology && rest>=beta) {
        const float difference=(std::abs(gp.elongation-gq.elongation)+std::abs(gp.motility-gq.motility)+
            std::abs(gp.metabolism-gq.metabolism)+std::abs(gp.adhesion-gq.adhesion))*.25f;
        const float compatibility=smooth(.18f,.45f,difference);
        force*=((.55f+.65f*(gp.adhesion+gq.adhesion))*(1-compatibility)-.5f*compatibility);
        if (params.differentiation && force>0) force*=.65f+.525f*(supportEffort(p)+supportEffort(q));
    }
    if (params.morphogenesis) {
        const float w=(1-r)*(1-r);
        const float target=params.targetDensity/(scale*scale);
        const float pressure=std::max(0.0f,sp.density/target-1)+std::max(0.0f,sq.density/target-1);
        const float m=(p.membrane+q.membrane)*.5f;
        force *= .65f + .45f*a + .25f*m;
        force -= params.pressure*pressure*w;
        const float cp=(dx*p.polarityX+dy*p.polarityY)/d, cq=(dx*q.polarityX+dy*q.polarityY)/d;
        const float anisotropy=params.structure ? 0 : params.ecology ? .05f+.475f*(gp.elongation+gq.elongation) : params.anisotropy;
        force -= active*anisotropy*w*(cp*cp+cq*cq-1);
    }
    ax += dx / d * force*(params.ecology ? q.biomass : 1);
    ay += dy / d * force*(params.ecology ? q.biomass : 1);
}

Particle integrate(Particle p, const Parameters& params, float ax, float ay) {
    const float damping = std::exp(-params.friction * TickDt);
    p.vx = (p.vx + ax * params.strength * TickDt) * damping;
    p.vy = (p.vy + ay * params.strength * TickDt) * damping;
    const float speed = std::sqrt(p.vx * p.vx + p.vy * p.vy);
    if (speed > params.maxSpeed) {
        p.vx *= params.maxSpeed / speed;
        p.vy *= params.maxSpeed / speed;
    }
    p.x = wrap(p.x + p.vx * TickDt, WorldWidth);
    p.y = wrap(p.y + p.vy * TickDt, WorldHeight);
    return p;
}

template<class Neighbours>
std::vector<Particle> step(const std::vector<Particle>& particles, const Parameters& params, ResourceField* resources, Neighbours neighbours) {
    std::vector<Perception> perception(particles.size());
    const auto cells=indexCells(particles,params.structure);
    const auto social=params.pursuit>0 ? aggregateSocial(particles) : SocialField{};
    if (params.morphogenesis) for (std::size_t i=0;i<particles.size();++i) {
        const auto& p=particles[i]; auto& s=perception[i];
        const float m=params.ecology ? p.biomass : 1;
        s={m,m*p.activator,m*p.inhibitor,m,0,0,m*p.polarityX,m*p.polarityY};
        float nearWeight=m;
        neighbours(i,[&](std::size_t j) { if (i!=j) sense(p,particles[j],params,s,nearWeight); });
        s.activator/=nearWeight; s.inhibitor/=s.weight;
        s.polarityX/=s.weight; s.polarityY/=s.weight;
        if (params.pursuit>0) {
            const auto signal=sampleSocial(social,p);
            s.chaseX=signal.x; s.chaseY=signal.y; s.foreignWeight=signal.weight;
        }
    }
    auto transported=particles;
    for (std::size_t i=0;i<particles.size();++i) {
        auto& p=transported[i]; p.energyFlux=0;
        if (params.sharingRate>0) neighbours(i,[&](std::size_t j) {
            if (i==j) return;
            const float weight=transportWeight(particles[i],particles[j],params);
            const float degree=std::max({1.0f,perception[i].conductance,perception[j].conductance});
            p.energyFlux+=params.sharingRate*weight/degree*(particles[j].energy-particles[i].energy);
        });
        p.energy+=TickDt*p.energyFlux;
    }
    if (params.energyEnabled) {
        if (!resources) throw std::invalid_argument("energy simulation requires persistent resource state");
        allocateResources(transported,params,*resources);
    }
    auto result=transported;
    for (std::size_t i=0;i<particles.size();++i) {
        float ax=0,ay=0;
        neighbours(i,[&](std::size_t j) { if (i!=j) accumulate(particles[i],particles[j],params,ax,ay,perception[i],perception[j]); });
        Particle p=transported[i];
        const auto food=resources && params.energyEnabled ? sampleFood(*resources,p.x,p.y,params.vegetation) : FoodSample{.5f,0,0};
        const auto neural=proposeController(p,perception[i],params,food);
        if (params.structure) updateStructure(p,cells,params,ax,ay);
        if (neuralActive(p,params)) { p.neuralActions=neural.actions; p.neuralRoles=neural.roles; }
        p.intake=p.growth=p.food=p.foraging=0;
        const float effort=params.differentiation ? .15f+2.55f*p.movement : 1;
        const float pursuit=params.pursuit*(.5f+.5f*traits(p.genome).motility)*effort;
        const float chaseX=pursuit*perception[i].chaseX,chaseY=pursuit*perception[i].chaseY;
        if (params.energyEnabled) metabolize(p,params,(*resources)[resourceIndex(p.x,p.y)],std::hypot(chaseX,chaseY));
        commitController(p,params,neural);
        ax+=p.activity*chaseX; ay+=p.activity*chaseY;
        if (params.morphogenesis) {
            p=develop(p,perception[i],params,food);
            // The old allocation paid this tick's work; the new allocation takes
            // effect on the next tick, keeping propulsion and its bill aligned.
            const float work=(params.energyEnabled ? p.activity : 1)*
                (params.differentiation ? .15f+2.55f*p.movement : 1);
            const float motility=params.motility*(params.ecology ? .1f+2*traits(p.genome).motility : 1)*neuralMotor(p,params);
            const float drive=params.structure && !params.active ? 1.0f : p.activator;
            ax+=work*motility*drive*p.polarityX;
            ay+=work*motility*drive*p.polarityY;
            differentiate(p,params,food);
        }
        grow(p,params);
        result[i]=integrate(p,params,ax,ay);
    }
    return result;
}
}

std::vector<Particle> referenceStep(const std::vector<Particle>& particles, const Parameters& params, ResourceField* resources) {
    validateParameters(params);
    validateParticles(particles,params.ecology);
    return step(particles,params,resources,[&](std::size_t, auto visit) { for (std::size_t j=0;j<particles.size();++j) visit(j); });
}

std::vector<Particle> gridStep(const std::vector<Particle>& particles, const Parameters& params, ResourceField* resources) {
    validateParameters(params);
    validateParticles(particles,params.ecology);
    const int nx = static_cast<int>(WorldWidth / params.radius);
    const int ny = static_cast<int>(WorldHeight / params.radius);
    std::vector<int> heads(nx * ny, -1), next(particles.size(), -1);
    const auto cellX = [nx](float x) { return std::min(nx - 1, static_cast<int>(x / WorldWidth * nx)); };
    const auto cellY = [ny](float y) { return std::min(ny - 1, static_cast<int>(y / WorldHeight * ny)); };
    for (std::size_t i = 0; i < particles.size(); ++i) {
        const int cell = cellX(particles[i].x) + nx * cellY(particles[i].y);
        next[i] = heads[cell];
        heads[cell] = static_cast<int>(i);
    }
    return step(particles,params,resources,[&](std::size_t i, auto visit) {
        const auto& p = particles[i];
        const int cx = cellX(p.x), cy = cellY(p.y);
        for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx)
                for (int j = heads[(cx + dx + nx) % nx + nx * ((cy + dy + ny) % ny)]; j != -1; j = next[j])
                    visit(static_cast<std::size_t>(j));
    });
}

std::vector<Particle> exciseDisk(const std::vector<Particle>& particles, float x, float y, float radius) {
    validateParticles(particles);
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(radius) || radius<=0 || radius>80)
        throw std::invalid_argument("invalid wound geometry");
    std::vector<Particle> result;
    for (const auto& p : particles) {
        const float dx=displacement(p.x-x,WorldWidth),dy=displacement(p.y-y,WorldHeight);
        if (dx*dx+dy*dy>=radius*radius) result.push_back(p);
    }
    if (result.empty()) throw std::invalid_argument("wound would remove every particle");
    return result;
}
} // namespace al
