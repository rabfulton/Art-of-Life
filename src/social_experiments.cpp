#include "social_experiments.hpp"
#include "gpu.hpp"
#include "overlay.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace al {
namespace {
void require(bool ok,const char* why) { if (!ok) throw std::runtime_error(why); }
void advance(Gpu& gpu,unsigned ticks,const Parameters& params) {
    while (ticks) { const auto n=std::min(8u,ticks); gpu.advance(n,params); ticks-=n; }
}
Parameters isolated() {
    auto p=parametersFor(Preset::Ecosystem);
    p.motility=p.chemotaxis=p.contraction=p.response=p.roleResponse=0;
    p.signals=false; p.differentiation=false;
    p.uptakeRate=p.feedRate=p.sharingRate=p.growthRate=p.plantGrowth=p.plantSpread=0;
    p.maintenance=.02f; p.signalCost=0; p.motionCost=.05f;
    return p;
}
double centre(const std::vector<Particle>& state,unsigned family) {
    double sum=0; unsigned n=0;
    for (const auto& p:state) if (p.species==family) { sum+=displacement(p.x-400,WorldWidth); ++n; }
    return 400+sum/std::max(1u,n);
}
double energy(const std::vector<Particle>& state) { double sum=0; for (const auto& p:state) sum+=p.energy; return sum; }
}
int socialExperiments(Gpu& gpu,const std::string& capturePrefix) {
    for (unsigned scene=0;scene<4;++scene) {
        auto params=isolated(); auto initial=seedEcosystem(scene==2 ? 257 : 2,42);
        for (auto& p:initial) {
            p.species=p.id%2; p.x=400+40*(p.id%2); p.y=320;
            p.energy=scene==3 ? 0 : 1; p.genome=packGenome(.1f,.5f,.4f,.95f);
        }
        if (scene==1) { initial[0].x=WorldWidth-20; initial[1].x=20; }
        if (scene==2) for (auto& p:initial) { p.species=p.id%4; p.x=100+(p.id%17)*.03f; p.y=100+(p.id/17)*.03f; }
        auto field=seedResources(true,42); const auto originalField=field;
        auto expected=initial; const unsigned ticks=scene==0 ? 32 : 1;
        for (unsigned tick=0;tick<ticks;++tick) expected=referenceStep(expected,params,&field);
        gpu.seed(initial,true,static_cast<unsigned>(initial.size()),&originalField); advance(gpu,ticks,params);
        auto actual=gpu.readParticles();
        const auto order=[](const auto& a,const auto& b){return a.id<b.id;};
        std::sort(actual.begin(),actual.end(),order); std::sort(expected.begin(),expected.end(),order);
        float error=0;
        for (unsigned i=0;i<actual.size();++i) error=std::max({error,std::abs(actual[i].vx-expected[i].vx),
            std::abs(actual[i].vy-expected[i].vy),std::abs(actual[i].energy-expected[i].energy),
            std::abs(displacement(actual[i].x-expected[i].x,WorldWidth)),std::abs(displacement(actual[i].y-expected[i].y,WorldHeight))});
        require(error<.025f,"GPU social steering differs from CPU reference");
        if (scene==3) require(actual[0].vx==0 && actual[1].vx==0,"GPU permitted unpaid pursuit");
        std::cout<<"GPU social scene "<<scene<<": maximum component error "<<error<<'\n';
    }
    auto params=isolated();
    auto initial=seedParticles(64,42);
    for (auto& p:initial) {
        const unsigned j=p.id%32;
        const float angle=j*2.39996323f,r=std::sqrt(j+.5f);
        p.species=p.id/32; p.x=400+48*p.species+std::cos(angle)*r; p.y=320+std::sin(angle)*r;
        p.genome=packGenome(.1f,.5f,.4f,.95f); p.biomass=.9f; p.energy=1;
    }
    const auto field=seedResources(true,42); auto passive=params; passive.pursuit=0;
    gpu.seed(initial,true,64,&field); advance(gpu,600,passive); auto settled=gpu.readParticles();
    for (auto& p:settled) { p.energy=1; p.vx=p.vy=0; }
    gpu.seed(settled,true,64,&field);
    const auto capture=[&](unsigned tick) {
        if (capturePrefix.empty()) return;
        Overlay overlay; UiState ui{params,Preset::Ecosystem,64,42,tick,true,1,0,4,0};
        ui.ecology=gpu.readEcologyStats(); ui.capacity=64; ui.plantsVisible=false; ui.inspectionEnabled=false;
        const Camera camera{448,320,4}; ui.camera=camera; overlay.build(1440,900,ui,-1,-1);
        gpu.frame(0,params,camera,0,1440,900,Overlay::canvas(1440,900),overlay.vertices(),true,false);
        gpu.capture(capturePrefix+"-"+std::to_string(tick/120)+".bmp");
    };
    capture(0);
    for (unsigned second=1;second<=8;++second) { advance(gpu,120,params); capture(second*120); }
    const auto active=gpu.readParticles();
    gpu.seed(settled,true,64,&field); advance(gpu,960,passive); const auto control=gpu.readParticles();
    const double dx0=centre(active,0)-centre(control,0),dx1=centre(active,1)-centre(control,1);
    require(dx0>5 && dx1>5,"cohesive bodies did not produce collective chasing/evasion against the no-pursuit control");
    require(energy(active)<energy(control)-.1,"collective pursuit did not pay its extra energy bill");
    for (unsigned family=0;family<2;++family) {
        std::vector<Particle> group; for (const auto& p:active) if (p.species==family) group.push_back(p);
        Inspection inspection; inspection.update(group,960,6.3f); unsigned largest=0;
        for (const auto& p:group) largest=std::max(largest,inspection.hover(p.x,p.y,.001f)->body.patches);
        require(largest>=26,"pursuit dispersed the coherent test body");
    }
    std::cout<<"GPU collective pursuit: relative X shifts "<<dx0<<" / "<<dx1<<", extra energy "<<energy(control)-energy(active)<<'\n';
    std::cout<<"PASS: GPU social reference, seam and dense bins, energy-limited pursuit, and connected-body chasing/evasion\n";
    return 0;
}
} // namespace al
