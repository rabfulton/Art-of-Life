#include "model.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
void require(bool condition, const char* message) { if (!condition) throw std::runtime_error(message); }
float error(const std::vector<al::Particle>& a, const std::vector<al::Particle>& b) {
    require(a.size()==b.size(),"particle count changed");
    float maxError=0;
    for (std::size_t i=0;i<a.size();++i) {
        require(a[i].id==b[i].id && a[i].species==b[i].species,"particle identity changed");
        maxError=std::max({maxError,std::abs(al::displacement(a[i].x-b[i].x,al::WorldWidth)),
            std::abs(al::displacement(a[i].y-b[i].y,al::WorldHeight)),std::abs(a[i].vx-b[i].vx),std::abs(a[i].vy-b[i].vy),
            std::abs(a[i].activator-b[i].activator),std::abs(a[i].inhibitor-b[i].inhibitor),std::abs(a[i].membrane-b[i].membrane),
            std::abs(a[i].density-b[i].density),std::abs(a[i].polarityX-b[i].polarityX),std::abs(a[i].polarityY-b[i].polarityY),
            std::abs(a[i].tension-b[i].tension)});
    }
    return maxError;
}
void compare(const std::vector<al::Particle>& state, const al::Parameters& params) {
    auto resourcesA=al::seedResources(),resourcesB=resourcesA;
    const auto all=al::referenceStep(state,params,&resourcesA), grid=al::gridStep(state,params,&resourcesB);
    require(error(all,grid)<0.002f,"spatial grid differs from all-pairs reference");
    al::validateParticles(grid);
}
}
int main() {
    try {
        using namespace al;
        auto state=seedParticles(513,42);
        require(error(state,seedParticles(513,42))==0,"seed is not repeatable");
        require(error(state,seedParticles(513,43))>1,"seed has no effect");
        require(wrap(-2,WorldWidth)==WorldWidth-2 && wrap(WorldWidth,WorldWidth)==0,"periodic wrapping failed");
        require(wrap(-1e-8f,WorldWidth)>=0 && wrap(-1e-8f,WorldWidth)<WorldWidth,"rounding placed a particle outside the periodic world");
        require(displacement(WorldWidth-2,WorldWidth)==-2,"minimum-image displacement failed");
        for (auto preset : {Preset::Membranes,Preset::Pursuit,Preset::Symbiosis,Preset::Protocells,Preset::Filaments}) {
            auto params=parametersFor(preset);
            for (float radius : {4.0f,24.0f,80.0f}) { params.radius=radius; compare(state,params); }
        }
        auto params=parametersFor(Preset::Membranes);
        // Exact seams, cell boundaries, near overlap, and coincident particles.
        state={ {0.01f,0.01f,0,0,0,0,0,0}, {WorldWidth-0.01f,WorldHeight-0.01f,0,0,1,1,0,0},
                {24,24,0,0,2,2,0,0}, {24,24,0,0,3,3,0,0}, {24.0002f,24,0,0,0,4,0,0},
                {WorldWidth-0.01f,0.01f,0,0,2,5,0,0} };
        compare(state,params);
        // More than a fixed-capacity bin could hold, including nonmultiple of 128.
        state=seedParticles(1025,99);
        for (std::size_t i=0;i<state.size();++i) { state[i].x=100+(i%33)*0.08f; state[i].y=100+(i/33)*0.08f; }
        compare(state,params);
        state=seedParticles(129,8);
        for (int i=0;i<400;++i) state=gridStep(state,params);
        validateParticles(state);
        for (const auto& p : state) require(std::hypot(p.vx,p.vy)<=params.maxSpeed+0.001f,"speed bound exceeded");
        params.strength=0; params.friction=0;
        state={ {WorldWidth-0.01f,10,50,0,0,99,0,0} };
        auto next=referenceStep(state,params);
        require(next[0].x<1 && next[0].vx==50 && next[0].id==99,"ballistic seam crossing failed");
        bool rejected=false;
        try { params.radius=std::numeric_limits<float>::quiet_NaN(); validateParameters(params); }
        catch (const std::invalid_argument&) { rejected=true; }
        require(rejected,"NaN parameters accepted");
        rejected=false;
        try { seedParticles(0,0); } catch (const std::invalid_argument&) { rejected=true; }
        require(rejected,"zero particles accepted");
        std::cout<<"PASS: repeatable seeds, periodic seams, all presets, grid equivalence, dense cells, numerical bounds\n";
        return 0;
    } catch (const std::exception& e) { std::cerr<<"FAIL: "<<e.what()<<'\n'; return 1; }
}
