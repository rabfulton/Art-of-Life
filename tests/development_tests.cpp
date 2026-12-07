#include "model.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <numeric>
#include <stdexcept>

namespace {
void require(bool ok,const char* why) { if (!ok) throw std::runtime_error(why); }
double reserves(const std::vector<al::Particle>& s) {
    double sum=0; for (const auto& p:s) sum+=p.energy; return sum;
}
double food(const al::ResourceField& f) { double sum=0; for (const auto& c:f) sum+=c.fuel; return sum; }
al::Parameters isolated() {
    auto p=al::parametersFor(al::Preset::Ecosystem);
    p.strength=p.feedRate=p.uptakeRate=p.maintenance=p.signalCost=p.motionCost=p.growthRate=0;
    p.motility=0; p.signals=false; p.response=0; p.roleResponse=0;
    p.vegetation=false;
    return p;
}
}
int main() {
    using namespace al;
    try {
        auto params=isolated();
        auto pair=seedEcosystem(2,42);
        pair[0].x=.1f; pair[1].x=WorldWidth-.1f;
        for (auto& p:pair) { p.y=200; p.species=0; }
        pair[0].energy=1; pair[1].energy=0;
        auto field=seedResources();
        const auto shared=referenceStep(pair,params,&field);
        require(shared[0].energy<1 && shared[1].energy>0,"periodic contact did not exchange reserves");
        require(std::abs(reserves(shared)-1)<1e-6 && std::abs(shared[0].energyFlux+shared[1].energyFlux)<1e-5,
            "pair transport created or destroyed energy");
        auto disconnected=pair; disconnected[1].x=500;
        const auto separate=referenceStep(disconnected,params,&field);
        require(separate[1].energy==0,"disconnected tissue received nonlocal energy");
        disconnected=pair; disconnected[1].species=1;
        require(referenceStep(disconnected,params,&field)[1].energy==0,"foreign family received cooperative energy");
        auto disabled=params; disabled.sharingRate=0;
        require(referenceStep(pair,disabled,&field)[1].energy==0,"sharing ablation did not disable exchange");

        auto crowded=seedEcosystem(73,17);
        for (auto& p:crowded) { p.x=100+(p.id%9)*.03f; p.y=100+(p.id/9)*.03f; p.species=0; p.energy=(p.id%3)*.5f; }
        params.sharingRate=30;
        auto gridField=field;
        const auto dense=referenceStep(crowded,params,&field),grid=gridStep(crowded,params,&gridField);
        require(std::abs(reserves(dense)-reserves(crowded))<2e-5,"dense normalized transport lost its ledger");
        for (unsigned i=0;i<dense.size();++i) {
            require(dense[i].energy>=0 && dense[i].energy<=1,"crowded transport exceeded reserve bounds");
            require(std::abs(dense[i].energy-grid[i].energy)<1e-6,"spatial transport differs from all pairs");
        }
        params=isolated();
        auto chain=seedEcosystem(5,17);
        for (auto& p:chain) { p.x=10+4*p.id; p.y=100; p.species=0; p.energy=p.id==0 ? 1 : 0; }
        auto next=referenceStep(chain,params,&field);
        require(next[1].energy>0 && next[2].energy==0 && next[4].energy==0,"energy jumped across more than one contact in a tick");
        for (unsigned tick=0;tick<240;++tick) next=referenceStep(next,params,&field);
        require(next.back().energy>0 && std::abs(reserves(next)-1)<2e-5,"connected chain failed to redistribute conservatively");

        params.uptakeRate=2;
        pair[0].energy=.999f; pair[1].energy=.5f;
        field=seedResources(); const double before=reserves(pair)+food(field);
        const auto fed=referenceStep(pair,params,&field);
        require(std::abs(reserves(fed)+food(field)-before)<3e-5,"transport and food allocation spent obsolete headroom");

        // A stationary feeder has food; its attached motor region has none.
        // Identical geometry, budgets and roles isolate the benefit of sharing.
        params=isolated(); params.uptakeRate=.7f; params.maintenance=.1f; params.feedRate=.5f;
        pair[0].x=15; pair[1].x=17;
        pair[0].energy=.2f; pair[1].energy=.01f;
        pair[0].membrane=1; pair[1].membrane=0;
        pair[0].feeding=.9f; pair[0].movement=.02f;
        pair[1].feeding=.02f; pair[1].movement=.9f;
        field=seedResources(); for (auto& c:field) { c.fuel=0; c.supply=0; }
        auto& source=field[resourceIndex(15,200)]; source.fuel=2; source.supply=1;
        auto isolatedField=field; auto communal=pair,individual=pair;
        disabled=params; disabled.sharingRate=0;
        for (unsigned tick=0;tick<2400;++tick) {
            communal=referenceStep(communal,params,&field);
            individual=referenceStep(individual,disabled,&isolatedField);
        }
        require(communal[1].activity>.95f && communal[1].energy>.2f && individual[1].activity<.01f,
            "feeding specialization could not support attached nonfeeding tissue");

        auto roles=parametersFor(Preset::Ecosystem);
        auto edge=pair[0],core=pair[0],mutant=pair[0];
        edge.feeding=core.feeding=mutant.feeding=1.0f/3;
        edge.movement=core.movement=mutant.movement=1.0f/3;
        edge.energy=core.energy=mutant.energy=.3f; edge.activity=core.activity=mutant.activity=1;
        core.membrane=0; mutant.regulatoryGenome=packGenome(0,.5f,.75f,.75f);
        for (unsigned tick=0;tick<1200;++tick) {
            differentiate(edge,roles,{.5f,0,0}); differentiate(core,roles,{.5f,0,0}); differentiate(mutant,roles,{.5f,0,0});
        }
        require(edge.feeding>core.feeding+.15f,"same genome did not differentiate between edge and core");
        require(edge.feeding>mutant.feeding+.08f,"inherited feeding regulator had no functional effect");
        for (const auto& p:{edge,core,mutant}) require(p.feeding>=0 && p.movement>=0 && supportEffort(p)>0 &&
            std::abs(p.feeding+p.movement+supportEffort(p)-1)<1e-6,"effort budget was not normalized");
        auto neutral=core; auto noRoles=roles; noRoles.differentiation=false;
        differentiate(neutral,noRoles,{1,0,0}); require(neutral.feeding==core.feeding,"differentiation ablation changed allocations");

        // More motor investment must change both propulsion and its paid bill.
        auto motorParams=isolated(); motorParams.sharingRate=0; motorParams.strength=32;
        motorParams.friction=0; motorParams.motility=1; motorParams.motionCost=.1f;
        auto fast=seedEcosystem(1,42),slow=fast;
        fast[0].energy=slow[0].energy=1; fast[0].activator=slow[0].activator=.8f;
        fast[0].feeding=slow[0].feeding=.1f; fast[0].movement=.8f; slow[0].movement=.1f;
        auto fastFood=seedResources(),slowFood=fastFood;
        const auto faster=referenceStep(fast,motorParams,&fastFood),slower=referenceStep(slow,motorParams,&slowFood);
        require(std::hypot(faster[0].vx,faster[0].vy)>std::hypot(slower[0].vx,slower[0].vy)*2 &&
            faster[0].energy<slower[0].energy,"motor specialization changed neither propulsion nor its energy cost");
        std::cout<<"PASS: conservative bounded local transport, seams, dense degree normalization, spatial/reference agreement, uptake headroom, feeder-supported motor tissue, local and heritable differentiation\n";
    } catch (const std::exception& e) { std::cerr<<"FAIL: "<<e.what()<<'\n'; return 1; }
}
