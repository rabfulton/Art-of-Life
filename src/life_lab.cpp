#include "life_lab.hpp"
#include "gpu.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace al {
namespace {
struct Random {
    unsigned state;
    float uniform() { state=state*1664525u+1013904223u; return (state>>8)/16777216.0f; }
    float normal() { return std::sqrt(-2*std::log(std::max(1e-7f,uniform())))*std::cos(6.283185307f*uniform()); }
};
struct Candidate { ControllerProgram program; LifeResult a,b; double fitness{}; bool evaluated=false; };
void mutate(ControllerProgram& program,Random& r,float sigma,unsigned mutations) {
    for (unsigned i=0;i<mutations;++i) {
        auto& w=program.weights[static_cast<unsigned>(r.uniform()*NeuralWeights)];
        w=std::clamp(w+sigma*r.normal(),-4.0f,4.0f);
    }
}
}
LifeResult lifeTrial(Gpu& gpu,const ControllerProgram& program,unsigned seed,unsigned seconds,
    bool blind,bool noMemory,bool noActuation,bool noBudding,bool normalGrowth) {
    validateController(program);
    if (seconds<60 || seconds>240) throw std::invalid_argument("life episode must be 60..240 seconds");
    auto p=parametersFor(Preset::Tissue); p.neural=p.propagules=true; p.budding=!noBudding;
    p.controllers=std::make_shared<const ControllerLibrary>(ControllerLibrary{program});
    p.blindController=blind; p.noNeuralMemory=noMemory; p.noNeuralActuation=noActuation;
    p.mutationRate=0; p.pursuit=0; p.growthRate=normalGrowth ? .08f : .16f;
    auto cells=seedTissue(1,seed,1); auto& founder=cells[0];
    founder.x=512; founder.y=320; founder.controller=0;
    founder.genome=packGenome(.45f,.65f,.45f,.7f);
    auto field=seedResources(true,seed);
    for (unsigned y=18;y<22;++y) for (unsigned x=30;x<34;++x) field[x+y*ResourceWidth].plants=std::max(4.0f,field[x+y*ResourceWidth].plants);
    gpu.seed(cells,true,512,&field);
    unsigned ticks=seconds*120;
    while (ticks) { const auto n=std::min(8u,ticks); gpu.advance(n,p); ticks-=n; }
    const auto final=gpu.readParticles(); validateParticles(final,true);
    auto result=scoreLife(final,gpu.readEcologyStats());
    for (const auto& c:gpu.readResources()) result.food+=c.grazed;
    return result;
}
int evolveLife(Gpu& gpu,const std::string& prefix,unsigned generations,unsigned population,unsigned seed,unsigned seconds) {
    if (!generations || population<4 || population>64 || seconds<60 || seconds>240)
        throw std::invalid_argument("life search requires population 4..64 and episodes of 60..240 seconds");
    if (auto parent=std::filesystem::path(prefix).parent_path();!parent.empty()) std::filesystem::create_directories(parent);
    Random random{seed^0x4c1f3b21u}; std::vector<Candidate> candidates(population);
    const auto baseline=defaultControllers()->front();
    for (unsigned i=0;i<population;++i) {
        candidates[i].program=i==1 ? ControllerProgram{} : baseline;
        if (i>1) mutate(candidates[i].program,random,.16f,72);
    }
    std::ofstream trace(prefix+"-life-evolution.csv");
    if (!trace) throw std::runtime_error("cannot open life evolution trace");
    trace<<"generation,fitness,successful,buds,reproductive,generation_reached,food,living,saturated\n";
    for (unsigned generation=0;generation<generations;++generation) {
        for (auto& c:candidates) if (!c.evaluated) {
            c.a=lifeTrial(gpu,c.program,17,seconds); c.b=lifeTrial(gpu,c.program,42,seconds);
            c.fitness=(c.a.fitness+c.b.fitness)*.5; c.evaluated=true;
        }
        std::sort(candidates.begin(),candidates.end(),[](const auto& a,const auto& b){return a.fitness>b.fitness;});
        const auto& best=candidates.front(); const auto& a=best.a; const auto& b=best.b;
        trace<<generation<<','<<best.fitness<<','<<(a.successful+b.successful)*.5<<','<<(a.buds+b.buds)*.5<<','
            <<(a.reproductive+b.reproductive)*.5<<','<<std::max(a.generation,b.generation)<<','<<(a.food+b.food)*.5<<','
            <<(a.living+b.living)*.5<<','<<a.saturated+b.saturated<<'\n'; trace.flush();
        saveController(best.program,prefix+"-best.aln");
        std::cout<<"LIFE generation="<<generation<<" fitness="<<best.fitness<<" successful="<<(a.successful+b.successful)*.5
            <<" buds="<<(a.buds+b.buds)*.5<<'\n'<<std::flush;
        if (generation+1==generations) break;
        auto next=candidates; const unsigned elite=std::max(2u,population/4);
        for (unsigned i=elite;i<population;++i) {
            const auto parent=std::min(elite-1,static_cast<unsigned>(random.uniform()*elite));
            next[i]=candidates[parent]; next[i].evaluated=false;
            if (random.uniform()<.2f) {
                const auto other=std::min(elite-1,static_cast<unsigned>(random.uniform()*elite));
                for (unsigned w=0;w<NeuralWeights;++w) next[i].program.weights[w]=.5f*(next[i].program.weights[w]+candidates[other].program.weights[w]);
            }
            mutate(next[i].program,random,random.uniform()<.15f ? .4f : .12f,16+static_cast<unsigned>(random.uniform()*48));
        }
        candidates=std::move(next);
    }
    trace.close(); if (!trace) throw std::runtime_error("failed to write life search trace");
    return validateLife(gpu,candidates.front().program,prefix,seconds);
}
int validateLife(Gpu& gpu,const ControllerProgram& selected,const std::string& prefix,unsigned seconds) {
    const auto baseline=defaultControllers()->front();
    if (auto parent=std::filesystem::path(prefix).parent_path();!parent.empty()) std::filesystem::create_directories(parent);
    std::ofstream validation(prefix+"-life-validation.csv");
    validation<<"condition,seed,fitness,successful,buds,reproductive,generation,food,reserves,living,saturated\n";
    for (unsigned condition=0;condition<9;++condition) for (unsigned testSeed:{91u,123u,271u}) {
        auto program=condition==1 ? baseline : selected;
        if (condition>=7) for (unsigned head=2;head<8;++head) if (condition==7 || head==4)
            for (unsigned w=0;w<13;++w) program.weights[204+13*head+w]=baseline.weights[204+13*head+w];
        const auto r=lifeTrial(gpu,program,testSeed,seconds,condition==2,condition==3,condition==4,condition==5,condition==6);
        constexpr const char* names[]{"selected","navigation-baseline","blind","no-memory","no-actuation","no-budding","normal-growth","body-heads-reset","growth-head-reset"};
        validation<<names[condition]<<','<<testSeed<<','<<r.fitness<<','<<r.successful<<','<<r.buds<<','<<r.reproductive<<','
            <<r.generation<<','<<r.food<<','<<r.reserves<<','<<r.living<<','<<r.saturated<<'\n';
        std::cout<<"LIFE VALIDATION "<<names[condition]<<" seed="<<testSeed<<" fitness="<<r.fitness<<" successful="<<r.successful<<" buds="<<r.buds<<'\n'<<std::flush;
    }
    validation.close();
    if (!validation) throw std::runtime_error("failed to write life validation results");
    return 0;
}
}
