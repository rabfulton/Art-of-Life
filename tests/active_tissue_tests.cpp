#include "model.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
void require(bool ok,const char* message) { if (!ok) throw std::runtime_error(message); }
}
int main() {
    using namespace al;
    try {
        auto field=seedResources();
        for (auto& c : field) c.fuel=.8f;
        const auto uniform=sampleFood(field,0,0);
        require(std::abs(uniform.concentration-.4f)<1e-6f && uniform.gradientX==0 && uniform.gradientY==0,"uniform food produced a steering cue");
        for (unsigned y=0;y<ResourceHeight;++y) for (unsigned x=0;x<ResourceWidth;++x)
            field[x+y*ResourceWidth].fuel=.2f+.02f*x;
        const auto linear=sampleFood(field,16*20.75f,16*12.5f);
        require(std::abs(linear.concentration-.3025f)<1e-6f && std::abs(linear.gradientX-.01f)<1e-6f && linear.gradientY==0,"food interpolation or gradient is incorrect");
        const auto left=sampleFood(field,-.25f,100),right=sampleFood(field,WorldWidth-.25f,100);
        require(std::abs(left.concentration-right.concentration)<1e-6f && std::abs(left.gradientX-right.gradientX)<1e-6f,"food sensing ignored the periodic seam");

        auto params=parametersFor(Preset::Protocells);
        params.feedRate=0; params.signals=false;
        Particle p; p.id=0; p.x=512; p.y=320; p.energy=1; p.polarityX=0; p.polarityY=1;
        auto control=params; control.chemotaxis=0;
        auto controlField=field;
        const auto guided=referenceStep({p},params,&field).front();
        const auto unguided=referenceStep({p},control,&controlField).front();
        require(guided.polarityX>0 && guided.vx>0 && unguided.polarityX==0 && unguided.vx==0,"nutrient gradient did not steer active material up-gradient");

        params=parametersFor(Preset::Protocells);
        params.energyEnabled=false; params.motility=0;
        auto oscillator=std::vector<Particle>{p};
        oscillator.front().activator=.25f; oscillator.front().inhibitor=.15f;
        bool high=false; unsigned cycles=0;
        for (unsigned tick=0;tick<7200;++tick) {
            oscillator=referenceStep(oscillator,params);
            if (tick>1200) {
                if (oscillator[0].activator>.8f) high=true;
                if (high && oscillator[0].activator<.2f) { ++cycles; high=false; }
            }
        }
        validateParticles(oscillator);
        require(cycles>=5,"activation/recovery settled instead of repeating after the startup transient");
        auto pair=seedParticles(2,3);
        pair[0].x=500; pair[1].x=503; pair[0].y=pair[1].y=320;
        for (auto& q : pair) { q.activator=.9f; q.tension=.9f; }
        control=params; control.contraction=0;
        const auto contracted=referenceStep(pair,params),passive=referenceStep(pair,control);
        require(contracted[0].vx>passive[0].vx+.01f,"activation did not change preferred material spacing");
        require(std::abs(contracted[0].vx+contracted[1].vx)<1e-5f,"pair contraction added net momentum");

        params.energyEnabled=true; params.feedRate=0;
        control=params; control.contraction=0;
        for (auto& q : pair) { q.energy=0; q.activity=0; q.tension=0; }
        for (auto& c : field) c.fuel=0;
        controlField=field;
        const auto starved=referenceStep(pair,params,&field),starvedControl=referenceStep(pair,control,&controlField);
        for (unsigned j=0;j<pair.size();++j)
            require(starved[j].activity==0 && starved[j].vx==starvedControl[j].vx,"starved material performed active contraction");
        pair.front().tension=.8f;
        const auto relaxing=referenceStep(pair,params,&field).front();
        require(relaxing.tension>0 && relaxing.tension<.8f,"unfunded stored tension did not release gradually");
        std::cout<<"PASS: continuous periodic food sensing, gradient-directed motion, "<<cycles<<" late activation cycles, contraction and its energy gate\n";
    } catch (const std::exception& e) { std::cerr<<"FAIL: "<<e.what()<<'\n'; return 1; }
}
