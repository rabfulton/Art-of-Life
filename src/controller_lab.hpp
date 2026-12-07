#pragma once
#include "model.hpp"
#include <string>
namespace al {
class Gpu;
struct ControllerTrial { double fitness{},food{},spent{},motor{},turn{}; };
ControllerTrial controllerTrial(Gpu& gpu,const ControllerProgram& program,unsigned episode,bool heldOut=false,
    bool blind=false,bool noMemory=false,bool noActuation=false);
int evolveControllers(Gpu& gpu,const std::string& prefix,unsigned generations,unsigned population,std::uint32_t seed);
int neuralExperiments(Gpu& gpu);
}
