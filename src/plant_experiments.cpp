#include "plant_experiments.hpp"
#include "gpu.hpp"
#include "inspection.hpp"
#include "overlay.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <filesystem>
#include <stdexcept>

namespace al {
namespace {
void require(bool ok,const char* why) { if (!ok) throw std::runtime_error(why); }
void advance(Gpu& gpu,unsigned ticks,const Parameters& params) {
    while (ticks) { const auto n=std::min(8u,ticks); gpu.advance(n,params); ticks-=n; }
}
double plants(const ResourceField& f) { double sum=0; for (const auto& c:f) sum+=c.plants; return sum; }
double grazed(const ResourceField& f) { double sum=0; for (const auto& c:f) sum+=c.grazed; return sum; }
double matter(const ResourceField& f) {
    double sum=0; for (const auto& c:f) sum+=c.fuel+c.plants+c.detritus+c.recycled/RecycleScale+c.recycledFine/FineRecycleScale;
    return sum;
}
double mass(const std::vector<Particle>& s) { double sum=0; for (const auto& p:s) sum+=p.biomass; return sum; }
double energy(const std::vector<Particle>& s) { double sum=0; for (const auto& p:s) sum+=p.energy; return sum; }
double radius(const std::vector<Particle>& s) {
    double x=0,y=0,r2=0,m=0;
    for (const auto& p:s) {
        const double dx=displacement(p.x-s.front().x,WorldWidth),dy=displacement(p.y-s.front().y,WorldHeight);
        x+=dx*p.biomass; y+=dy*p.biomass; r2+=(dx*dx+dy*dy)*p.biomass; m+=p.biomass;
    }
    return std::sqrt(std::max(0.0,r2/m-(x*x+y*y)/(m*m)));
}
}
int plantExperiments(Gpu& gpu,const std::string& capturePath) {
    for (unsigned scene=0;scene<4;++scene) {
        auto params=parametersFor(Preset::Ecosystem); params.growthRate=0; params.mutationRate=0;
        auto initial=seedEcosystem(scene==1 ? 65 : 17,17+scene);
        auto field=seedResources(true,17+scene);
        if (scene==0) {
            params.feedRate=0; params.plantSpread=2;
            for (unsigned i=0;i<ResourceCount;++i) { field[i].plants=(i%7)/7.0f*PlantCapacity; field[i].fuel=(i%3)*.5f; }
            initial[0].x=.01f; initial[1].x=WorldWidth-.01f; initial[0].y=initial[1].y=200;
        }
        if (scene==2) {
            params.plantGrowth=0; params.plantSpread=0;
            for (auto& c:field) c.plants=0;
        }
        const auto environment=field;
        auto expected=initial; const unsigned ticks=scene==3 ? 32 : 1;
        for (unsigned tick=0;tick<ticks;++tick) expected=referenceStep(expected,params,&field);
        gpu.seed(initial,true,static_cast<unsigned>(initial.size()),&environment); advance(gpu,ticks,params);
        auto actual=gpu.readParticles(); const auto actualField=gpu.readResources(); validateParticles(actual);
        const auto order=[](const auto& a,const auto& b){return a.id<b.id;};
        std::sort(actual.begin(),actual.end(),order); std::sort(expected.begin(),expected.end(),order);
        require(actual.size()==expected.size(),"plant reference population changed unexpectedly");
        float error=0;
        for (unsigned i=0;i<actual.size();++i) {
            const auto& a=actual[i]; const auto& e=expected[i];
            error=std::max({error,std::abs(a.energy-e.energy),std::abs(a.biomass-e.biomass),std::abs(a.food-e.food),
                std::abs(a.polarityX-e.polarityX),std::abs(a.polarityY-e.polarityY),std::abs(a.foraging-e.foraging)});
            require(std::abs(a.intake-e.intake)<.005f && std::abs(a.growth-e.growth)<.005f,"GPU intake/growth diagnostics differ from CPU");
        }
        for (unsigned i=0;i<ResourceCount;++i) error=std::max({error,std::abs(actualField[i].fuel-field[i].fuel),
            std::abs(actualField[i].plants-field[i].plants),std::abs(actualField[i].grazed-field[i].grazed),
            std::abs(actualField[i].produced-field[i].produced),std::abs(actualField[i].injected-field[i].injected)});
        require(error<.002f,"GPU plant dynamics or finite-range food steering differ from CPU reference");
        std::cout<<"GPU plant scene "<<scene<<": maximum state/field error "<<error<<'\n';
    }
    {
        auto params=parametersFor(Preset::Ecosystem);
        params.feedRate=params.uptakeRate=params.maintenance=params.signalCost=params.motionCost=params.growthRate=0;
        params.strength=0; params.mineralization=0;
        const auto seed=seedEcosystem(1,42); auto field=seedResources(true,17);
        const double before=matter(field),green=plants(field);
        gpu.seed(seed,true,1,&field); advance(gpu,600,params); const auto after=gpu.readResources();
        require(std::abs(matter(after)-before)<.02 && plants(after)>green+10,"GPU plants failed nutrient-funded conservative growth");
        field=seedResources();
        gpu.seed(seed,true,1,&field); advance(gpu,120,params);
        require(plants(gpu.readResources())==0,"GPU spontaneously recreated extinct plants");
        for (auto& c:field) c.fuel=0;
        field[0].plants=1;
        gpu.seed(seed,true,1,&field); advance(gpu,1,params); const auto spread=gpu.readResources();
        require(spread[ResourceWidth-1].plants>0 && spread[(ResourceHeight-1)*ResourceWidth].plants>0 &&
            std::abs(plants(spread)-1)<1e-6,"GPU plant spreading failed seam or conservation check");
        std::cout<<"GPU plant ledger: growth consumes minerals, spreading conserves mass, extinction persists\n";
    }
    {
        auto params=parametersFor(Preset::Ecosystem);
        params.plantGrowth=params.plantSpread=params.feedRate=params.growthRate=params.sharingRate=0;
        params.friction=4.5f; params.motility=1; params.maxSpeed=35;
        params.response=params.roleResponse=0; params.signals=false; params.contraction=0;
        params.maintenance=.01f; params.signalCost=params.motionCost=0; params.uptakeRate=.5f;
        auto agent=seedEcosystem(1,42); agent[0].x=240; agent[0].y=200; agent[0].polarityX=-1; agent[0].polarityY=0;
        agent[0].energy=.6f; agent[0].activator=.8f; agent[0].genome=packGenome(.5f,.9f,.5f,.5f);
        auto field=seedResources();
        for (unsigned y=0;y<ResourceHeight;++y) for (unsigned x=0;x<ResourceWidth;++x)
            field[x+y*ResourceWidth].plants=x>=17 && x<23 ? PlantCapacity : 0;
        gpu.seed(agent,true,1,&field); advance(gpu,1200,params);
        const auto guided=gpu.readParticles().front(); const double guidedIntake=grazed(gpu.readResources());
        params.chemotaxis=0; gpu.seed(agent,true,1,&field); advance(gpu,1200,params);
        const auto blind=gpu.readParticles().front(); const double blindIntake=grazed(gpu.readResources());
        require(guided.x>272 && guidedIntake>.1 && blindIntake==0,"GPU food seeking failed its disabled-steering control");
        std::cout<<"GPU foraging: intake "<<guidedIntake<<" vs "<<blindIntake<<", final X "<<guided.x<<" vs "<<blind.x<<'\n';
    }
    {
        auto params=parametersFor(Preset::Ecosystem);
        params.differentiation=false; params.signals=false;
        params.motility=params.contraction=params.chemotaxis=params.response=0;
        params.maintenance=params.signalCost=params.motionCost=params.growthRate=0;
        params.uptakeRate=1; params.plantGrowth=2; params.mutationRate=0;
        auto initial=seedParticles(64,42,true);
        for (auto& p:initial) { p.biomass=.6f; p.genome=packGenome(.1f,.1f,.4f,.95f); }
        auto field=seedResources(true,42); for (auto& c:field) c.plants=PlantCapacity;
        gpu.seed(initial,true,256,&field); advance(gpu,600,params); auto settled=gpu.readParticles();
        for (auto& p:settled) { p.energy=.12f; p.vx=p.vy=0; }
        const auto view=Camera{settled.front().x,settled.front().y,4};
        const auto capture=[&](const std::vector<Particle>& state,const Parameters& p,const std::string& path) {
            if (path.empty()) return;
            Overlay overlay; UiState ui{p,Preset::Ecosystem,static_cast<unsigned>(state.size()),42,3600,true,1,0,4,0};
            ui.ecology=gpu.readEcologyStats(); ui.capacity=256; ui.camera=view;
            ui.inspectionEnabled=false; ui.plantsVisible=false;
            overlay.build(1440,900,ui,-1,-1);
            gpu.frame(0,p,view,0,1440,900,Overlay::canvas(1440,900),overlay.vertices(),true,false);
            gpu.capture(path);
        };
        params.growthRate=.12f;
        gpu.seed(settled,true,256,&field); advance(gpu,3600,params);
        const auto grown=gpu.readParticles(); const double intake=grazed(gpu.readResources());
        const auto stats=gpu.readEcologyStats();
        capture(grown,params,capturePath);
        params.growthRate=0; gpu.seed(settled,true,256,&field); advance(gpu,3600,params); const auto control=gpu.readParticles();
        if (!capturePath.empty()) {
            const auto path=std::filesystem::path(capturePath);
            capture(control,params,(path.parent_path()/(path.stem().string()+"-control"+path.extension().string())).string());
        }
        Inspection bodies; bodies.update(grown,0,params.radius*.35f); unsigned largest=0;
        for (const auto& p:grown) largest=std::max(largest,bodies.hover(p.x,p.y,.001f)->body.patches);
        std::cout<<"GPU fed-body experiment: biomass "<<mass(grown)<<" vs "<<mass(control)<<", radius "<<radius(grown)
            <<" vs "<<radius(control)<<", intake "<<intake<<", births "<<stats.births<<", largest body "<<largest<<'\n';
        require(mass(grown)>mass(control)*1.5 && radius(grown)>radius(control)*1.12 && intake>10 && largest>=grown.size()*.8,
            "feeding did not expand a substantial connected body against the no-growth control");
        require(std::abs(mass(grown)+energy(grown)+stats.births*.04-mass(settled)-energy(settled)-intake)<.03,
            "fed-body growth did not balance actual intake, reserves and division costs");
    }
    std::cout<<"PASS: native plants, conservative nutrient conversion, local spreading, directed foraging, and food-funded connected-body expansion\n";
    return 0;
}
} // namespace al
