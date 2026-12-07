#include "controller_lab.hpp"
#include "gpu.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace al {
int neuralExperiments(Gpu& gpu) {
    ControllerLibrary library(2);
    std::uint32_t rng=7123;
    for (auto& program:library) for (auto& w:program.weights) {
        rng=rng*1664525u+1013904223u; w=((rng>>8)/16777216.0f-.5f)*.8f;
    }
    for (unsigned scene=0;scene<9;++scene) {
        auto params=parametersFor(Preset::Tissue); params.neural=true;
        params.controllers=std::make_shared<const ControllerLibrary>(library);
        params.growthRate=params.mutationRate=params.feedRate=params.uptakeRate=params.sharingRate=params.pursuit=0;
        params.blindController=scene==5; params.noNeuralMemory=scene==6; params.noNeuralActuation=scene==7;
        auto initial=seedTissue(scene==3 ? 1 : 7,42);
        for (auto& p:initial) {
            p.controller=scene==8 ? NoCell : p.id%2; p.energy=scene==3 ? 0 : .8f;
            p.neuralMemory={.1f,-.2f,.3f,-.4f};
            if (scene==2) { p.x=wrap(p.x+400,WorldWidth); p.y=wrap(p.y+600,WorldHeight); }
        }
        if (scene==3) params.maintenance=.02f;
        auto field=seedResources(true,42); const auto original=field; auto expected=initial;
        const unsigned ticks=(scene==1 || scene>=5) ? 32 : 1;
        for (unsigned tick=0;tick<ticks;++tick) expected=referenceStep(expected,params,&field);
        gpu.seed(initial,true,32,&original);
        for (unsigned tick=0;tick<ticks;) { unsigned batch=std::min(8u,ticks-tick); gpu.advance(batch,params); tick+=batch; }
        auto actual=gpu.readParticles();
        const auto order=[](const auto& a,const auto& b){return a.id<b.id;};
        std::sort(actual.begin(),actual.end(),order); std::sort(expected.begin(),expected.end(),order);
        float error=0;
        if (actual.size()!=expected.size()) throw std::runtime_error("neural reference population mismatch");
        for (unsigned i=0;i<actual.size();++i) {
            const auto& a=actual[i]; const auto& b=expected[i];
            if (a.controller!=b.controller || a.neuralTicks!=b.neuralTicks) throw std::runtime_error("neural program/clock mismatch");
            error=std::max({error,std::abs(displacement(a.x-b.x,WorldWidth)),std::abs(displacement(a.y-b.y,WorldHeight)),
                std::abs(a.vx-b.vx),std::abs(a.vy-b.vy),std::abs(a.energy-b.energy),std::abs(a.tension-b.tension),
                std::abs(a.feeding-b.feeding),std::abs(a.movement-b.movement),std::abs(a.neuralPaid-b.neuralPaid)});
            for (unsigned k=0;k<4;++k) error=std::max({error,std::abs(a.neuralMemory[k]-b.neuralMemory[k]),
                std::abs(a.neuralActions[k]-b.neuralActions[k]),std::abs(a.neuralRoles[k]-b.neuralRoles[k])});
        }
        if (error>.025f) throw std::runtime_error("GPU neural controller differs from CPU reference");
        if (scene==3 && (actual[0].vx!=0 || actual[0].vy!=0 || actual[0].neuralMemory!=initial[0].neuralMemory))
            throw std::runtime_error("unfunded neural actuation or memory update");
        validateParticles(actual);
        std::cout<<"GPU neural scene "<<scene<<": maximum component error "<<error<<'\n';
    }
    const auto program=defaultControllers()->front();
    double food=0,blindFood=0,noMemoryFood=0;
    for (unsigned trial=0;trial<5;++trial) {
        food+=controllerTrial(gpu,program,trial,true).food/5;
        blindFood+=controllerTrial(gpu,program,trial,true,true).food/5;
        noMemoryFood+=controllerTrial(gpu,program,trial,true,false,true).food/5;
    }
    if (food<.5 || blindFood>food*.5) throw std::runtime_error("evolved navigation controller lost its held-out food-sensing advantage");
    std::cout<<"GPU evolved forager: unseen mean intake "<<food<<", blind "<<blindFood<<", no memory "<<noMemoryFood<<'\n';
    std::cout<<"PASS: GPU recurrent reference, shared programs, update cadence, paid/starved controls and sensing/memory/actuation ablations\n";
    return 0;
}
} // namespace al
