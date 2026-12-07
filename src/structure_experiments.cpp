#include "structure_experiments.hpp"
#include "gpu.hpp"
#include "overlay.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace al {
namespace {
void require(bool ok,const char* why) { if (!ok) throw std::runtime_error(why); }
void advance(Gpu& gpu,unsigned ticks,const Parameters& p) {
    while (ticks) { const auto n=std::min(8u,ticks); gpu.advance(n,p); ticks-=n; }
}
Parameters isolated() {
    auto p=parametersFor(Preset::Tissue);
    p.radius=4; p.pursuit=p.motility=p.chemotaxis=p.contraction=p.pressure=p.repulsion=0;
    p.response=p.roleResponse=p.sharingRate=p.maintenance=p.motionCost=p.signalCost=0;
    p.uptakeRate=p.feedRate=p.growthRate=p.mutationRate=0; p.signals=false;
    return p;
}
std::uint32_t hash(std::uint32_t x) { x^=x>>16; x*=0x7feb352du; x^=x>>15; x*=0x846ca68bu; return x^(x>>16); }
void graph(const std::vector<Particle>& state) {
    const auto index=indexCells(state);
    for (const auto& p:state) for (unsigned i=0;i<BondSlots;++i) if (p.bonds[i]!=NoCell) {
        const auto found=index.find(p.bonds[i]);
        require(found!=index.end(),"live structural graph contains a dead ID");
        const auto& q=*found->second;
        const auto back=std::find(q.bonds.begin(),q.bonds.end(),p.id);
        require(back!=q.bonds.end(),"structural connection lost reciprocity");
        require(std::abs(q.bondLengths[back-q.bonds.begin()]-p.bondLengths[i])<1e-5,"reciprocal rest lengths differ");
    }
}
}
int structureExperiments(Gpu& gpu,const std::string& capturePrefix) {
    for (unsigned scene=0;scene<10;++scene) {
        auto p=isolated(); auto initial=seedTissue(24,42);
        std::vector<std::uint32_t> ids;
        if (scene==5) for (unsigned id=1;ids.size()<initial.size();++id) { if ((hash(id)&255)==19) ids.push_back(id); }
        else for (unsigned id=0;id<initial.size();++id) ids.push_back(100003+197*id);
        for (auto& cell:initial) {
            for (auto& id:cell.bonds) if (id!=NoCell) id=ids[id];
            cell.id=ids[cell.id]; cell.energy=1; cell.vx=cell.vy=0;
        }
        if (scene==6) {
            initial.resize(1); initial[0].bonds.fill(NoCell); initial[0].bondLengths.fill(0);
            initial[0].bondAngles.fill(0); initial[0].bondCount=0; initial[0].biomass=1.9f;
        }
        if (scene==1 || scene==2) {
            const float x=initial[0].x,y=initial[0].y;
            for (auto& cell:initial) { cell.x=wrap(cell.x-x+1020,WorldWidth); cell.y=wrap(cell.y-y+638,WorldHeight); }
        }
        if (initial.size()>3) initial[3].x=wrap(initial[3].x+.6f,WorldWidth);
        if (scene==3) initial[3].x=wrap(initial[3].x+50,WorldWidth);
        if (scene==4) initial[3].starvation=p.deathDelay+1;
        auto original=seedResources(true,42);
        if (scene>=7) {
            p.plantGrowth=p.plantSpread=0;
            for (auto& cell:original) cell.plants=scene==9 ? 8 : .45f;
            if (scene==7) {
                p.uptakeRate=2;
                for (auto& cell:initial) { cell.x=400; cell.y=300; cell.energy=0; }
            } else p.growthRate=.12f;
        }
        auto field=original; auto expected=initial;
        EcologyStats stats; for (const auto& cell:initial) stats.nextId=std::max(stats.nextId,cell.id+1);
        const unsigned ticks=(scene==2 || scene==4) ? 32 : 1;
        for (unsigned t=0;t<ticks;++t) { expected=referenceStep(expected,p,&field); ecologyStep(expected,p,field,stats,96); }
        std::reverse(initial.begin(),initial.end());
        gpu.seed(initial,true,96,&original); advance(gpu,ticks,p); auto actual=gpu.readParticles();
        const auto order=[](const Particle& a,const Particle& b){return a.id<b.id;};
        std::sort(actual.begin(),actual.end(),order); std::sort(expected.begin(),expected.end(),order);
        require(actual.size()==expected.size(),"CPU/GPU structural mortality differs"); float error=0;
        for (unsigned i=0;i<actual.size();++i) {
            require(actual[i].id==expected[i].id && actual[i].bonds==expected[i].bonds,"CPU/GPU stable connections differ");
            error=std::max({error,std::abs(actual[i].vx-expected[i].vx),std::abs(actual[i].vy-expected[i].vy),
                std::abs(displacement(actual[i].x-expected[i].x,WorldWidth)),std::abs(displacement(actual[i].y-expected[i].y,WorldHeight)),
                std::abs(actual[i].energy-expected[i].energy),std::abs(actual[i].bondStrain-expected[i].bondStrain),
                std::abs(actual[i].biomass-expected[i].biomass),std::abs(actual[i].growth-expected[i].growth),
                std::abs(actual[i].intake-expected[i].intake)});
        }
        const auto actualField=gpu.readResources();
        for (unsigned i=0;i<ResourceCount;++i) error=std::max({error,
            std::abs(actualField[i].plants-field[i].plants),std::abs(actualField[i].grazed-field[i].grazed)});
        require(error<.035f,"GPU structural mechanics differ from CPU reference"); graph(actual);
        std::cout<<"GPU structure scene "<<scene<<": maximum component error "<<error<<'\n';
    }
    {
        auto params=isolated(); auto parents=seedTissue(97,91);
        for (auto& cell:parents) { cell.biomass=1.9f; cell.energy=.8f; }
        gpu.seed(parents,true,147); advance(gpu,1,params);
        const auto cells=gpu.readParticles(); const auto stats=gpu.readEcologyStats(); graph(cells);
        double mass=0,reserves=0;
        for (const auto& cell:cells) { mass+=cell.biomass; reserves+=cell.energy; }
        require(stats.births==50 && cells.size()==147 && std::abs(mass-97*1.9)<1e-4 &&
            std::abs(reserves-(97*.8-50*.04))<1e-4,"parallel structural division violated capacity or mass/energy budgets");
        for (const auto& parent:parents) require(std::any_of(cells.begin(),cells.end(),[&](auto& cell){return cell.id==parent.id;}),
            "structural birth capacity displaced a parent");
        std::cout<<"GPU structural division: 97 parents retained, 50 funded daughters, full 147-slot capacity\n";
    }
    auto p=isolated(); p.uptakeRate=1; p.growthRate=.12f;
    auto initial=seedTissue(3,42); const auto camera=Camera{initial[0].x,initial[0].y,5};
    for (auto& cell:initial) { cell.energy=1; cell.species=0; }
    auto field=seedResources(true,42); for (auto& c:field) { c.plants=8; c.supply=1; }
    gpu.seed(initial,true,256,&field);
    const auto capture=[&](unsigned second) {
        if (capturePrefix.empty()) return;
        Overlay overlay; UiState ui{p,Preset::Tissue,0,42,second*120,true,1,0,5,0};
        ui.ecology=gpu.readEcologyStats(); ui.count=ui.ecology.alive; ui.capacity=256;
        ui.plantsVisible=false; ui.inspectionEnabled=false; ui.camera=camera;
        overlay.build(1440,900,ui,-1,-1);
        gpu.frame(0,p,camera,0,1440,900,Overlay::canvas(1440,900),overlay.vertices(),true,false);
        gpu.capture(capturePrefix+"-"+std::to_string(second)+".bmp");
    };
    capture(0);
    for (unsigned second=1;second<=30;++second) { advance(gpu,120,p); if (second%5==0) capture(second); }
    auto grown=gpu.readParticles(); validateParticles(grown); graph(grown);
    unsigned branches=0; double mass=0; for (const auto& cell:grown) { branches+=bondDegree(cell)>=3; mass+=cell.biomass; }
    require(grown.size()>12 && mass>initial.size()*2 && branches>0,"local directional division did not build a branching structure from its seed");
    auto frozen=p; frozen.growthRate=0; gpu.seed(initial,true,256,&field); advance(gpu,3600,frozen);
    require(gpu.readParticles().size()==initial.size(),"growth-disabled structural control reproduced");
    std::cout<<"GPU directional growth: "<<initial.size()<<" -> "<<grown.size()<<" cells, biomass "<<mass<<", branch points "<<branches<<'\n';
    std::cout<<"PASS: GPU stable-ID/hash-collision reference, seams, fractures/deaths, reciprocal inheritance and local directional growth\n";
    return 0;
}
} // namespace al
