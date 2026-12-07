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
ResourceField seedResources() {
    ResourceField field;
    for (unsigned y=0;y<ResourceHeight;++y) for (unsigned x=0;x<ResourceWidth;++x)
        field[x+y*ResourceWidth].supply=.15f+.85f*(.5f+.5f*std::cos((x+.5f)/ResourceWidth*6.283185307f)*std::sin((y+.5f)/ResourceHeight*6.283185307f));
    return field;
}
unsigned resourceIndex(float x, float y) {
    return std::min(ResourceWidth-1,static_cast<unsigned>(wrap(x,WorldWidth)/WorldWidth*ResourceWidth))+
        ResourceWidth*std::min(ResourceHeight-1,static_cast<unsigned>(wrap(y,WorldHeight)/WorldHeight*ResourceHeight));
}
void validateResources(const ResourceField& field) {
    for (const auto& c : field) if (!std::isfinite(c.fuel) || c.fuel<0 || c.fuel>ResourceCapacity ||
        !std::isfinite(c.supply) || c.supply<0 || c.supply>1 || !std::isfinite(c.detritus) || c.detritus<0 ||
        !std::isfinite(c.allocation) || c.allocation<0 || c.allocation>1 || !std::isfinite(c.injected) || c.injected<0)
        throw std::invalid_argument("invalid nutrient, detritus or allocation state");
}
FoodSample sampleFood(const ResourceField& field, float x, float y) {
    // Bilinear sampling at cell centres gives continuous sensing while uptake
    // retains the existing conservative, discrete cell allocation.
    const float gx=wrap(x,WorldWidth)/WorldWidth*ResourceWidth-.5f;
    const float gy=wrap(y,WorldHeight)/WorldHeight*ResourceHeight-.5f;
    const int ix=static_cast<int>(std::floor(gx)), iy=static_cast<int>(std::floor(gy));
    const float tx=gx-ix, ty=gy-iy;
    const auto fuel=[&](int cx,int cy) {
        return field[(cx+static_cast<int>(ResourceWidth))%ResourceWidth+
            ((cy+static_cast<int>(ResourceHeight))%ResourceHeight)*ResourceWidth].fuel/ResourceCapacity;
    };
    const float a=fuel(ix,iy),b=fuel(ix+1,iy),c=fuel(ix,iy+1),d=fuel(ix+1,iy+1);
    return {(a+(b-a)*tx)*(1-ty)+(c+(d-c)*tx)*ty,
        (b-a)*(1-ty)+(d-c)*ty,(c-a)*(1-tx)+(d-b)*tx};
}
std::uint32_t energyDemand(const Particle& p, const Parameters& params) {
    const float surface=params.ecology ? std::sqrt(p.biomass)*(.7f+.9f*traits(p.genome).metabolism) : 1;
    const float feeding=params.differentiation ? (.2f+2.6f*p.feeding)*(.25f+.75f*p.membrane) : .6f+.4f*p.membrane;
    const float wanted=std::min(1-p.energy,params.uptakeRate*surface*TickDt*feeding);
    return static_cast<std::uint32_t>(std::max(0.0f,std::floor(wanted*DemandScale)));
}
void allocateResources(const std::vector<Particle>& particles, const Parameters& params, ResourceField& field) {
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
    for (const auto& p : particles) field[resourceIndex(p.x,p.y)].demand+=energyDemand(p,params);
    for (auto& cell : field) {
        const float demand=cell.demand/DemandScale;
        const float taken=std::min(cell.fuel,demand);
        cell.allocation=demand>0 ? paidFraction(taken,demand) : 0;
        cell.fuel=std::max(0.0f,cell.fuel-taken);
    }
}
EnergyBudget metabolize(Particle& p, const Parameters& params, const ResourceCell& cell) {
    EnergyBudget budget;
    budget.uptake=energyDemand(p,params)/DemandScale*cell.allocation;
    float available=std::min(1.0f,p.energy+budget.uptake);
    const auto g=traits(p.genome);
    const float maintenance=params.maintenance*TickDt*(params.ecology ? p.biomass*(.6f+1.3f*g.metabolism) : 1);
    budget.maintenance=std::min(available,maintenance); available-=budget.maintenance;
    const float chemical=params.signals ? (p.activator*p.activator+p.inhibitor*p.inhibitor) : 0;
    const float effort=params.differentiation ? .15f+2.55f*p.movement : 1;
    const float motility=params.motility*(params.ecology ? .1f+2*g.motility : 1)*effort;
    const float specialization=params.differentiation ? params.maintenance*.4f*p.biomass*(p.feeding+.5f*supportEffort(p)) : 0;
    const float work=TickDt*(params.signalCost*(.5f+chemical)+params.motionCost*((p.vx*p.vx+p.vy*p.vy)/(params.maxSpeed*params.maxSpeed)+motility+params.contraction*p.activator*p.activator)+specialization);
    budget.work=std::min(available,work); available-=budget.work;
    p.activity=std::clamp(paidFraction(budget.maintenance,maintenance)*paidFraction(budget.work,work),0.0f,1.0f);
    p.energy=std::clamp(available,0.0f,1.0f);
    return budget;
}
} // namespace al
