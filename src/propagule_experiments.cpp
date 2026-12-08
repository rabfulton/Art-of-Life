#include "propagule_experiments.hpp"
#include "gpu.hpp"
#include "overlay.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <unordered_map>

namespace al {
namespace {
void require(bool ok,const char* why) { if (!ok) throw std::runtime_error(why); }
void advance(Gpu& gpu,unsigned ticks,const Parameters& p) {
    while (ticks) { const auto batch=std::min(8u,ticks); gpu.advance(batch,p); ticks-=batch; }
}
Parameters isolated() {
    auto p=parametersFor(Preset::Tissue); p.propagules=true; p.neural=true;
    p.radius=4; p.strength=0; p.growthReserve=1; p.maintenance=p.motionCost=p.signalCost=p.feedRate=p.sharingRate=0;
    p.growthRate=p.uptakeRate=p.plantGrowth=p.plantSpread=p.mutationRate=0;
    return p;
}
std::vector<Particle> mother() {
    auto cells=seedTissue(4,42,4);
    for (auto& c:cells) { c.bonds.fill(NoCell); c.bondLengths.fill(0); c.bondAngles.fill(0); c.bondCount=0;
        c.x=100; c.y=100; c.vx=c.vy=0; c.energy=1; c.controller=0; c.biomass=.9f; }
    cells[1].x=105; cells[2].x=95; cells[3].y=105;
    for (unsigned i=1;i<4;++i) connectCells(cells[0],cells[i]);
    cells[0].biomass=1.9f; cells[0].organismAge=cells[0].budClock=45;
    cells[0].neuralMemory.fill(.3f);
    return cells;
}
}
int propaguleExperiments(Gpu& gpu,const std::string& prefix) {
    for (unsigned scene=0;scene<8;++scene) {
        auto p=isolated(); p.growthRate=.08f; auto initial=mother();
        if (scene==1) p.budding=false;
        if (scene==7) p.mutationRate=1;
        if (scene==2) initial[0].energy=.84f;
        if (scene==3) initial[0].budClock=1;
        if (scene==4) { p.uptakeRate=0; for (auto& c:initial) c.energy=0; }
        if (scene==5) { for (auto& c:initial) { c.x=wrap(c.x+923,WorldWidth); c.y=wrap(c.y+539,WorldHeight); } }
        const unsigned capacity=scene==6 ? 4 : 32;
        const auto original=seedResources(true); auto field=original; auto expected=initial;
        EcologyStats stats; stats.nextId=4;
        expected=referenceStep(expected,p,&field); ecologyStep(expected,p,field,stats,capacity);
        gpu.seed(initial,true,capacity,&original); advance(gpu,1,p); auto actual=gpu.readParticles();
        const auto order=[](const auto& a,const auto& b){return a.id<b.id;};
        std::sort(expected.begin(),expected.end(),order); std::sort(actual.begin(),actual.end(),order);
        require(actual.size()==expected.size() && gpu.readEcologyStats().propagules==stats.propagules,"CPU/GPU propagule allocation differs");
        float error=0;
        for (unsigned i=0;i<actual.size();++i) {
            const auto& a=actual[i]; const auto& e=expected[i];
            require(a.id==e.id && a.organism==e.organism && a.organismParent==e.organismParent &&
                a.organismGeneration==e.organismGeneration && a.germline==e.germline && a.controller==e.controller &&
                a.bonds==e.bonds && a.genome==e.genome && a.regulatoryGenome==e.regulatoryGenome,"CPU/GPU developmental inheritance differs");
            error=std::max({error,std::abs(a.energy-e.energy),std::abs(a.biomass-e.biomass),
                std::abs(displacement(a.x-e.x,WorldWidth)),std::abs(displacement(a.y-e.y,WorldHeight)),
                std::abs(a.budClock-e.budClock),std::abs(a.organismAge-e.organismAge)});
            for (unsigned m=0;m<4;++m) error=std::max(error,std::abs(a.neuralMemory[m]-e.neuralMemory[m]));
        }
        require(error<.002f,"CPU/GPU propagule budgets or resets differ");
        std::cout<<"GPU propagule scene "<<scene<<": maximum error "<<error<<'\n';
    }
    {
        auto p=isolated(); p.growthRate=.08f; auto cells=seedTissue(97,91,1);
        for (auto& c:cells) { c.biomass=1.9f; c.energy=1; c.organismAge=c.budClock=45; c.controller=0; }
        gpu.seed(cells,true,147); advance(gpu,1,p); const auto result=gpu.readParticles(); const auto stats=gpu.readEcologyStats();
        double mass=0,reserves=0; unsigned germlines=0;
        for (const auto& c:result) { mass+=c.biomass; reserves+=c.energy; germlines+=c.germline; }
        require(result.size()==147 && stats.propagules==50 && stats.capacityHits==47 && germlines==147 &&
            std::abs(mass-97*1.9)<.001 && reserves<=97-50*BudCost && reserves>97-50*BudCost-.02,
            "parallel propagules violated capacity, germline or reserve budgets");
        std::cout<<"PASS: 97 simultaneous reproductive parents, 50 buds, 147-slot hard limit\n";
    }
    auto p=isolated(); p.strength=32; p.radius=18; p.neural=false;
    p.uptakeRate=1; p.growthRate=.16f; p.growthReserve=.65f; p.budPeriod=45;
    p.feedRate=2; p.plantGrowth=.16f; // Explicit mineral input funds the fertile arena.
    p.motility=p.pursuit=p.contraction=p.chemotaxis=p.pressure=p.repulsion=0;
    p.signals=false; p.response=p.roleResponse=0;
    auto initial=seedTissue(1,42,1); initial[0].x=512; initial[0].y=320; initial[0].energy=1; initial[0].controller=0;
    auto field=seedResources(true); for (auto& c:field) c.plants=8;
    gpu.seed(initial,true,1024,&field);
    for (unsigned seconds=0;seconds<=180;seconds+=30) {
        if (seconds) advance(gpu,3600,p);
        if (!prefix.empty()) {
            const auto stats=gpu.readEcologyStats();
            Overlay overlay; UiState ui{p,Preset::Tissue,stats.alive,42,seconds*120,true,1,0,5,0};
            ui.ecology=stats; ui.capacity=1024; ui.plantsVisible=false; ui.inspectionEnabled=false;
            const Camera camera{512,320,5};
            overlay.build(1440,900,ui,-1,-1);
            gpu.frame(0,p,camera,0,1440,900,Overlay::canvas(1440,900),overlay.vertices(),true,false);
            gpu.capture(prefix+"-"+std::to_string(seconds)+".bmp");
        }
    }
    const auto cells=gpu.readParticles(); validateParticles(cells); const auto stats=gpu.readEcologyStats();
    std::unordered_map<unsigned,unsigned> sizes; unsigned generation=0;
    for (const auto& c:cells) { ++sizes[c.organism]; generation=std::max(generation,c.organismGeneration); }
    unsigned developed=0; for (auto [id,size]:sizes) if (id && size>=4) ++developed;
    for (const auto& c:cells) if (c.germline) std::cout<<"Germline "<<c.id<<" age "<<c.organismAge<<" clock "<<c.budClock
        <<" biomass "<<c.biomass<<" reserve "<<c.energy<<" activity "<<c.activity<<" degree "<<bondDegree(c)<<'\n';
    std::cout<<"Development diagnostic: "<<cells.size()<<" cells, "<<stats.propagules<<" buds, generation "<<generation<<", developed "<<developed<<'\n';
    require(stats.propagules>=2 && generation>=2 && developed>0,"funded offspring did not develop and reproduce again");
    std::cout<<"GPU lifecycle: 1 seed -> "<<cells.size()<<" cells, "<<stats.propagules<<" buds, "<<sizes.size()
        <<" developmental lineages, generation "<<generation<<", "<<developed<<" offspring lineages with >=4 cells\n";
    auto control=p; control.budding=false; gpu.seed(initial,true,1024,&field); advance(gpu,21600,control);
    require(gpu.readEcologyStats().propagules==0,"budding-disabled control produced a new lineage");
    for (const auto& c:gpu.readParticles()) require(c.organism==0,"somatic growth created a developmental lineage");
    std::cout<<"PASS: local germline/soma lifecycle, developmental reset, capacity/budget reference and descendant development versus no-budding control\n";
    return 0;
}
} // namespace al
