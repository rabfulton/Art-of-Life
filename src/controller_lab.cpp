#include "controller_lab.hpp"
#include "gpu.hpp"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <numeric>
#include <stdexcept>

namespace al {
namespace {
constexpr float Pi=3.14159265359f;
struct Random {
    std::uint32_t state;
    float uniform() { state=state*1664525u+1013904223u; return (state>>8)/16777216.0f; }
    float normal() { return std::sqrt(-2*std::log(std::max(1e-7f,uniform())))*std::cos(2*Pi*uniform()); }
};
bool mutableWeight(unsigned i) {
    if (i<204) return true;
    const unsigned output=(i-204)/13;
    return output<2 || output>=8; // Navigation experiment leaves body-control heads neutral.
}
void advance(Gpu& gpu,unsigned ticks,const Parameters& p) {
    while (ticks) { unsigned batch=std::min(8u,ticks); gpu.advance(batch,p); ticks-=batch; }
}
struct Candidate { ControllerProgram program; ControllerTrial result; };
ControllerTrial evaluate(Gpu& gpu,const ControllerProgram& program) {
    const auto a=controllerTrial(gpu,program,0),b=controllerTrial(gpu,program,1);
    return {(a.fitness+b.fitness)*.5,(a.food+b.food)*.5,(a.spent+b.spent)*.5,
        (a.motor+b.motor)*.5,(a.turn+b.turn)*.5};
}
}
ControllerTrial controllerTrial(Gpu& gpu,const ControllerProgram& program,unsigned episode,bool heldOut,
    bool blind,bool noMemory,bool noActuation) {
    auto p=parametersFor(Preset::Tissue); p.neural=true;
    p.active=true; p.motility=1.6f; // Keep the published navigation arena fixed.
    p.controllers=std::make_shared<const ControllerLibrary>(ControllerLibrary{program});
    p.blindController=blind; p.noNeuralMemory=noMemory; p.noNeuralActuation=noActuation;
    p.growthRate=p.mutationRate=p.plantGrowth=p.plantSpread=p.feedRate=p.sharingRate=0;
    p.signals=false; p.response=p.roleResponse=p.chemotaxis=p.alignment=p.pursuit=p.contraction=p.pressure=p.repulsion=0;
    p.differentiation=false; p.uptakeRate=.8f; p.maintenance=.01f; p.signalCost=0; p.motionCost=.01f;
    const float orientation=heldOut ? (episode%4)*Pi*.5f : episode*Pi*.5f;
    constexpr float trainHeading[2]{2.6f,-2.2f},testHeading[5]{.9f,-.9f,2.9f,-2.9f,1.8f};
    const float heading=orientation+(heldOut ? testHeading[episode%5] : trainHeading[episode%2]);
    const float distance=heldOut ? 64.0f : 60.0f;
    const float tx=512+distance*std::cos(orientation),ty=320+distance*std::sin(orientation);
    auto cells=seedParticles(3,42);
    for (unsigned i=0;i<cells.size();++i) {
        auto& c=cells[i]; const float x=5*(static_cast<float>(i)-1);
        c.x=512+x*std::cos(orientation); c.y=320+x*std::sin(orientation);
        c.energy=.6f; c.biomass=.9f; c.controller=0; c.activator=.8f; c.membrane=1;
        c.genome=packGenome(.45f,.65f,.45f,.7f); c.polarityX=std::cos(heading); c.polarityY=std::sin(heading);
        if (i) connectCells(cells[i-1],c);
    }
    auto field=seedResources(true,42);
    for (unsigned y=0;y<ResourceHeight;++y) for (unsigned x=0;x<ResourceWidth;++x) {
        const float dx=(x+.5f)*16-tx,dy=(y+.5f)*16-ty;
        field[x+y*ResourceWidth].plants=dx*dx+dy*dy<28*28 ? 8 : 0;
    }
    gpu.seed(cells,true,3,&field); advance(gpu,1440,p);
    const auto final=gpu.readParticles(); validateParticles(final);
    if (final.size()!=3) throw std::runtime_error("controller trial changed its fixed body population");
    ControllerTrial trial; double reserves=0,remaining=0;
    for (const auto& c:final) {
        reserves+=c.energy; remaining+=std::hypot(displacement(c.x-tx,WorldWidth),displacement(c.y-ty,WorldHeight))/3;
        trial.motor+=neuralMotor(c,p)/3;
        const float a=std::atan2(c.polarityY,c.polarityX)-heading;
        trial.turn+=std::abs(a-std::floor(a/(2*Pi)+.5f)*2*Pi)/(3*Pi);
    }
    for (const auto& f:gpu.readResources()) trial.food+=f.grazed;
    trial.spent=1.8+trial.food-reserves;
    trial.fitness=reserves-1.8+.01*(distance-remaining);
    return trial;
}
int evolveControllers(Gpu& gpu,const std::string& prefix,unsigned generations,unsigned population,std::uint32_t seed) {
    if (!generations || population<4 || population>64) throw std::invalid_argument("evolution requires generations>0 and population 4..64");
    if (const auto parent=std::filesystem::path(prefix).parent_path();!parent.empty()) std::filesystem::create_directories(parent);
    Random random{seed^0xa94f123bu}; std::vector<Candidate> candidates(population),archive(16);
    std::array<bool,16> occupied{};
    for (auto& candidate:candidates) for (unsigned i=0;i<NeuralWeights;++i)
        if (mutableWeight(i)) candidate.program.weights[i]=random.normal()*(i<204 ? .4f : .25f);
    std::ofstream trace(prefix+"-evolution.csv");
    if (!trace) throw std::runtime_error("cannot open evolution trace");
    trace<<"generation,best_fitness,food,spent,archive_cells\n";
    for (unsigned generation=0;generation<generations;++generation) {
        for (auto& candidate:candidates) {
            candidate.result=evaluate(gpu,candidate.program);
            const auto& r=candidate.result;
            const unsigned motor=std::min(3u,static_cast<unsigned>(std::clamp(r.motor/1.5,0.0,.9999)*4));
            const unsigned turn=std::min(3u,static_cast<unsigned>(std::clamp(r.turn,0.0,.9999)*4)),bin=motor+4*turn;
            if (!occupied[bin] || r.fitness>archive[bin].result.fitness) { archive[bin]=candidate; occupied[bin]=true; }
        }
        std::sort(candidates.begin(),candidates.end(),[](const auto& a,const auto& b){return a.result.fitness>b.result.fitness;});
        const auto& best=candidates.front(); const auto filled=std::count(occupied.begin(),occupied.end(),true);
        trace<<generation<<','<<best.result.fitness<<','<<best.result.food<<','<<best.result.spent<<','<<filled<<'\n'; trace.flush();
        saveController(best.program,prefix+"-best.aln");
        std::cout<<"EVOLUTION generation="<<generation<<" fitness="<<best.result.fitness<<" food="<<best.result.food<<" archive="<<filled<<"/16\n"<<std::flush;
        auto next=candidates; const unsigned elite=std::max(2u,population/4);
        for (unsigned i=elite;i<population;++i) {
            const auto& a=candidates[std::min(elite-1,static_cast<unsigned>(random.uniform()*elite))].program;
            next[i].program=a;
            if (random.uniform()<.25f) {
                unsigned bin=static_cast<unsigned>(random.uniform()*16); while (!occupied[bin]) bin=(bin+1)%16;
                for (unsigned w=0;w<NeuralWeights;++w) next[i].program.weights[w]=.5f*(a.weights[w]+archive[bin].program.weights[w]);
            }
            const unsigned mutations=8+static_cast<unsigned>(random.uniform()*24);
            const float sigma=random.uniform()<.15f ? .4f : .12f;
            for (unsigned m=0;m<mutations;++m) {
                const unsigned w=static_cast<unsigned>(random.uniform()*NeuralWeights);
                if (mutableWeight(w)) next[i].program.weights[w]=std::clamp(next[i].program.weights[w]+sigma*random.normal(),-4.0f,4.0f);
            }
        }
        if (generation+1<generations) candidates=std::move(next);
    }
    const auto best=candidates.front().program;
    std::ofstream atlas(prefix+"-archive.csv"); atlas<<"bin,fitness,food,spent,motor,turn\n";
    for (unsigned bin=0;bin<16;++bin) if (occupied[bin]) {
        const auto& r=archive[bin].result; atlas<<bin<<','<<r.fitness<<','<<r.food<<','<<r.spent<<','<<r.motor<<','<<r.turn<<'\n';
        saveController(archive[bin].program,prefix+"-cell-"+std::to_string(bin)+".aln");
    }
    std::ofstream validation(prefix+"-validation.csv"); validation<<"condition,fitness,food,spent\n";
    for (unsigned condition=0;condition<4;++condition) {
        ControllerTrial mean;
        for (unsigned trial=0;trial<5;++trial) {
            auto r=controllerTrial(gpu,best,trial,true,condition==1,condition==2,condition==3);
            mean.fitness+=r.fitness/5; mean.food+=r.food/5; mean.spent+=r.spent/5;
        }
        constexpr const char* labels[]{"held-out","blind","no-memory","no-actuation"};
        validation<<labels[condition]<<','<<mean.fitness<<','<<mean.food<<','<<mean.spent<<'\n';
        std::cout<<"VALIDATION "<<labels[condition]<<" fitness="<<mean.fitness<<" food="<<mean.food<<" spent="<<mean.spent<<'\n';
    }
    trace.close(); atlas.close(); validation.close();
    if (!trace || !atlas || !validation) throw std::runtime_error("failed to write evolution results");
    return 0;
}
} // namespace al
