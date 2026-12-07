#include "model.hpp"
#include "inspection.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <unordered_set>

namespace {
void require(bool ok,const char* message) { if (!ok) throw std::runtime_error(message); }
double delta(double a) { return a-std::floor(a/6.283185307179586+.5)*6.283185307179586; }
double potential(const std::vector<al::Particle>& cells,const al::Parameters& params) {
    using namespace al; const auto index=indexCells(cells); double energy=0;
    for (const auto& p:cells) {
        for (unsigned a=0;a<BondSlots;++a) if (p.bonds[a]!=NoCell) {
            const auto& q=*index.at(p.bonds[a]);
            const double dx=q.x-p.x,dy=q.y-p.y,d=std::hypot(dx,dy);
            if (p.id<q.id) energy+=.5*params.bondStrength*std::pow(d-p.bondLengths[a],2);
            for (unsigned b=a+1;b<BondSlots;++b) if (p.bonds[b]!=NoCell) {
                const auto& r=*index.at(p.bonds[b]);
                const double angle=delta(std::atan2(double(r.y-p.y),double(r.x-p.x))-std::atan2(dy,dx)-(p.bondAngles[b]-p.bondAngles[a]));
                energy+=.5*params.bendStrength*angle*angle;
            }
        }
    }
    return energy;
}
al::Parameters isolated() {
    auto p=al::parametersFor(al::Preset::Tissue);
    p.radius=4; p.pursuit=p.motility=p.chemotaxis=p.contraction=p.pressure=p.repulsion=0;
    p.response=p.roleResponse=p.sharingRate=p.maintenance=p.motionCost=p.signalCost=0;
    p.uptakeRate=p.feedRate=p.growthRate=p.mutationRate=0; p.signals=false;
    return p;
}
}
int main() {
    using namespace al;
    try {
        auto params=isolated(); auto cells=seedParticles(4,42);
        for (unsigned i=0;i<4;++i) { cells[i].id=100003+i*197; cells[i].x=400; cells[i].y=300; }
        cells[1].x+=5; cells[2].y+=5; cells[3].x-=5;
        for (unsigned i=1;i<4;++i) connectCells(cells[0],cells[i]);
        for (const auto& p:cells) {
            auto f=structuralForce(p,indexCells(cells),params);
            require(std::hypot(f.x,f.y)<1e-4,"rest structure has spurious force");
        }
        cells[1].x+=.7f; cells[2].x+=.8f; cells[2].y-=.3f;
        auto index=indexCells(cells); double fx=0,fy=0,torque=0;
        for (unsigned i=0;i<cells.size();++i) {
            const auto f=structuralForce(cells[i],index,params);
            fx+=f.x; fy+=f.y; torque+=(cells[i].x-400)*f.y-(cells[i].y-300)*f.x;
            for (unsigned axis=0;axis<2;++axis) {
                auto plus=cells,minus=cells;
                auto& a=axis ? plus[i].y : plus[i].x; auto& b=axis ? minus[i].y : minus[i].x;
                a+=.002f; b-=.002f;
                const double expected=-(potential(plus,params)-potential(minus,params))/(a-b);
                require(std::abs(expected-(axis ? f.y : f.x))<.006,"structural force disagrees with elastic-energy gradient");
            }
        }
        require(std::hypot(fx,fy)<1e-4 && std::abs(torque)<1e-3,"elastic forces create net force or torque");
        const auto original=cells; std::reverse(cells.begin(),cells.end());
        for (const auto& p:cells) {
            const auto a=structuralForce(p,indexCells(cells),params),b=structuralForce(p,indexCells(original),params);
            require(std::hypot(a.x-b.x,a.y-b.y)<1e-6,"connections depend on particle storage order");
        }
        const float angle=.7f,c=std::cos(angle),s=std::sin(angle);
        auto rotated=original;
        for (auto& p:rotated) { const float x=p.x-400,y=p.y-300; p.x=wrap(1020+c*x-s*y,WorldWidth); p.y=wrap(638+s*x+c*y,WorldHeight); }
        for (unsigned i=0;i<original.size();++i) {
            auto a=structuralForce(original[i],indexCells(original),params),b=structuralForce(rotated[i],indexCells(rotated),params);
            require(std::hypot(b.x-c*a.x+s*a.y,b.y-s*a.x-c*a.y)<.001,"structural forces violate rotation or periodic translation covariance");
        }
        cells=original; cells[1].x+=50; auto old=indexCells(cells); float ax=0,ay=0;
        auto torn=cells[0]; updateStructure(torn,old,params,ax,ay);
        require(std::find(torn.bonds.begin(),torn.bonds.end(),cells[1].id)==torn.bonds.end(),"overstretched connection did not break");
        auto missing=original; missing.erase(missing.begin()+1); auto orphan=missing[0];
        updateStructure(orphan,indexCells(missing),params,ax,ay);
        require(bondDegree(orphan)==2,"dead or wounded cell left a tether");

        auto parent=seedParticles(1,42)[0]; parent.x=100; parent.y=200; parent.biomass=1.9f; parent.energy=1;
        parent.id=50001; cells={parent}; EcologyStats stats; stats.nextId=90017; auto food=seedResources(true);
        ecologyStep(cells,params,food,stats,8);
        require(cells.size()==2 && cells[0].bonds[0]==cells[1].id && cells[1].bonds[0]==parent.id,"division failed to inherit reciprocal parent/daughter connection");
        require(std::abs(cells[0].biomass+cells[1].biomass-parent.biomass)<1e-6 &&
            std::abs(cells[0].energy+cells[1].energy-(parent.energy-.04f))<1e-6 &&
            std::abs((cells[0].x+cells[1].x)*.5f-parent.x)<1e-5 &&
            std::abs((cells[0].y+cells[1].y)*.5f-parent.y)<1e-5,"directional division violates mass, reserve or centre budget");
        Inspection inspection; inspection.update(cells,1,1,{},true);
        require(inspection.hover(cells[0].x,cells[0].y,1)->body.patches==2,"structural inspector ignored a connection outside contact radius");

        auto memory=seedParticles(17,42);
        for (unsigned i=0;i<memory.size();++i) { memory[i].x=400+5*i; memory[i].y=300; if (i) connectCells(memory[i-1],memory[i]); }
        for (unsigned i=0;i<memory.size();++i) memory[i].y+=(i&1) ? .6f : -.6f;
        auto noMemory=memory; auto noAngles=params; noAngles.bendStrength=0;
        auto field=seedResources(true),controlField=field;
        for (unsigned tick=0;tick<600;++tick) {
            memory=gridStep(memory,params,&field); noMemory=gridStep(noMemory,noAngles,&controlField);
        }
        const auto remembered=potential(memory,params),forgotten=potential(noMemory,params);
        require(remembered<forgotten*.1,"angular memory did not restore disturbed anatomy against its ablation");
        auto refuge=params; refuge.uptakeRate=2; refuge.plantGrowth=refuge.plantSpread=0;
        auto grazers=seedParticles(32,42); auto plants=seedResources(true);
        for (auto& plant:plants) plant.plants=.45f;
        for (auto& grazer:grazers) { grazer.x=100; grazer.y=200; grazer.energy=0; }
        allocateResources(grazers,refuge,plants); const auto cell=resourceIndex(100,200);
        double uptake=0; for (auto& grazer:grazers) uptake+=metabolize(grazer,refuge,plants[cell]).uptake;
        require(plants[cell].plants>=refuge.plantRefuge-1e-6f && std::abs(uptake-.05)<1e-5 &&
            std::abs(uptake+plants[cell].plants-.45)<1e-6,"protected roots violated grazing or nutrient budgets");
        for (auto& plant:plants) plant.plants=.2f;
        allocateResources(grazers,refuge,plants);
        require(plants[cell].plants==.2f && plants[cell].grazed<.050001f,"root refuge invented plant biomass");
        auto growing=seedParticles(1,42)[0]; growing.food=.05f; growing.energy=1;
        auto growth=params; growth.growthRate=.12f; grow(growing,growth);
        require(growing.growth==0,"tissue expanded through local food depletion");
        growing.food=.5f; grow(growing,growth);
        require(growing.growth>0 && growing.energy<1,"food-rich tissue did not resume funded growth");
        const auto founders=seedTissue(513,17); validateParticles(founders);
        require(founders.size()==513 && std::all_of(founders.begin(),founders.end(),[](auto& p){return bondDegree(p)<=3;}),"invalid procedural tissue founders");
        std::cout<<"PASS: elastic-energy gradient, force/torque balance, rotation/seams, stable IDs/permutations, fractures/deaths, directional division budgets, graph inspection; residual shape energy "
            <<remembered<<" vs "<<forgotten<<" without angle memory\n";
    } catch (const std::exception& e) { std::cerr<<"FAIL: "<<e.what()<<'\n'; return 1; }
}
