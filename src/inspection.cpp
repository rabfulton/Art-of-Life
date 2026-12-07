#include "inspection.hpp"
#include <algorithm>
#include <cmath>
#include <numeric>
#include <stdexcept>

namespace al {
void Inspection::clear() { particles_.clear(); roots_.clear(); bodies_.clear(); heads_.clear(); next_.clear(); nx_=ny_=0; tick_=0; }
void Inspection::update(std::vector<Particle> particles, std::uint64_t tick, float radius, std::stop_token stop,bool structural) {
    if (stop.stop_requested()) return;
    validateParticles(particles,true);
    if (!std::isfinite(radius) || radius<1 || radius>80) throw std::invalid_argument("invalid body connection radius");
    const unsigned nx=static_cast<unsigned>(WorldWidth/radius),ny=static_cast<unsigned>(WorldHeight/radius);
    std::vector<int> heads(nx*ny,-1),next(particles.size(),-1);
    std::vector<unsigned> parent(particles.size());
    std::iota(parent.begin(),parent.end(),0);
    const auto find=[&](unsigned i) {
        while (parent[i]!=i) { parent[i]=parent[parent[i]]; i=parent[i]; }
        return i;
    };
    const auto cell=[&](const Particle& p) {
        return std::array<unsigned,2>{std::min(nx-1,static_cast<unsigned>(p.x/WorldWidth*nx)),std::min(ny-1,static_cast<unsigned>(p.y/WorldHeight*ny))};
    };
    for (unsigned i=0;i<particles.size();++i) {
        const auto c=cell(particles[i]); const auto key=c[0]+c[1]*nx;
        next[i]=heads[key]; heads[key]=static_cast<int>(i);
    }
    if (structural) {
        std::unordered_map<std::uint32_t,unsigned> ids;
        for (unsigned i=0;i<particles.size();++i) ids.emplace(particles[i].id,i);
        for (unsigned i=0;i<particles.size();++i) {
            if (stop.stop_requested()) return;
            for (auto id:particles[i].bonds) {
                const auto found=ids.find(id);
                if (found==ids.end()) continue;
                const auto a=find(i),b=find(found->second);
                if (a!=b) parent[std::max(a,b)]=std::min(a,b);
            }
        }
    }
    std::uint64_t candidates=0;
    if (!structural) for (unsigned i=0;i<particles.size();++i) {
        if (stop.stop_requested()) return;
        const auto c=cell(particles[i]);
        for (int y=-1;y<=1;++y) for (int x=-1;x<=1;++x) {
            const auto cx=(static_cast<int>(c[0])+x+static_cast<int>(nx))%static_cast<int>(nx);
            const auto cy=(static_cast<int>(c[1])+y+static_cast<int>(ny))%static_cast<int>(ny);
            for (int j=heads[cx+cy*nx];j>=0;j=next[j]) if (static_cast<unsigned>(j)>i) {
                if (((++candidates)&4095)==0 && stop.stop_requested()) return;
                const float dx=displacement(particles[i].x-particles[j].x,WorldWidth),dy=displacement(particles[i].y-particles[j].y,WorldHeight);
                if (dx*dx+dy*dy<=radius*radius) {
                    const auto a=find(i),b=find(static_cast<unsigned>(j));
                    if (a!=b) parent[std::max(a,b)]=std::min(a,b);
                }
            }
        }
    }
    std::vector<BodyStats> bodies(particles.size());
    struct Geometry { float originX{},originY{}; double x{},y{},r2{}; };
    std::vector<Geometry> geometry(particles.size());
    for (unsigned i=0;i<particles.size();++i) {
        const auto& p=particles[i]; const auto root=find(i); parent[i]=root;
        auto& b=bodies[root];
        auto& g=geometry[root];
        if (!b.patches) { g.originX=p.x; g.originY=p.y; }
        const double dx=displacement(p.x-g.originX,WorldWidth),dy=displacement(p.y-g.originY,WorldHeight);
        g.x+=dx*p.biomass; g.y+=dy*p.biomass; g.r2+=(dx*dx+dy*dy)*p.biomass;
        b.id=b.patches ? std::min(b.id,p.id) : p.id;
        ++b.patches; b.boundary+=p.membrane>.7f;
        b.totalEnergy+=p.energy; b.minEnergy=std::min(b.minEnergy,p.energy); b.maxEnergy=std::max(b.maxEnergy,p.energy);
        b.activity+=p.activity; b.speed+=std::hypot(p.vx,p.vy); b.density+=p.density;
        b.activator+=p.activator; b.inhibitor+=p.inhibitor;
        b.biomass+=p.biomass;
        b.feeding+=p.feeding; b.movement+=p.movement;
        b.feedingVariance+=p.feeding*p.feeding; b.movementVariance+=p.movement*p.movement;
        b.meanAbsFlux+=std::abs(p.energyFlux);
        b.intake+=p.intake; b.growth+=p.growth; b.food+=p.food;
    }
    for (unsigned i=0;i<bodies.size();++i) if (auto& b=bodies[i]; b.patches) {
        b.activity/=b.patches; b.speed/=b.patches; b.density/=b.patches; b.activator/=b.patches; b.inhibitor/=b.patches;
        b.feeding/=b.patches; b.movement/=b.patches; b.meanAbsFlux/=b.patches;
        b.feedingVariance=std::max(0.0f,b.feedingVariance/b.patches-b.feeding*b.feeding);
        b.movementVariance=std::max(0.0f,b.movementVariance/b.patches-b.movement*b.movement);
        const auto& g=geometry[i];
        b.radius=static_cast<float>(std::sqrt(std::max(0.0,g.r2/b.biomass-(g.x*g.x+g.y*g.y)/(b.biomass*b.biomass))));
        b.food/=b.patches;
    }
    particles_=std::move(particles); roots_=std::move(parent); bodies_=std::move(bodies); tick_=tick;
    heads_=std::move(heads); next_=std::move(next); nx_=nx; ny_=ny;
}
std::optional<InspectionResult> Inspection::hover(float x, float y, float radius) const {
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(radius) || radius<=0) return {};
    float best=radius*radius;
    std::optional<unsigned> selected;
    if (!nx_ || !ny_) return {};
    const int cx=std::min(nx_-1,static_cast<unsigned>(wrap(x,WorldWidth)/WorldWidth*nx_));
    const int cy=std::min(ny_-1,static_cast<unsigned>(wrap(y,WorldHeight)/WorldHeight*ny_));
    const int rx=static_cast<int>(std::min(static_cast<float>(nx_),std::ceil(radius/WorldWidth*nx_)));
    const int ry=static_cast<int>(std::min(static_cast<float>(ny_),std::ceil(radius/WorldHeight*ny_)));
    const int countX=std::min(static_cast<int>(nx_),2*rx+1),countY=std::min(static_cast<int>(ny_),2*ry+1);
    for (int gy=0;gy<countY;++gy) for (int gx=0;gx<countX;++gx) {
        const int ix=(cx-rx+gx+static_cast<int>(nx_))%static_cast<int>(nx_);
        const int iy=(cy-ry+gy+static_cast<int>(ny_))%static_cast<int>(ny_);
        for (int node=heads_[ix+iy*nx_];node>=0;node=next_[node]) {
            const auto i=static_cast<unsigned>(node);
            const float dx=displacement(particles_[i].x-x,WorldWidth),dy=displacement(particles_[i].y-y,WorldHeight);
            const float d=dx*dx+dy*dy;
            if (d<best || (d==best && (!selected || particles_[i].id<particles_[*selected].id))) { best=d; selected=i; }
        }
    }
    if (!selected) return {};
    return InspectionResult{particles_[*selected],bodies_[roots_[*selected]],tick_};
}
} // namespace al
