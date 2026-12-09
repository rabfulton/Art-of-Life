#include "life_lab.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>
using namespace al;
void require(bool ok,const char* why) { if (!ok) throw std::runtime_error(why); }
int main() {
    auto cells=seedTissue(4,42,4);
    for (auto& c:cells) { c.organism=0; c.organismGeneration=0; c.energy=.5f; }
    EcologyStats stats; stats.propagules=1;
    require(scoreLife(cells,stats).successful==0,"adult founder counted as offspring");
    for (auto& c:cells) { c.organism=0; c.organismGeneration=1; }
    require(scoreLife(cells,stats).successful==1,"connected, funded, fertile multicellular offspring was not recognized");
    auto sterile=cells; sterile[0].germline=0;
    require(scoreLife(sterile,stats).successful==0,"sterile tissue counted as a reproductive offspring");
    auto fragmented=cells;
    for (auto& c:fragmented) c.bonds.fill(NoCell);
    require(scoreLife(fragmented,stats).successful==0,"disconnected cells gamed the multicellular objective");
    auto empty=cells; for (auto& c:empty) c.energy=0;
    require(scoreLife(empty,stats).successful==0,"depleted offspring passed its reserve threshold");
    const auto one=scoreLife({cells[0]},stats);
    require(one.successful==0 && one.fitness<.1,"single-cell shedding dominated the developmental objective");
    auto foreign=cells; foreign.back().organism=99;
    require(scoreLife(foreign,stats).successful==0,"a connection to foreign tissue completed an offspring body");
    auto full=stats; full.capacityHits=1;
    require(scoreLife(cells,full).fitness==-1,"particle saturation remained a valid fitness strategy");
    auto p=parametersFor(Preset::Tissue); p.signals=false; p.pursuit=p.contraction=p.growthRate=p.sharingRate=0;
    p.differentiation=false; p.uptakeRate=p.maintenance=p.motionCost=p.signalCost=p.feedRate=0;
    auto c=seedTissue(1,42,1)[0]; c.energy=1; c.activator=.05f;
    auto field=seedResources(true); auto other=field;
    const auto low=referenceStep({c},p,&field)[0]; c.activator=.95f;
    const auto high=referenceStep({c},p,&other)[0];
    require(std::abs(low.vx-high.vx)<1e-6f && std::abs(low.vy-high.vy)<1e-6f,"Tissue motor still uses the global chemical throttle");
    p.active=true; c.activator=.05f; field=other;
    const auto legacyLow=referenceStep({c},p,&field)[0]; c.activator=.95f;
    const auto legacyHigh=referenceStep({c},p,&other)[0];
    require(std::hypot(legacyHigh.vx,legacyHigh.vy)>10*std::hypot(legacyLow.vx,legacyLow.vy),"legacy activation-gated comparison was lost");
    std::cout<<"PASS: connected fertile offspring scoring, founder/sterile/fragmented/depleted controls and removal of the Tissue chemical motor throttle\n";
}
