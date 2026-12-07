#include "model.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace { void require(bool ok,const char* reason) { if (!ok) throw std::runtime_error(reason); } }
int main() {
    using namespace al;
    try {
        auto pair=seedEcosystem(2,42);
        for (auto& p:pair) { p.y=320; p.energy=1; p.genome=packGenome(.5f,.5f,.5f,.5f); }
        pair[0].x=400; pair[0].species=0; pair[1].x=440; pair[1].species=1;
        auto field=aggregateSocial(pair);
        const auto pursuer=sampleSocial(field,pair[0]),evader=sampleSocial(field,pair[1]);
        require(pursuer.x>0 && evader.x>0 && pursuer.weight>0 && evader.weight>0,"cyclic pursuit/evasion did not drive both patches in the chase direction");
        auto same=pair; same[1].species=0;
        require(sampleSocial(aggregateSocial(same),same[0]).weight==0,"social steering altered same-family cohesion");
        same=pair; same[1].x=600;
        require(sampleSocial(aggregateSocial(same),same[0]).weight==0,"social steering acted beyond its range");
        same=pair; same[0].x=WorldWidth-10; same[1].x=10;
        require(sampleSocial(aggregateSocial(same),same[0]).x>0,"social sensing missed a periodic seam");
        std::reverse(same.begin(),same.end());
        require(aggregateSocial(same)[1].weight==aggregateSocial(std::vector<Particle>{same[1],same[0]})[1].weight,
            "social aggregation depends on storage order");

        auto params=parametersFor(Preset::Ecosystem);
        params.motility=params.chemotaxis=params.contraction=params.response=params.roleResponse=0;
        params.signals=false; params.differentiation=false;
        params.uptakeRate=params.feedRate=params.sharingRate=params.growthRate=0;
        params.maintenance=.02f; params.motionCost=.05f; params.signalCost=0;
        auto nutrients=seedResources(true),controlNutrients=nutrients,gridNutrients=nutrients;
        auto control=params; control.pursuit=0;
        const auto active=referenceStep(pair,params,&nutrients),passive=referenceStep(pair,control,&controlNutrients);
        const auto spatial=gridStep(pair,params,&gridNutrients);
        require(active[0].vx>0 && active[1].vx>0 && passive[0].vx==0 && passive[1].vx==0,
            "pursuit did not drive motion outside mechanical contact range");
        require(active[0].energy<passive[0].energy && active[1].energy<passive[1].energy,"pursuit movement was not charged to reserves");
        require(std::abs(active[0].vx-spatial[0].vx)<1e-6f,"spatial and all-pairs social models disagree");
        for (auto& p:pair) p.energy=0;
        const auto unfunded=referenceStep(pair,params,&nutrients);
        require(unfunded[0].vx==0 && unfunded[1].vx==0,"energy-starved tissue obtained unpaid pursuit movement");

        std::vector<Particle> dense(MaxParticles);
        for (auto& p:dense) { p.x=p.y=15.999f; p.species=1; p.biomass=2; }
        const auto full=aggregateSocial(dense); const auto& bin=full[1];
        const std::uint64_t moment=std::uint64_t(511)*32*MaxParticles;
        require(bin.count==MaxParticles && bin.weight==32*MaxParticles && bin.momentX==moment && bin.momentY==moment,
            "dense social-bin fixed-point accumulation overflowed");

        auto slow=parametersFor(Preset::Ecosystem); slow.plantSpread=0; slow.feedRate=0;
        auto fast=slow; fast.plantGrowth=.8f;
        auto slowField=seedResources(),fastField=slowField;
        for (auto& c:slowField) { c.plants=.8f; c.supply=1; } fastField=slowField;
        // Five seconds used to refill a lightly grazed cell quickly. The new
        // rate must leave it depleted while still showing living regrowth.
        for (unsigned tick=0;tick<600;++tick) { advanceResources(slow,slowField); advanceResources(fast,fastField); }
        require(slowField[0].plants>.8f && slowField[0].plants<1.3f && fastField[0].plants>2.5f,
            "new food default did not materially slow recovery");
        std::cout<<"PASS: cyclic pursuit/evasion, local sensing, seams, paid/starved controls, spatial reference, dense overflow bounds; regrowth "
            <<slowField[0].plants<<" vs "<<fastField[0].plants<<" after 5s\n";
    } catch (const std::exception& e) { std::cerr<<"FAIL: "<<e.what()<<'\n'; return 1; }
}
