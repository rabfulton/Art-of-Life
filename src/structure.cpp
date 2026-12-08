#include "model.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace al {
namespace {
constexpr float Pi=3.14159265359f;
float angleDelta(float a) { return a-std::floor(a/(2*Pi)+.5f)*(2*Pi); }
struct Edge { const Particle* cell{}; float x{},y{},length{},angle{}; };
Edge edge(const Particle& p,unsigned slot,const CellIndex& cells,const Parameters& params) {
    if (p.bonds[slot]==NoCell) return {};
    const auto found=cells.find(p.bonds[slot]);
    if (found==cells.end()) return {};
    const auto& q=*found->second;
    if (std::find(q.bonds.begin(),q.bonds.end(),p.id)==q.bonds.end()) return {};
    const float dx=displacement(q.x-p.x,WorldWidth),dy=displacement(q.y-p.y,WorldHeight),d=std::hypot(dx,dy);
    if (d<1e-4f || d>p.bondLengths[slot]*params.bondBreak) return {};
    return {&q,dx/d,dy/d,d,std::atan2(dy,dx)};
}
}
CellIndex indexCells(const std::vector<Particle>& particles,bool enabled) {
    CellIndex cells;
    if (enabled) { cells.reserve(particles.size()); for (const auto& p:particles) cells.emplace(p.id,&p); }
    return cells;
}
unsigned bondDegree(const Particle& p) {
    return static_cast<unsigned>(std::count_if(p.bonds.begin(),p.bonds.end(),[](auto id){return id!=NoCell;}));
}
void connectCells(Particle& a,Particle& b) {
    const auto ai=std::find(a.bonds.begin(),a.bonds.end(),NoCell),bi=std::find(b.bonds.begin(),b.bonds.end(),NoCell);
    if (ai==a.bonds.end() || bi==b.bonds.end() || a.id==b.id || std::find(a.bonds.begin(),a.bonds.end(),b.id)!=a.bonds.end())
        throw std::invalid_argument("invalid or full structural connection");
    const float dx=displacement(b.x-a.x,WorldWidth),dy=displacement(b.y-a.y,WorldHeight),d=std::hypot(dx,dy);
    if (d<.1f || d>80) throw std::invalid_argument("invalid structural rest length");
    const auto as=ai-a.bonds.begin(),bs=bi-b.bonds.begin();
    *ai=b.id; *bi=a.id; a.bondLengths[as]=b.bondLengths[bs]=d;
    a.bondAngles[as]=angleDelta(std::atan2(dy,dx)-a.bondFrame);
    b.bondAngles[bs]=angleDelta(std::atan2(-dy,-dx)-b.bondFrame);
    a.bondCount=static_cast<float>(bondDegree(a)); b.bondCount=static_cast<float>(bondDegree(b));
}
float growthHeading(const Particle& p,bool neural) {
    float sx=0,sy=0,first=0; unsigned degree=0;
    for (unsigned i=0;i<BondSlots;++i) if (p.bonds[i]!=NoCell) {
        sx+=std::cos(p.bondAngles[i]); sy+=std::sin(p.bondAngles[i]); first=p.bondAngles[i]; ++degree;
    }
    if (!degree) return std::atan2(p.polarityY,p.polarityX);
    const float bend=.35f*(traits(p.genome).elongation-.5f)+(neural ? 1.04719755f*p.neuralActions[3] : 0);
    if (degree==1) return p.bondFrame+first+Pi+bend;
    if (std::hypot(sx,sy)<.05f) return p.bondFrame+first+(p.id&1 ? .5f*Pi : -.5f*Pi)+(neural ? 1.04719755f*p.neuralActions[3] : 0);
    return p.bondFrame+std::atan2(-sy,-sx)+(neural ? 1.04719755f*p.neuralActions[3] : 0);
}
void attachDaughter(Particle& p,Particle& child,bool neural) {
    const float heading=growthHeading(p,neural),dx=2.5f*std::cos(heading),dy=2.5f*std::sin(heading);
    child.bonds.fill(NoCell); child.bondLengths.fill(0); child.bondAngles.fill(0);
    child.bondStrain=child.bondCount=0;
    child.x=wrap(p.x+dx,WorldWidth); child.y=wrap(p.y+dy,WorldHeight);
    p.x=wrap(p.x-dx,WorldWidth); p.y=wrap(p.y-dy,WorldHeight);
    connectCells(p,child);
}
StructuralForce structuralForce(const Particle& p,const CellIndex& cells,const Parameters& params) {
    StructuralForce result; std::array<Edge,BondSlots> edges{}; float cx=0,cy=0;
    for (unsigned i=0;i<BondSlots;++i) {
        const auto e=edge(p,i,cells,params); edges[i]=e;
        if (!e.cell) continue;
        const float target=p.bondLengths[i]*(1-params.contraction*.5f*(p.tension+e.cell->tension));
        const float f=params.bondStrength*(e.length-target);
        result.x+=f*e.x; result.y+=f*e.y;
        result.strain+=std::abs(e.length/p.bondLengths[i]-1); ++result.degree;
        cx+=std::cos(e.angle-p.bondAngles[i]); cy+=std::sin(e.angle-p.bondAngles[i]);
    }
    result.frame=result.degree ? std::atan2(cy,cx) : p.bondFrame;
    if (result.degree) result.strain/=result.degree;
    // Gather the negative gradient of 1/2*k*(angle-rest_angle)^2.
    // A cell receives terms both as hinge centre and as a hinge endpoint.
    for (unsigned a=0;a<BondSlots;++a) if (edges[a].cell) {
        const auto& u=edges[a];
        for (unsigned b=a+1;b<BondSlots;++b) if (edges[b].cell) {
            const auto& v=edges[b];
            const float f=params.bendStrength*angleDelta(v.angle-u.angle-(p.bondAngles[b]-p.bondAngles[a]));
            result.x+=f*(-v.y/v.length+u.y/u.length);
            result.y+=f*(v.x/v.length-u.x/u.length);
        }
        const auto& q=*u.cell;
        const auto back=std::find(q.bonds.begin(),q.bonds.end(),p.id)-q.bonds.begin();
        for (unsigned b=0;b<BondSlots;++b) if (b!=back) {
            const auto v=edge(q,b,cells,params);
            if (!v.cell) continue;
            const float f=params.bendStrength*angleDelta((u.angle+Pi)-v.angle-(q.bondAngles[back]-q.bondAngles[b]));
            result.x-=f*u.y/u.length; result.y+=f*u.x/u.length;
        }
    }
    return result;
}
void updateStructure(Particle& p,const CellIndex& cells,const Parameters& params,float& ax,float& ay) {
    const auto f=structuralForce(p,cells,params); ax+=f.x; ay+=f.y;
    for (unsigned i=0;i<BondSlots;++i) if (p.bonds[i]!=NoCell && !edge(p,i,cells,params).cell) {
        p.bonds[i]=NoCell; p.bondLengths[i]=p.bondAngles[i]=0;
    }
    p.bondFrame=f.frame; p.bondStrain=f.strain; p.bondCount=static_cast<float>(f.degree);
}
std::vector<Particle> seedTissue(std::uint32_t count,std::uint32_t seed,unsigned founderSize) {
    if (!founderSize || founderSize>128) throw std::invalid_argument("founder size must be 1..128 cells");
    auto cells=seedEcosystem(count,seed); std::uint32_t rng=seed^0x17e4bc31u;
    const auto random=[&]() { rng=rng*1664525u+1013904223u; return (rng>>8)/16777216.0f; };
    for (unsigned begin=0;begin<count;begin+=founderSize) {
        const auto n=std::min(founderSize,count-begin); const auto family=(begin/founderSize)%SpeciesCount;
        const auto genome=cells[begin].genome;
        const float x=random()*WorldWidth,y=random()*WorldHeight,heading=random()*2*Pi;
        cells[begin].x=x; cells[begin].y=y; std::vector<unsigned> tips{begin};
        for (unsigned j=0;j<n;++j) {
            auto& p=cells[begin+j]; p.species=family; p.genome=genome;
            p.organism=cells[begin].id; p.germline=j==0;
            p.polarityX=std::cos(heading); p.polarityY=std::sin(heading);
            if (!j) continue;
            const unsigned chosen=static_cast<unsigned>(random()*tips.size()),parent=tips[chosen];
            auto& q=cells[parent]; const float a=growthHeading(q);
            p.x=wrap(q.x+5*std::cos(a),WorldWidth); p.y=wrap(q.y+5*std::sin(a),WorldHeight);
            connectCells(q,p);
            if (bondDegree(q)>=3 || random()>.18f) tips.erase(tips.begin()+chosen);
            tips.push_back(begin+j);
        }
    }
    return cells;
}
} // namespace al
