#include "model.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
void require(bool ok,const char* why) { if (!ok) throw std::runtime_error(why); }
double total(const al::ResourceField& f) {
    double sum=0; for (const auto& c:f) sum+=c.fuel+c.plants+c.detritus+c.recycled/al::RecycleScale+c.recycledFine/al::FineRecycleScale;
    return sum;
}
double plants(const al::ResourceField& f) { double sum=0; for (const auto& c:f) sum+=c.plants; return sum; }
}
int main() {
    using namespace al;
    try {
        auto params=parametersFor(Preset::Ecosystem); params.feedRate=0; params.mineralization=0;
        auto field=seedResources(true,17),same=seedResources(true,17),other=seedResources(true,91);
        unsigned empty=0,different=0;
        for (unsigned i=0;i<ResourceCount;++i) {
            require(field[i].plants==same[i].plants,"plant seeding is not repeatable");
            empty+=field[i].plants==0; different+=field[i].plants!=other[i].plants;
        }
        require(empty>100 && empty<ResourceCount-100 && different>ResourceCount/2,"plant inoculum is uniform or independent of seed");
        const auto before=total(field),plantBefore=plants(field);
        for (unsigned tick=0;tick<600;++tick) advanceResources(params,field);
        validateResources(field);
        require(plants(field)>plantBefore+10,"living plants did not multiply from local minerals");
        require(std::abs(total(field)-before)<.01,"plant growth or spread created nutrient equivalents in a closed field");

        field=seedResources(); for (auto& c:field) { c.fuel=0; c.plants=0; }
        field[0].plants=1;
        advanceResources(params,field);
        require(field[ResourceWidth-1].plants>0 && field[(ResourceHeight-1)*ResourceWidth].plants>0,"plant spread missed periodic neighbors");
        require(std::abs(plants(field)-1)<1e-6 && field[0].produced==0,"plants multiplied without mineral nutrients");
        field=seedResources();
        for (unsigned tick=0;tick<120;++tick) advanceResources(params,field);
        require(plants(field)==0,"extinct plants spontaneously respawned");

        // Graze a full cell and check its explicit intake ledger, then allow
        // surviving plant matter to grow back without externally adding mass.
        field=seedResources(); for (auto& c:field) c.plants=0;
        auto eater=seedEcosystem(1,42); eater[0].x=100; eater[0].y=200; eater[0].energy=0;
        eater[0].feeding=.9f; eater[0].movement=.02f; eater[0].membrane=1;
        const auto cell=resourceIndex(100,200); field[cell].plants=1;
        auto grazing=params; grazing.plantGrowth=grazing.plantSpread=0; grazing.uptakeRate=1;
        allocateResources(eater,grazing,field);
        const auto budget=metabolize(eater[0],grazing,field[cell]);
        require(field[cell].grazed>0 && std::abs(field[cell].grazed-budget.uptake)<1e-6,
            "consumer uptake does not match vegetation removed");
        const float grazed=field[cell].plants;
        auto regrowth=params; regrowth.plantSpread=0;
        for (unsigned tick=0;tick<600;++tick) advanceResources(regrowth,field);
        require(field[cell].plants>grazed+.1f,"grazed living vegetation did not regrow");

        // A single patch initially faces directly away from a nearby food band.
        // Steering must reverse its heading, reach food and produce real intake.
        auto forage=parametersFor(Preset::Ecosystem);
        forage.friction=4.5f; forage.motility=1; forage.maxSpeed=35;
        forage.plantGrowth=forage.plantSpread=forage.feedRate=forage.growthRate=forage.sharingRate=0;
        forage.response=forage.roleResponse=0; forage.signals=false; forage.contraction=0;
        forage.maintenance=.01f; forage.signalCost=forage.motionCost=0; forage.uptakeRate=.5f;
        auto agent=seedEcosystem(1,42); agent[0].x=240; agent[0].y=200;
        agent[0].polarityX=-1; agent[0].polarityY=0; agent[0].energy=.6f;
        agent[0].activator=.8f; agent[0].genome=packGenome(.5f,.9f,.5f,.5f);
        field=seedResources();
        for (unsigned y=0;y<ResourceHeight;++y) for (unsigned x=0;x<ResourceWidth;++x)
            field[x+y*ResourceWidth].plants=x>=17 && x<23 ? PlantCapacity : 0;
        auto blind=agent; auto blindField=field; auto noSteering=forage; noSteering.chemotaxis=0;
        double intake=0,blindIntake=0;
        for (unsigned tick=0;tick<1200;++tick) {
            agent=referenceStep(agent,forage,&field); blind=referenceStep(blind,noSteering,&blindField);
            intake+=agent[0].intake*TickDt; blindIntake+=blind[0].intake*TickDt;
        }
        require(agent[0].x>272 && agent[0].polarityX>0 && intake>.1 && blindIntake==0,
            "finite-range food seeking did not outperform its steering-disabled control");
        std::cout<<"PASS: repeatable patchy plants, nutrient-funded multiplication, bounded conservative spread, extinction, grazing/regrowth, and food-seeking reversal with measured intake ("
            <<intake<<" versus "<<blindIntake<<")\n";
    } catch (const std::exception& e) { std::cerr<<"FAIL: "<<e.what()<<'\n'; return 1; }
}
