#include "model.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

using namespace al;
void require(bool value,const char* why) { if (!value) throw std::runtime_error(why); }
std::vector<Particle> mother() {
    auto cells=seedTissue(4,42,4);
    for (auto& p:cells) { p.bonds.fill(NoCell); p.bondLengths.fill(0); p.bondAngles.fill(0); p.bondCount=0;
        p.x=100; p.y=100; p.energy=1; p.biomass=.9f; p.controller=0; }
    cells[1].x=105; cells[2].x=95; cells[3].y=105;
    for (unsigned i=1;i<4;++i) connectCells(cells[0],cells[i]);
    cells[0].biomass=1.9f; cells[0].organismAge=cells[0].budClock=45;
    cells[0].neuralMemory.fill(.4f); cells[0].neuralActions.fill(.3f);
    return cells;
}
int main() {
    auto params=parametersFor(Preset::Tissue); params.propagules=true; params.mutationRate=1;
    const auto initial=mother();
    for (unsigned scene=0;scene<7;++scene) {
        auto p=params; auto cells=initial; EcologyStats stats; stats.nextId=4; auto field=seedResources(true);
        if (scene==1) p.budding=false;
        if (scene==2) cells[0].energy=.84f;
        if (scene==3) cells[0].budClock=1;
        if (scene==4) cells[0].activity=.79f;
        if (scene==5) p.growthRate=0;
        const unsigned capacity=scene==6 ? 4 : 16;
        const auto before=cells[0];
        ecologyStep(cells,p,field,stats,capacity); validateParticles(cells);
        if (scene) {
            require(cells.size()==4 && stats.propagules==0,"unfunded, disabled, cooling or capacity-blocked reproduction succeeded");
            require(cells[0].energy==before.energy && cells[0].biomass==before.biomass,"rejected birth charged its parent");
            continue;
        }
        require(cells.size()==5 && stats.propagules==1 && stats.births==1 && stats.mutations==1,"funded mature germline failed to bud");
        const auto& m=cells[0]; const auto& c=cells.back();
        require(c.organism==c.id && c.organismParent==m.organism && c.organismGeneration==1 && c.germline==1,
            "new propagule did not establish a daughter lineage");
        require(m.germline==1 && m.budClock==0 && m.organismAge>=45 && c.organismAge==0 && c.budClock==0,
            "mother/offspring clocks or germline inheritance are wrong");
        require(c.controller==m.controller && c.parentId==m.id && c.generation==m.generation+1 &&
            (c.genome!=m.genome || c.regulatoryGenome!=m.regulatoryGenome),"reproductive inheritance/mutation failed");
        require(bondDegree(c)==0 && m.bonds==initial[0].bonds,"bud remained structurally attached or rewired its parent");
        require(c.neuralMemory==std::array<float,4>{} && c.neuralActions==std::array<float,4>{} && c.neuralTicks==0,
            "offspring inherited developed neural state");
        require(std::abs(m.biomass+c.biomass-1.9f)<1e-6 && std::abs(m.energy+c.energy-(1-BudCost))<1e-6,
            "propagule created biomass or reserves");
        require(std::abs(displacement((m.x+c.x)*.5f-initial[0].x,WorldWidth))<1e-5 &&
            std::abs(displacement((m.y+c.y)*.5f-initial[0].y,WorldHeight))<1e-5,"local division moved the pair centre");
        require(transportWeight(m,c,p)==0 && transportWeight(m,cells[3],p)>0,"reserve sharing crossed a developmental lineage boundary");
    }
    {
        auto cells=seedTissue(1,42,1); auto& m=cells[0]; m.biomass=1.9f; m.energy=.8f;
        m.controller=0; m.neuralMemory.fill(.3f); EcologyStats stats; stats.nextId=1; auto field=seedResources(true);
        ecologyStep(cells,params,field,stats,16);
        const auto& c=cells.back();
        require(cells.size()==2 && !stats.propagules && !stats.mutations && c.genome==cells[0].genome &&
            c.regulatoryGenome==cells[0].regulatoryGenome && c.organism==cells[0].organism &&
            c.germline==0 && c.neuralMemory==cells[0].neuralMemory && bondDegree(c)==1,"somatic division changed inherited identity or duplicated germline");
    }
    for (unsigned size:{1u,4u,8u,128u}) {
        const auto cells=seedTissue(257,91,size); unsigned germs=0;
        for (const auto& c:cells) { germs+=c.germline; require(c.organism==c.id/size*size,"founder lineage assignment differs from cohort"); }
        require(germs==(257+size-1)/size,"founder seeding did not assign exactly one reproductive cell");
    }
    std::cout<<"PASS: paid detached buds, blocked-birth budgets, developmental ancestry, germline/soma separation, faithful somatic DNA, state reset and lineage-limited sharing\n";
}
