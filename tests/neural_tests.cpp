#include "model.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <stdexcept>

namespace { void require(bool ok,const char* why) { if (!ok) throw std::runtime_error(why); } }
int main() {
    using namespace al;
    try {
        const auto bank=developmentalControllers();
        require(bank->size()==2 && bank->front().weights==defaultControllers()->front().weights &&
            bank->back().weights!=bank->front().weights,"developmental library lost its distinct validated programs");
        for (const auto& p:*bank) validateController(p);
        ControllerProgram program; std::uint32_t rng=197;
        for (auto& w:program.weights) { rng=rng*1664525u+1013904223u; w=((rng>>8)/16777216.0f-.5f)*.8f; }
        auto params=parametersFor(Preset::Tissue); params.neural=true;
        params.controllers=std::make_shared<const ControllerLibrary>(ControllerLibrary{program});
        auto p=seedParticles(1,42)[0]; p.controller=0; p.neuralMemory={.1f,-.2f,.3f,-.4f};
        Perception sense; sense.polarityX=1; FoodSample food{.2f,.4f,-.3f};
        const auto a=proposeController(p,sense,params,food);
        auto rotated=p; const float c=std::cos(.7f),s=std::sin(.7f);
        rotated.polarityX=c; rotated.polarityY=s; auto rotatedSense=sense; rotatedSense.polarityX=c; rotatedSense.polarityY=s;
        const auto b=proposeController(rotated,rotatedSense,params,{food.concentration,c*food.gradientX-s*food.gradientY,s*food.gradientX+c*food.gradientY});
        for (unsigned i=0;i<4;++i) require(std::abs(a.actions[i]-b.actions[i])<1e-6,"controller observes an absolute world orientation");
        auto blind=params; blind.blindController=true;
        const auto blindA=proposeController(p,sense,blind,food),blindB=proposeController(p,sense,blind,{.9f,-.8f,.2f});
        require(blindA.actions==blindB.actions,"food-sensing ablation leaked plant inputs");
        auto noMemory=params; noMemory.noNeuralMemory=true; auto different=p; different.neuralMemory={-.8f,.6f,.3f,.2f};
        const auto ma=proposeController(p,sense,noMemory,food),mb=proposeController(different,sense,noMemory,food);
        require(ma.actions==mb.actions && ma.memory==std::array<float,4>{},"memory ablation leaked prior state");
        require(a.actions!=proposeController(different,sense,params,food).actions,"recurrent memory cannot affect actions");
        p.neuralActions=a.actions; p.neuralRoles=a.roles; p.activity=0;
        const auto old=p.neuralMemory; commitController(p,params,a);
        require(p.neuralMemory==old && p.neuralPaid==0,"unpaid memory update was accepted");
        p.activity=1; p.neuralTicks=0; commitController(p,params,a);
        require(p.neuralTicks==5 && p.neuralMemory==a.memory && p.neuralPaid==params.neuralCost,"funded neural update was not committed");
        const auto cached=proposeController(p,sense,params,{1,-1,1});
        require(cached.actions==p.neuralActions,"controller ignored its update cadence");
        auto isolated=params; isolated.uptakeRate=isolated.feedRate=isolated.motility=isolated.contraction=0;
        isolated.growthRate=isolated.sharingRate=isolated.maintenance=isolated.signalCost=isolated.motionCost=0;
        auto agent=seedParticles(1,42); agent[0].controller=0; agent[0].energy=1; auto field=seedResources(true);
        const auto active=referenceStep(agent,isolated,&field);
        require(std::abs(active[0].energy-(1-isolated.neuralCost*TickDt))<1e-6,"neural computation was not charged to reserves");
        agent[0].energy=0; agent[0].neuralMemory={.1f,.2f,.3f,.4f};
        const auto empty=referenceStep(agent,isolated,&field);
        require(empty[0].neuralMemory==agent[0].neuralMemory && empty[0].activity==0,"energy-starved controller changed its memory");
        const auto path=std::filesystem::temp_directory_path()/("artlife-neural-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())+".aln");
        saveController(program,path.string()); const auto loaded=loadController(path.string()); std::filesystem::remove(path);
        require(loaded.weights==program.weights,"portable controller checkpoint lost weights");
        bool rejected=false; program.weights[0]=5;
        try { validateController(program); } catch (const std::invalid_argument&) { rejected=true; }
        require(rejected,"unbounded controller weights were accepted");
        std::cout<<"PASS: local-frame covariance, recurrent memory, sensor/memory controls, energy-funded updates, cadence and exact controller checkpoint roundtrip\n";
    } catch (const std::exception& e) { std::cerr<<"FAIL: "<<e.what()<<'\n'; return 1; }
}
