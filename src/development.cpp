#include "model.hpp"
#include <algorithm>
#include <cmath>

namespace al {
RegulatoryTraits regulatoryTraits(std::uint32_t genome) {
    const auto g=traits(genome);
    return {g.elongation,g.motility,g.metabolism,g.adhesion};
}
float supportEffort(const Particle& p) { return std::max(0.0f,1-p.feeding-p.movement); }

float transportWeight(const Particle& p,const Particle& q,const Parameters& params) {
    if (p.species!=q.species || (params.propagules && (p.organism==NoCell || p.organism!=q.organism))) return 0;
    const float dx=displacement(q.x-p.x,WorldWidth),dy=displacement(q.y-p.y,WorldHeight);
    const float r=std::hypot(dx,dy)/(params.radius*.35f);
    if (r>=1) return 0;
    const float structure=params.differentiation ? .3f+.7f*std::sqrt(supportEffort(p)*supportEffort(q)) : 1;
    return (1-r)*(1-r)*structure;
}

void differentiate(Particle& p,const Parameters& params,FoodSample food) {
    if (!params.ecology || !params.differentiation) return;
    if (neuralActive(p,params)) {
        const float f=.05f+.475f*(1+p.neuralRoles[1]),m=.05f+.475f*(1+p.neuralRoles[2]);
        const float rate=std::min(1.0f,TickDt*params.roleResponse*p.activity);
        p.feeding+=rate*(f/(f+m+.5f)-p.feeding); p.movement+=rate*(m/(f+m+.5f)-p.movement);
        return;
    }
    const auto g=regulatoryTraits(p.regulatoryGenome);
    // Four inherited coefficients: feeding bias, movement bias, boundary gain,
    // and chemical gain. The local signals set effort, not a prescribed anatomy.
    const float feed=std::max(.08f,.65f+1.2f*(g.feedingBias-.5f)
        +2.4f*g.boundaryResponse*(p.membrane-.5f)+.45f*(1-p.energy)+.2f*food.concentration);
    const float move=std::max(.08f,.55f+1.2f*(g.movementBias-.5f)
        +2.4f*g.chemicalResponse*(p.activator-p.inhibitor)+.35f*p.energy);
    const float support=.35f+.75f*(1-p.membrane)+.3f*p.inhibitor;
    const float sum=feed+move+support;
    const float rate=std::min(1.0f,TickDt*params.roleResponse*p.activity);
    p.feeding+=rate*(feed/sum-p.feeding);
    p.movement+=rate*(move/sum-p.movement);
}
} // namespace al
