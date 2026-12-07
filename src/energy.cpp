#include "model.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace al {
namespace {
float paidFraction(float paid, float requested) {
    // Full payment is exactly one, independent of division/reciprocal accuracy.
    if (requested<=0 || paid>=requested) return 1;
    return std::clamp(paid/requested,0.0f,1.0f);
}
}
ResourceField seedResources(bool vegetation,std::uint32_t seed) {
    ResourceField field;
    std::uint32_t state=seed^0x6ac690c5u;
    std::array<float,5> phase{};
    for (auto& p:phase) { state=state*1664525u+1013904223u; p=(state>>8)*(6.283185307f/16777216.0f); }
    for (unsigned y=0;y<ResourceHeight;++y) for (unsigned x=0;x<ResourceWidth;++x) {
        field[x+y*ResourceWidth].supply=.15f+.85f*(.5f+.5f*std::cos((x+.5f)/ResourceWidth*6.283185307f)*std::sin((y+.5f)/ResourceHeight*6.283185307f));
        if (vegetation) {
            const float u=(x+.5f)/ResourceWidth*6.283185307f,v=(y+.5f)/ResourceHeight*6.283185307f;
            const float n=.5f+.23f*std::sin(u+phase[0])*std::cos(2*v+phase[1])
                +.2f*std::sin(3*u+phase[2])*std::sin(v+phase[3])+.12f*std::cos(4*(u+v)+phase[4]);
            const float t=std::clamp((n-.42f)*3.0f,0.0f,1.0f);
            field[x+y*ResourceWidth].plants=PlantCapacity*.85f*t*t*(3-2*t);
        }
    }
    return field;
}
unsigned resourceIndex(float x, float y) {
    return std::min(ResourceWidth-1,static_cast<unsigned>(wrap(x,WorldWidth)/WorldWidth*ResourceWidth))+
        ResourceWidth*std::min(ResourceHeight-1,static_cast<unsigned>(wrap(y,WorldHeight)/WorldHeight*ResourceHeight));
}
void validateResources(const ResourceField& field) {
    for (const auto& c : field) if (!std::isfinite(c.fuel) || c.fuel<0 || c.fuel>ResourceCapacity ||
        !std::isfinite(c.supply) || c.supply<0 || c.supply>1 || !std::isfinite(c.detritus) || c.detritus<0 ||
        !std::isfinite(c.allocation) || c.allocation<0 || c.allocation>1 || !std::isfinite(c.injected) || c.injected<0 ||
        !std::isfinite(c.plants) || c.plants<0 || c.plants>PlantCapacity || !std::isfinite(c.grazed) || c.grazed<0 ||
        !std::isfinite(c.produced) || c.produced<0)
        throw std::invalid_argument("invalid nutrient, detritus or allocation state");
}
FoodSample sampleFood(const ResourceField& field, float x, float y,bool vegetation) {
    // Bilinear sampling at cell centres gives continuous sensing while uptake
    // retains the existing conservative, discrete cell allocation.
    const float gx=wrap(x,WorldWidth)/WorldWidth*ResourceWidth-.5f;
    const float gy=wrap(y,WorldHeight)/WorldHeight*ResourceHeight-.5f;
    const int ix=static_cast<int>(std::floor(gx)), iy=static_cast<int>(std::floor(gy));
    const float tx=gx-ix, ty=gy-iy;
    const auto fuel=[&](int cx,int cy) {
        const auto& c=field[(cx+static_cast<int>(ResourceWidth))%ResourceWidth+
            ((cy+static_cast<int>(ResourceHeight))%ResourceHeight)*ResourceWidth];
        return vegetation ? c.plants/PlantCapacity : c.fuel/ResourceCapacity;
    };
    const float a=fuel(ix,iy),b=fuel(ix+1,iy),c=fuel(ix,iy+1),d=fuel(ix+1,iy+1);
    FoodSample result{(a+(b-a)*tx)*(1-ty)+(c+(d-c)*tx)*ty,
        (b-a)*(1-ty)+(d-c)*ty,(c-a)*(1-tx)+(d-b)*tx};
    if (vegetation) {
        const auto at=[&](float px,float py) {
            const float sx=wrap(px,WorldWidth)/16-.5f,sy=wrap(py,WorldHeight)/16-.5f;
            const int ix=static_cast<int>(std::floor(sx)),iy=static_cast<int>(std::floor(sy));
            const float fx=sx-ix,fy=sy-iy;
            return (fuel(ix,iy)*(1-fx)+fuel(ix+1,iy)*fx)*(1-fy)+
                (fuel(ix,iy+1)*(1-fx)+fuel(ix+1,iy+1)*fx)*fy;
        };
        result.gradientX=at(x+FoodSenseRadius,y)-at(x-FoodSenseRadius,y);
        result.gradientY=at(x,y+FoodSenseRadius)-at(x,y-FoodSenseRadius);
    }
    return result;
}
std::uint32_t energyDemand(const Particle& p, const Parameters& params) {
    const float surface=params.ecology ? std::sqrt(p.biomass)*(.7f+.9f*traits(p.genome).metabolism) : 1;
    const float feeding=params.differentiation ? (.2f+2.6f*p.feeding)*(.25f+.75f*p.membrane) : .6f+.4f*p.membrane;
    const float wanted=std::min(1-p.energy,params.uptakeRate*surface*TickDt*feeding);
    return static_cast<std::uint32_t>(std::max(0.0f,std::floor(wanted*DemandScale)));
}
void advanceResources(const Parameters& params,ResourceField& field) {
    validateResources(field);
    for (auto& cell : field) {
        if (!std::isfinite(cell.fuel) || cell.fuel<0 || cell.fuel>ResourceCapacity || !std::isfinite(cell.supply) || cell.supply<0 || cell.supply>1)
            throw std::invalid_argument("invalid resource field");
        cell.detritus+=cell.recycled/RecycleScale+cell.recycledFine/FineRecycleScale;
        cell.recycled=0; cell.recycledFine=0;
        const float mineral=std::min({cell.detritus,ResourceCapacity-cell.fuel,params.mineralization*TickDt});
        cell.detritus-=mineral; cell.fuel+=mineral;
        const float added=std::min(ResourceCapacity-cell.fuel,params.feedRate*TickDt*cell.supply);
        cell.fuel+=added; cell.injected+=added;
        cell.demand=0; cell.allocation=0;
    }
    if (params.vegetation) {
        const auto before=field;
        for (unsigned y=0;y<ResourceHeight;++y) for (unsigned x=0;x<ResourceWidth;++x) {
            const auto index=x+y*ResourceWidth; auto& cell=field[index];
            const auto plant=[&](unsigned cx,unsigned cy) { return before[cx+cy*ResourceWidth].plants; };
            const float neighbors=plant((x+1)%ResourceWidth,y)+plant((x+ResourceWidth-1)%ResourceWidth,y)
                +plant(x,(y+1)%ResourceHeight)+plant(x,(y+ResourceHeight-1)%ResourceHeight);
            cell.plants+=params.plantSpread*TickDt*(neighbors-4*cell.plants);
            const float growth=std::min({cell.fuel,PlantCapacity-cell.plants,
                params.plantGrowth*TickDt*cell.supply*cell.plants*(1-cell.plants/PlantCapacity)});
            cell.plants+=growth; cell.fuel-=growth; cell.produced+=growth;
        }
    }
}
void allocateResources(const std::vector<Particle>& particles, const Parameters& params, ResourceField& field) {
    advanceResources(params,field);
    for (const auto& p : particles) field[resourceIndex(p.x,p.y)].demand+=energyDemand(p,params);
    for (auto& cell : field) {
        const float demand=cell.demand/DemandScale;
        auto& food=params.vegetation ? cell.plants : cell.fuel;
        const float available=std::max(0.0f,food-(params.vegetation ? params.plantRefuge : 0));
        const float taken=std::min(available,demand);
        cell.allocation=demand>0 ? paidFraction(taken,demand) : 0;
        food=std::max(0.0f,food-taken); cell.grazed+=taken;
    }
}
EnergyBudget metabolize(Particle& p, const Parameters& params, const ResourceCell& cell,float pursuitEffort) {
    EnergyBudget budget;
    budget.uptake=energyDemand(p,params)/DemandScale*cell.allocation;
    p.intake=budget.uptake/TickDt;
    float available=std::min(1.0f,p.energy+budget.uptake);
    const auto g=traits(p.genome);
    const float maintenance=params.maintenance*TickDt*(params.ecology ? p.biomass*(.6f+1.3f*g.metabolism) : 1);
    budget.maintenance=std::min(available,maintenance); available-=budget.maintenance;
    const float chemical=params.signals ? (p.activator*p.activator+p.inhibitor*p.inhibitor) : 0;
    const float effort=params.differentiation ? .15f+2.55f*p.movement : 1;
    const float motility=params.motility*(params.ecology ? .1f+2*g.motility : 1)*effort*neuralMotor(p,params);
    const float specialization=params.differentiation ? params.maintenance*.4f*p.biomass*(p.feeding+.5f*supportEffort(p)) : 0;
    const float contraction=neuralActive(p,params) ? .5f*(1+p.neuralActions[2]) : p.activator;
    const float work=TickDt*(params.signalCost*(.5f+chemical)+params.motionCost*((p.vx*p.vx+p.vy*p.vy)/(params.maxSpeed*params.maxSpeed)+motility+pursuitEffort+params.contraction*contraction*contraction)+specialization+(neuralActive(p,params) ? params.neuralCost : 0));
    budget.work=std::min(available,work); available-=budget.work;
    p.activity=std::clamp(paidFraction(budget.maintenance,maintenance)*paidFraction(budget.work,work),0.0f,1.0f);
    p.energy=std::clamp(available,0.0f,1.0f);
    return budget;
}
} // namespace al
