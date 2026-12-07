#include "model.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
void require(bool ok, const char* message) { if (!ok) throw std::runtime_error(message); }
float stateDifference(const al::Particle& a, const al::Particle& b) {
    return std::max({std::abs(a.activator-b.activator),std::abs(a.inhibitor-b.inhibitor),
        std::abs(a.membrane-b.membrane),std::abs(a.density-b.density)});
}
}

int main() {
    using namespace al;
    try {
        auto params=parametersFor(Preset::Protocells);
        // Isolate the material's invariance from an external, spatially varying
        // food field, which intentionally gives position physical meaning.
        params.energyEnabled=false;
        const auto oneStep=[](const auto& input, const auto& parameters) {
            auto field=seedResources(); return referenceStep(input,parameters,&field);
        };
        const auto initial=seedParticles(256,42,true);
        for (const auto& p : initial) require(p.membrane==.5f && p.species==0,"seed has preassigned boundary types");
        const auto first=oneStep(initial,params);
        auto translated=initial, rotated=initial;
        for (auto& p : translated) { p.x=wrap(p.x+731,WorldWidth); p.y=wrap(p.y+491,WorldHeight); }
        // Rotate a compact isolated seed, including its material directors.
        for (auto& p : rotated) {
            const float x=p.x-WorldWidth/2, y=p.y-WorldHeight/2;
            p.x=WorldWidth/2-y; p.y=WorldHeight/2+x;
            const float px=p.polarityX; p.polarityX=-p.polarityY; p.polarityY=px;
        }
        const auto moved=oneStep(translated,params), turned=oneStep(rotated,params);
        for (std::size_t i=0;i<initial.size();++i) {
            require(stateDifference(first[i],moved[i])<.002f,"state depends on world position");
            require(std::abs(first[i].vx-moved[i].vx)<.002f && std::abs(first[i].vy-moved[i].vy)<.002f,"forces depend on world position");
            require(stateDifference(first[i],turned[i])<.002f,"regulation depends on world orientation");
            require(std::abs(first[i].vx-turned[i].vy)<.002f && std::abs(first[i].vy+turned[i].vx)<.002f,"forces are not rotation covariant");
        }
        auto noSignals=params; noSignals.signals=false;
        const auto frozen=oneStep(initial,noSignals);
        for (std::size_t i=0;i<initial.size();++i)
            require(frozen[i].activator==initial[i].activator && frozen[i].inhibitor==initial[i].inhibitor,"signal ablation did not freeze chemistry");
        auto low=initial, high=initial;
        for (auto& p : low) p.activator=.05f;
        for (auto& p : high) p.activator=.95f;
        low=oneStep(low,params); high=oneStep(high,params);
        float mechanicalEffect=0;
        for (std::size_t i=0;i<low.size();++i) mechanicalEffect+=std::hypot(low[i].vx-high[i].vx,low[i].vy-high[i].vy);
        require(mechanicalEffect>1,"regulatory state does not affect mechanics");
        auto state=initial;
        auto resources=seedResources();
        for (unsigned tick=0;tick<600;++tick) state=gridStep(state,params,&resources);
        validateParticles(state);
        unsigned boundary=0,interior=0;
        for (const auto& p : state) { boundary+=p.membrane>.7f; interior+=p.membrane<.3f; }
        require(boundary>20 && interior>20,"uniform seed failed to differentiate");
        const auto before=state;
        const auto wounded=exciseDisk(state,state[0].x,state[0].y,10);
        require(wounded.size()<state.size() && wounded.size()>state.size()/2,"wound did not remove a bounded portion of the body");
        for (const auto& p : wounded) {
            const auto found=std::find_if(before.begin(),before.end(),[&](const auto& q) { return q.id==p.id; });
            require(found!=before.end() && stateDifference(*found,p)==0,"wounding altered survivor state or identity");
        }
        state=wounded;
        for (unsigned tick=0;tick<240;++tick) state=gridStep(state,params,&resources);
        validateParticles(state);
        require(state.size()==wounded.size(),"material appeared during wound response");
        // Excision uses minimum-image distance at the seam.
        auto seam=seedParticles(3,4);
        seam[0].x=.1f; seam[1].x=WorldWidth-.1f; seam[0].y=seam[1].y=10;
        seam[2].x=500; seam[2].y=400;
        require(exciseDisk(seam,0,10,1).size()==1,"wound ignored periodic seam");
        std::cout<<"PASS: local and rotation-covariant material rules, mechanical coupling, chemical ablation, differentiation ("
            <<boundary<<" boundary / "<<interior<<" interior), wound response without material creation\n";
    } catch (const std::exception& e) { std::cerr<<"FAIL: "<<e.what()<<'\n'; return 1; }
}
