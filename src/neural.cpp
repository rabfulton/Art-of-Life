#include "model.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <limits>
#include <locale>
#include <stdexcept>

namespace al {
namespace {
float activate(float x) { return x/(1+std::abs(x)); }
float bound(float x) { return std::clamp(x,-1.0f,1.0f); }
}
void validateController(const ControllerProgram& program) {
    for (float w:program.weights) if (!std::isfinite(w) || std::abs(w)>4)
        throw std::invalid_argument("controller weights must be finite and within [-4,4]");
}
std::shared_ptr<const ControllerLibrary> defaultControllers() {
    static const std::array<float,NeuralWeights> weights{
#include "default_controller.inc"
    };
    static const auto library=std::make_shared<const ControllerLibrary>(ControllerLibrary{ControllerProgram{weights}});
    return library;
}
bool neuralActive(const Particle& p,const Parameters& params) {
    return params.neural && params.controllers && p.controller<params.controllers->size();
}
std::shared_ptr<const ControllerLibrary> developmentalControllers() {
    static const std::array<float,NeuralWeights> weights{
#include "developer_controller.inc"
    };
    static const auto library=std::make_shared<const ControllerLibrary>(ControllerLibrary{
        defaultControllers()->front(),ControllerProgram{weights}});
    return library;
}
float neuralMotor(const Particle& p,const Parameters& params) {
    return neuralActive(p,params) ? .75f*(1+p.neuralActions[1]) : 1;
}
NeuralProposal proposeController(const Particle& p,const Perception& sense,const Parameters& params,FoodSample food) {
    NeuralProposal proposal{p.neuralMemory,p.neuralActions,p.neuralRoles};
    if (!neuralActive(p,params)) return proposal;
    if (p.neuralTicks) {
        if (params.noNeuralActuation) { proposal.actions={0,-1,-1,0}; proposal.roles={-1,0,0,0}; }
        return proposal;
    }
    const float gradient=std::sqrt(food.gradientX*food.gradientX+food.gradientY*food.gradientY+.01f);
    std::array<float,NeuralInputs+NeuralMemory> inputs{
        2*p.energy-1,params.blindController ? 0 : 2*food.concentration-1,
        params.blindController ? 0 : (food.gradientX*p.polarityX+food.gradientY*p.polarityY)/gradient,
        params.blindController ? 0 : (food.gradientY*p.polarityX-food.gradientX*p.polarityY)/gradient,
        2*p.membrane-1,2*p.bondCount/3-1,2*std::min(1.0f,p.bondStrain)-1,
        2*p.activator-1,2*p.inhibitor-1,bound(p.energyFlux),
        bound(sense.polarityX*p.polarityX+sense.polarityY*p.polarityY),p.biomass-1};
    for (unsigned i=0;i<NeuralMemory;++i) inputs[NeuralInputs+i]=params.noNeuralMemory ? 0 : p.neuralMemory[i];
    const auto& weights=(*params.controllers)[p.controller].weights;
    std::array<float,NeuralHidden> hidden{}; unsigned cursor=0;
    for (auto& h:hidden) {
        float sum=0; for (float input:inputs) sum+=weights[cursor++]*bound(input);
        h=activate(sum+weights[cursor++]);
    }
    std::array<float,NeuralOutputs> outputs{};
    for (auto& output:outputs) {
        float sum=0; for (float h:hidden) sum+=weights[cursor++]*h;
        output=activate(sum+weights[cursor++]);
    }
    for (unsigned i=0;i<4;++i) {
        proposal.actions[i]=outputs[i]; proposal.roles[i]=outputs[4+i];
        proposal.memory[i]=params.noNeuralMemory ? 0 : .75f*p.neuralMemory[i]+.25f*outputs[8+i];
    }
    if (params.noNeuralActuation) { proposal.actions={0,-1,-1,0}; proposal.roles={-1,0,0,0}; }
    return proposal;
}
void commitController(Particle& p,const Parameters& params,const NeuralProposal& proposal) {
    if (!neuralActive(p,params)) { p.neuralTicks=0; p.neuralPaid=0; return; }
    for (unsigned i=0;i<4;++i) p.neuralMemory[i]=params.noNeuralMemory ? 0 :
        p.neuralMemory[i]+p.activity*(proposal.memory[i]-p.neuralMemory[i]);
    p.neuralTicks=p.neuralTicks ? p.neuralTicks-1 : NeuralPeriod-1;
    p.neuralPaid=params.neuralCost*p.activity;
}
ControllerProgram loadController(const std::string& path) {
    std::ifstream stream(path); stream.imbue(std::locale::classic());
    if (!stream) throw std::runtime_error("cannot open controller: "+path);
    std::string magic; unsigned version=0,inputs=0,memory=0,hidden=0,outputs=0;
    stream>>magic>>version>>inputs>>memory>>hidden>>outputs;
    if (magic!="ARTLIFE_CONTROLLER" || version!=1 || inputs!=NeuralInputs || memory!=NeuralMemory || hidden!=NeuralHidden || outputs!=NeuralOutputs)
        throw std::invalid_argument("unsupported controller format or network dimensions");
    ControllerProgram program;
    for (auto& w:program.weights) if (!(stream>>w)) throw std::invalid_argument("controller has missing or invalid weights");
    std::string extra; if (stream>>extra) throw std::invalid_argument("controller has trailing data");
    validateController(program); return program;
}
void saveController(const ControllerProgram& program,const std::string& path) {
    validateController(program); std::ofstream stream(path); stream.imbue(std::locale::classic());
    if (!stream) throw std::runtime_error("cannot write controller: "+path);
    stream<<"ARTLIFE_CONTROLLER 1 "<<NeuralInputs<<' '<<NeuralMemory<<' '<<NeuralHidden<<' '<<NeuralOutputs<<'\n';
    stream<<std::setprecision(std::numeric_limits<float>::max_digits10);
    for (unsigned i=0;i<NeuralWeights;++i) stream<<program.weights[i]<<((i+1)%12 ? ' ' : '\n');
    stream.close(); if (!stream) throw std::runtime_error("failed to save controller: "+path);
}
} // namespace al
