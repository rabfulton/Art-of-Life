#include "model.hpp"
#include <algorithm>
#include <cmath>

namespace al {
SocialField aggregateSocial(const std::vector<Particle>& particles) {
    SocialField field{};
    for (const auto& p:particles) {
        const unsigned x=std::min(63u,static_cast<unsigned>(p.x/16)),y=std::min(39u,static_cast<unsigned>(p.y/16));
        auto& c=field[(x+y*ResourceWidth)*SpeciesCount+p.species];
        const auto weight=static_cast<unsigned>(std::max(1.0f,std::floor(p.biomass*16+.5f)));
        c.weight+=weight;
        c.momentX+=static_cast<unsigned>((p.x-x*16)*32)*weight;
        c.momentY+=static_cast<unsigned>((p.y-y*16)*32)*weight;
        ++c.count;
    }
    return field;
}
SocialSignal sampleSocial(const SocialField& field,const Particle& p) {
    SocialSignal result;
    const int cx=static_cast<int>(p.x/16),cy=static_cast<int>(p.y/16);
    for (int y=-4;y<=4;++y) for (int x=-4;x<=4;++x) {
        const unsigned gx=(cx+x+64)%64,gy=(cy+y+40)%40;
        for (unsigned direction=0;direction<2;++direction) {
            const unsigned family=(p.species+(direction==0 ? 1 : 3))%SpeciesCount;
            const auto& c=field[(gx+gy*ResourceWidth)*SpeciesCount+family];
            if (!c.weight) continue;
            const float dx=displacement(gx*16+c.momentX/(32.0f*c.weight)-p.x,WorldWidth);
            const float dy=displacement(gy*16+c.momentY/(32.0f*c.weight)-p.y,WorldHeight);
            const float distance=std::hypot(dx,dy),r=distance/SocialRadius;
            if (r>=1 || distance<1e-4f) continue;
            const float w=(1-r)*(1-r)*(c.weight/16.0f),preference=direction==0 ? 1.0f : -.8f;
            result.x+=preference*w*dx/distance; result.y+=preference*w*dy/distance; result.weight+=w;
        }
    }
    result.x/=4+result.weight; result.y/=4+result.weight;
    return result;
}
} // namespace al
