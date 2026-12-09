#pragma once
#include "model.hpp"
namespace al {
class Gpu;
struct LifeResult {
    double fitness{},food{},reserves{};
    unsigned successful{},buds{},reproductive{},generation{},living{},saturated{};
};
LifeResult scoreLife(const std::vector<Particle>& cells,const EcologyStats& stats);
LifeResult lifeTrial(Gpu& gpu,const ControllerProgram& program,unsigned seed,unsigned seconds=120,
    bool blind=false,bool noMemory=false,bool noActuation=false,bool noBudding=false,bool normalGrowth=false);
int validateLife(Gpu& gpu,const ControllerProgram& program,const std::string& prefix,unsigned seconds);
int evolveLife(Gpu& gpu,const std::string& prefix,unsigned generations,unsigned population,unsigned seed,unsigned seconds);
}
