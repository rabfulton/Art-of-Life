#include "model.hpp"
#include "inspection.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <numeric>
#include <stdexcept>
#include <unordered_set>

namespace {
void require(bool ok,const char* message) { if (!ok) throw std::runtime_error(message); }
double resourceTotal(const al::ResourceField& f) {
    double sum=0; for (const auto& c : f) sum+=c.fuel+c.detritus+c.recycled/al::RecycleScale+c.recycledFine/al::FineRecycleScale; return sum;
}
}
int main() {
    using namespace al;
    try {
        auto params=parametersFor(Preset::Ecosystem);
        params.feedRate=params.maintenance=params.signalCost=params.motionCost=params.uptakeRate=0;
        params.strength=0; params.signals=false; params.motility=0; params.mutationRate=0;
        auto state=seedEcosystem(1,42);
        state.front().energy=.9f;
        auto field=seedResources(); for (auto& c : field) c.fuel=0;
        const double before=state.front().biomass+state.front().energy;
        auto grown=referenceStep(state,params,&field);
        require(grown.front().biomass>state.front().biomass,"funded material did not grow");
        require(std::abs(grown.front().biomass+grown.front().energy-before)<1e-6,"growth created unbudgeted biomass");
        auto noGrowth=params; noGrowth.growthRate=0;
        auto control=referenceStep(state,noGrowth,&field);
        require(control.front().biomass==state.front().biomass,"growth ablation did not preserve biomass");

        state.front().biomass=1.9f; state.front().energy=.8f; state.front().id=42;
        state.front().x=WorldWidth-.01f; state.front().polarityX=1; state.front().polarityY=0;
        state.front().genome=packGenome(.5f,.5f,.5f,.5f);
        state.front().intake=.2f; state.front().growth=.1f; state.front().energyFlux=.05f;
        auto parent=state.front(); EcologyStats stats; stats.nextId=43;
        ecologyStep(state,params,field,stats,2);
        require(state.size()==2 && stats.births==1 && stats.alive==2,"funded division failed");
        require(state[0].biomass==state[1].biomass && std::abs(state[0].biomass+state[1].biomass-1.9f)<1e-6,"division created or lost biomass");
        require(std::abs(state[0].energy+state[1].energy-(.8f-.04f))<1e-6,"division did not pay its cost");
        require(state[0].intake+state[1].intake==.2f && state[0].growth+state[1].growth==.1f &&
            state[0].energyFlux+state[1].energyFlux==.05f,"division duplicated this tick's feeding/growth/transport diagnostics");
        require(state[1].parentId==42 && state[1].generation==1 && state[1].id==43 && state[1].genome==parent.genome,"inheritance or ancestry is incorrect");
        require(state[1].regulatoryGenome==parent.regulatoryGenome && state[1].feeding==parent.feeding &&
            state[1].movement==parent.movement,"division lost the inherited regulator or developed effort state");
        validateParticles(state);
        const float dx0=displacement(state[0].x-parent.x,WorldWidth),dx1=displacement(state[1].x-parent.x,WorldWidth);
        require(std::abs(dx0+dx1)<.001f,"division moved the pair centre across the seam");
        state={parent}; stats={}; stats.nextId=43;
        ecologyStep(state,params,field,stats,1);
        require(state.size()==1 && state.front().energy==parent.energy && state.front().biomass==parent.biomass && stats.nextId==43 && stats.capacityHits==1,"capacity pressure destroyed or charged an unplaced daughter");

        state={parent}; stats={}; stats.nextId=43; params.mutationRate=1;
        ecologyStep(state,params,field,stats,2);
        require(state[0].genome==parent.genome && state[0].regulatoryGenome==parent.regulatoryGenome &&
            (state[1].genome!=parent.genome || state[1].regulatoryGenome!=parent.regulatoryGenome) && stats.mutations==1,"mutation did not produce inherited variation");
        unsigned changed=0;
        for (unsigned b=0;b<4;++b) changed+=((state[1].genome>>(b*8))&255)!=((parent.genome>>(b*8))&255);
        for (unsigned b=0;b<4;++b) changed+=((state[1].regulatoryGenome>>(b*8))&255)!=((parent.regulatoryGenome>>(b*8))&255);
        require(changed==1,"mutation changed more than one local trait");

        params.recycleYield=1; params.mutationRate=0;
        state={parent}; state.front().biomass=.9f; state.front().energy=.2f; state.front().starvation=params.deathDelay;
        field=seedResources(); for (auto& c : field) c.fuel=0;
        stats={}; ecologyStep(state,params,field,stats,2);
        require(state.empty() && stats.deaths==1 && stats.alive==0,"starvation did not remove dead material");
        const double recycled=resourceTotal(field);
        require(recycled<=1.1+1e-6 && recycled>=1.1-2/RecycleScale,"recycling created resource or lost more than fixed-point rounding");
        allocateResources({},params,field);
        require(std::abs(resourceTotal(field)-recycled)<1e-5,"mineralization created or lost nutrient");
        require(std::any_of(field.begin(),field.end(),[](const auto& c){return c.fuel>0 && c.detritus>0;}),"remains did not return gradually to food");
        auto decaying=std::vector<Particle>{parent}; decaying[0].starvation=2;
        auto decayField=seedResources(); EcologyStats decayStats;
        ecologyStep(decaying,params,decayField,decayStats,2);
        const auto& deposit=decayField[resourceIndex(parent.x,parent.y)];
        require(deposit.recycledFine>0 && std::abs(deposit.recycledFine/FineRecycleScale-params.decayRate*TickDt)<1/FineRecycleScale,
                "gradual decay disappeared below the bulk recycling quantum");
        state=referenceStep(state,params,&field); ecologyStep(state,params,field,stats,2);
        require(state.empty() && stats.births==0,"extinction spawned unfunded replacement life");

        const auto mixed=seedEcosystem(2048,17);
        const auto repeated=seedEcosystem(2048,17),different=seedEcosystem(2048,42);
        validateParticles(mixed);
        require(std::equal(mixed.begin(),mixed.end(),repeated.begin(),[](const auto& a,const auto& b) {
            return a.x==b.x && a.y==b.y && a.activator==b.activator && a.inhibitor==b.inhibitor && a.genome==b.genome;
        }),"randomized inoculum is not repeatable by seed");
        require(std::any_of(mixed.begin(),mixed.end(),[&](const auto& p) {
            return std::hypot(p.x-different[p.id].x,p.y-different[p.id].y)>100;
        }),"changing the seed did not change the spatial arrangement");
        Inspection inoculum; inoculum.update(mixed,0,6.3f);
        std::unordered_set<unsigned> bodies;
        unsigned smallest=2048,largest=0;
        for (const auto& p : mixed) {
            const auto hit=inoculum.hover(p.x,p.y,.001f);
            require(hit.has_value(),"seeded material is not inspectable");
            if (bodies.insert(hit->body.id).second) { smallest=std::min(smallest,hit->body.patches); largest=std::max(largest,hit->body.patches); }
        }
        require(bodies.size()>=4 && largest>smallest+40,"inoculum still consists of identically sized bodies");
        std::array<unsigned,4> families{};
        for (const auto& p : mixed) ++families[p.species];
        require(std::all_of(families.begin(),families.end(),[](auto n){return n==512;}),"founders were not balanced");
        auto contacts=seedParticles(3,7);
        contacts[0].x=.1f; contacts[0].y=10; contacts[0].species=0;
        contacts[1].x=WorldWidth-.1f; contacts[1].y=10; contacts[1].species=1;
        contacts[2].x=500; contacts[2].y=300; contacts[2].species=1;
        require(crossFamilyContacts(contacts,18)==1,"contact measurement ignored periodic boundaries or counted non-neighbours");
        std::reverse(contacts.begin(),contacts.end());
        require(crossFamilyContacts(contacts,18)==1,"contact measurement depends on storage order");
        std::cout<<"PASS: funded growth, biomass/energy division ledger, capacity-safe allocation, ancestry, bounded mutation, starvation, conservative recycling, mineralization and extinction\n";
    } catch (const std::exception& e) { std::cerr<<"FAIL: "<<e.what()<<'\n'; return 1; }
}
