#include "inspection.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
void require(bool ok, const char* message) { if (!ok) throw std::runtime_error(message); }
}
int main() {
    using namespace al;
    try {
        // Zero, tiny and ordinary positive costs: fully paid activity is exactly
        // one. The equivalent native GPU regression previously produced > 1.
        auto funded=parametersFor(Preset::Protocells);
        for (float cost : {0.0f,1e-8f,.025f,.06f,1.0f,2.0f}) {
            funded.maintenance=funded.signalCost=funded.motionCost=cost;
            for (unsigned i=0;i<32;++i) {
                Particle p; p.energy=1; p.activator=i/31.0f; p.inhibitor=1-p.activator; p.vx=i*.1f;
                metabolize(p,funded,ResourceCell{});
                require(p.activity==1,"fully funded activity must be exactly one");
            }
        }
        // Retain strict validation and useful diagnostics for actual bad state.
        Particle invalid; invalid.id=123; invalid.activity=std::nextafter(1.0f,2.0f);
        bool diagnosed=false;
        try { validateParticles({invalid}); }
        catch (const std::invalid_argument& e) {
            const std::string message=e.what();
            diagnosed=message.find("123")!=std::string::npos && message.find("activity")!=std::string::npos && message.find("1.00000012")!=std::string::npos;
        }
        require(diagnosed,"invalid state diagnostics must identify the patch, field and precise value");
        auto params=parametersFor(Preset::Protocells);
        params.feedRate=0;
        auto particles=seedParticles(100,12);
        for (auto& p : particles) { p.x=120; p.y=120; p.energy=0; }
        auto field=seedResources();
        for (auto& cell : field) cell.fuel=0;
        field[resourceIndex(120,120)].fuel=.01f;
        allocateResources(particles,params,field);
        double taken=0,spent=0,remaining=0;
        float firstUptake=-1;
        for (auto& p : particles) {
            const auto budget=metabolize(p,params,field[resourceIndex(p.x,p.y)]);
            taken+=budget.uptake; spent+=budget.maintenance+budget.work; remaining+=p.energy;
            if (firstUptake<0) firstUptake=budget.uptake;
            require(std::abs(budget.uptake-firstUptake)<1e-8,"competition depends on particle order");
            require(p.activity==0,"unfunded work was permitted");
        }
        require(std::abs(taken-.01)<1e-6,"field allocation created or lost fuel");
        require(std::abs(taken-spent-remaining)<1e-6,"particle energy ledger does not balance");
        require(field[resourceIndex(120,120)].fuel==0,"oversubscribed cell was not exhausted");
        // Source injection is explicit, bounded, and exactly accounted.
        params.feedRate=1.5f;
        for (auto& cell : field) cell.fuel=.2f;
        double before=0,input=0,after=0;
        for (const auto& c : field) { before+=c.fuel; input+=std::min(ResourceCapacity,c.fuel+params.feedRate*TickDt*c.supply)-c.fuel; }
        allocateResources(particles,params,field);
        taken=0;
        for (auto& p : particles) taken+=metabolize(p,params,field[resourceIndex(p.x,p.y)]).uptake;
        for (const auto& c : field) after+=c.fuel;
        require(std::abs(before+input-after-taken)<1e-5,"external source ledger does not balance");
        // Resource starvation affects regulation; disabling energy restores the control.
        params.feedRate=0;
        particles=seedParticles(64,19,true);
        for (auto& p : particles) p.energy=0;
        for (auto& c : field) c.fuel=0;
        const auto starved=referenceStep(particles,params,&field);
        for (const auto& p : starved) require(p.energy==0 && p.activity==0 && p.membrane==.5f,"starved material performed active development");
        params.energyEnabled=false;
        const auto control=referenceStep(particles,params);
        require(std::any_of(control.begin(),control.end(),[](const auto& p){return p.membrane!=.5f;}),"energy ablation did not restore active work");
        // Geometry-based identity, across a periodic seam, independent of storage order.
        auto sample=seedParticles(5,8);
        sample[0].x=.5f; sample[0].y=10; sample[0].id=40; sample[0].energy=.2f;
        sample[1].x=WorldWidth-1; sample[1].y=10; sample[1].id=9; sample[1].energy=.4f;
        sample[2].x=WorldWidth-4; sample[2].y=10; sample[2].id=70; sample[2].energy=.6f;
        sample[3].x=500; sample[3].y=500; sample[3].id=100;
        sample[4].x=510; sample[4].y=500; sample[4].id=101;
        Inspection inspection; inspection.update(sample,120,4);
        auto hit=inspection.hover(-.1f,10,2);
        require(hit && hit->particle.id==40 && hit->body.id==9 && hit->body.patches==3 && hit->tick==120,"periodic body or hover detection failed");
        require(std::abs(hit->body.totalEnergy-1.2f)<1e-5,"body energy aggregation is incorrect");
        require(!inspection.hover(250,250,2),"empty space was selectable");
        std::reverse(sample.begin(),sample.end()); inspection.update(sample,121,4);
        hit=inspection.hover(.5f,10,.1f);
        require(hit && hit->body.id==9 && hit->body.patches==3,"body depends on storage order");
        sample.erase(std::remove_if(sample.begin(),sample.end(),[](const auto& p){return p.id==9;}),sample.end());
        inspection.update(sample,122,4); hit=inspection.hover(.5f,10,.1f);
        require(hit && hit->body.patches==1,"body did not split when a bridge was removed");
        inspection.clear(); require(!inspection.hover(.5f,10,10),"inspection retained a stale generation");
        // Accelerated picking must match an independent full scan, including
        // queries outside the periodic domain and radii covering every bin.
        const auto scattered=seedParticles(513,91);
        inspection.update(scattered,500,6.3f);
        for (unsigned query=0;query<80;++query) {
            const float x=static_cast<float>(query*173%1800)-400,y=static_cast<float>(query*257%1200)-300;
            const float radius=query%3==0 ? 2000.0f : query%3==1 ? 30.0f : 2.0f;
            std::optional<std::uint32_t> expected; float best=radius*radius;
            for (const auto& p : scattered) {
                const float dx=displacement(p.x-x,WorldWidth),dy=displacement(p.y-y,WorldHeight),d=dx*dx+dy*dy;
                if (d<best || (d==best && (!expected || p.id<*expected))) { best=d; expected=p.id; }
            }
            const auto actual=inspection.hover(x,y,radius);
            require(actual.has_value()==expected.has_value() && (!actual || actual->particle.id==*expected),"spatial hover differs from full-scan picking");
        }
        std::stop_source cancelled; cancelled.request_stop();
        inspection.update(scattered,999,6.3f,cancelled.get_token());
        require(inspection.tick()==500,"cancelled body analysis replaced the previous snapshot");
        auto pair=seedParticles(2,17);
        pair[0].x=.5f; pair[1].x=WorldWidth-.5f; pair[0].y=pair[1].y=100;
        pair[0].biomass=.5f; pair[1].biomass=1.5f;
        pair[0].intake=.2f; pair[1].intake=.3f; pair[0].growth=.01f; pair[1].growth=.03f;
        inspection.update(pair,501,4); const auto measured=inspection.hover(.5f,100,.1f);
        require(measured && measured->body.patches==2 && std::abs(measured->body.radius-std::sqrt(.1875f))<1e-5f &&
            std::abs(measured->body.intake-.5f)<1e-6f && std::abs(measured->body.growth-.04f)<1e-6f,
            "periodic mass-weighted body size or feeding/growth totals are incorrect");
        std::cout<<"PASS: finite-resource sharing, source/energy ledgers, starvation, energy ablation, periodic hover/body detection, fragmentation, stale snapshots\n";
    } catch (const std::exception& e) { std::cerr<<"FAIL: "<<e.what()<<'\n'; return 1; }
}
