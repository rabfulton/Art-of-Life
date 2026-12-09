#include "gpu.hpp"
#include "overlay.hpp"
#include "plant_experiments.hpp"
#include "social_experiments.hpp"
#include "structure_experiments.hpp"
#include "controller_lab.hpp"
#include "life_lab.hpp"
#include "propagule_experiments.hpp"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <future>
#include <iomanip>
#include <iostream>
#include <limits>
#include <optional>
#include <unordered_set>
#include <unordered_map>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {
struct Options {
    std::uint32_t count=8192, seed=42, ticks=600;
    al::Preset preset=al::Preset::Ecosystem;
    bool headless=false, selfTest=false, paused=false, debug=false, help=false;
    int mode=0;
    std::string capture;
    std::string dump;
    std::string trace,evolvePrefix,evolveLifePrefix,validateLifePrefix;
    unsigned generations=12,population=24,traceEvery=120,lifeSeconds=120;
    bool propagules=false,noBudding=false,propaguleTest=false,oscillatoryTissue=false;
    std::optional<unsigned> founderSize;
    std::optional<float> budPeriod;
    bool neural=false,noNeural=false,blindController=false,noNeuralMemory=false,noNeuralActuation=false,neuralTest=false;
    std::shared_ptr<const al::ControllerLibrary> controllers;
    bool noSignals=false, noPolarity=false, wound=false;
    bool noEnergy=false, noFeeding=false;
    float initialEnergy=.75f, zoom=1;
    std::optional<std::uint32_t> inspectId;
    unsigned frameLimit=0;
    unsigned warmupTicks=0;
    bool profile=false, noInspection=false, plantTest=false,socialTest=false,structureTest=false,noBonds=false;
    bool darkMode=true;
    bool infoOpen=false;
    bool noActive=false, noContraction=false, noChemotaxis=false, noMotility=false, feedingCycle=false;
    std::optional<float> feedRate;
    unsigned capacity=0;
    bool noGrowth=false,noMutations=false,noRecycling=false;
    bool uniformFounders=false;
    bool noDifferentiation=false,noSharing=false,noPursuit=false;
    std::optional<float> pursuit;
    bool noPlantGrowth=false,noPlantSpread=false,hidePlants=false;
    std::optional<float> plantGrowth,plantSpread,growthReserve,plantRefuge;
    std::optional<float> growthRate,mutationRate;
};
float realNumber(std::string_view value, float lo, float hi, const char* name) {
    float result=0;
    const auto parsed=std::from_chars(value.data(),value.data()+value.size(),result);
    if (parsed.ec!=std::errc{} || parsed.ptr!=value.data()+value.size() || !std::isfinite(result) || result<lo || result>hi)
        throw std::invalid_argument(std::string("invalid ")+name);
    return result;
}
std::uint32_t number(std::string_view value, std::uint32_t maximum, const char* name) {
    std::uint32_t result=0;
    const auto parsed=std::from_chars(value.data(),value.data()+value.size(),result);
    if (parsed.ec!=std::errc{} || parsed.ptr!=value.data()+value.size() || result>maximum)
        throw std::invalid_argument(std::string("invalid ")+name+": "+std::string(value));
    return result;
}
Options parse(int argc, char** argv) {
    Options options;
    for (int i=1;i<argc;++i) {
        std::string_view arg=argv[i];
        const auto value=[&]() -> std::string_view {
            if (i+1>=argc) throw std::invalid_argument("missing value for "+std::string(arg));
            return argv[++i];
        };
        if (arg=="--help" || arg=="-h") options.help=true;
        else if (arg=="--headless") options.headless=true;
        else if (arg=="--self-test") options.selfTest=options.headless=true;
        else if (arg=="--self-test-plants") options.plantTest=options.headless=true;
        else if (arg=="--self-test-structure") options.structureTest=options.headless=true;
        else if (arg=="--neural") { options.neural=true; options.preset=al::Preset::Tissue; }
        else if (arg=="--propagules") { options.propagules=true; options.neural=true; options.preset=al::Preset::Tissue; }
        else if (arg=="--no-budding") options.noBudding=true;
        else if (arg=="--bud-period") options.budPeriod=realNumber(value(),5,300,"bud period");
        else if (arg=="--founder-size") { auto n=number(value(),128,"founder size"); if (!n) throw std::invalid_argument("founder size must be positive"); options.founderSize=n; }
        else if (arg=="--self-test-propagules") options.propaguleTest=options.headless=true;
        else if (arg=="--no-neural") options.noNeural=true;
        else if (arg=="--blind-controller") options.blindController=true;
        else if (arg=="--no-neural-memory") options.noNeuralMemory=true;
        else if (arg=="--no-controller-actuation") options.noNeuralActuation=true;
        else if (arg=="--self-test-neural") options.neuralTest=options.headless=true;
        else if (arg=="--controller") {
            al::ControllerLibrary programs=options.controllers ? *options.controllers : al::ControllerLibrary{};
            programs.push_back(al::loadController(std::string(value())));
            options.controllers=std::make_shared<const al::ControllerLibrary>(std::move(programs));
            options.neural=true; options.preset=al::Preset::Tissue;
        }
        else if (arg=="--validate-life") { options.validateLifePrefix=std::string(value()); options.headless=true; }
        else if (arg=="--evolve-life") { options.evolveLifePrefix=std::string(value()); options.headless=true; }
        else if (arg=="--life-seconds") options.lifeSeconds=number(value(),240,"life episode seconds");
        else if (arg=="--evolve") { options.evolvePrefix=std::string(value()); options.headless=true; }
        else if (arg=="--generations") options.generations=number(value(),128,"evolution generations");
        else if (arg=="--population") options.population=number(value(),64,"evolution population");
        else if (arg=="--oscillatory-tissue") options.oscillatoryTissue=true;
        else if (arg=="--no-bonds") options.noBonds=true;
        else if (arg=="--self-test-social") options.socialTest=options.headless=true;
        else if (arg=="--paused") options.paused=true;
        else if (arg=="--debug-gpu") options.debug=true;
        else if (arg=="--profile") options.profile=true;
        else if (arg=="--warmup") options.warmupTicks=number(value(),120000,"warmup ticks");
        else if (arg=="--info") options.infoOpen=true;
        else if (arg=="--capacity") options.capacity=number(value(),al::MaxParticles,"population capacity");
        else if (arg=="--no-growth") options.noGrowth=true;
        else if (arg=="--no-mutations") options.noMutations=true;
        else if (arg=="--no-recycling") options.noRecycling=true;
        else if (arg=="--uniform-founders") options.uniformFounders=true;
        else if (arg=="--no-differentiation") options.noDifferentiation=true;
        else if (arg=="--no-sharing") options.noSharing=true;
        else if (arg=="--no-pursuit") options.noPursuit=true;
        else if (arg=="--pursuit") options.pursuit=realNumber(value(),0,4,"pursuit strength");
        else if (arg=="--no-plant-growth") options.noPlantGrowth=true;
        else if (arg=="--no-plant-spread") options.noPlantSpread=true;
        else if (arg=="--hide-plants") options.hidePlants=true;
        else if (arg=="--plant-refuge") options.plantRefuge=realNumber(value(),0,2,"protected plant rootstock");
        else if (arg=="--plant-growth") options.plantGrowth=realNumber(value(),0,4,"plant growth rate");
        else if (arg=="--plant-spread") options.plantSpread=realNumber(value(),0,2,"plant spreading rate");
        else if (arg=="--growth-reserve") options.growthReserve=realNumber(value(),0,1,"retained growth reserve");
        else if (arg=="--growth-rate") options.growthRate=realNumber(value(),0,.5f,"growth rate");
        else if (arg=="--mutation-rate") options.mutationRate=realNumber(value(),0,1,"mutation rate");
        else if (arg=="--no-active") options.noActive=true;
        else if (arg=="--no-contraction") options.noContraction=true;
        else if (arg=="--no-chemotaxis") options.noChemotaxis=true;
        else if (arg=="--no-motility") options.noMotility=true;
        else if (arg=="--feeding-cycle") options.feedingCycle=true;
        else if (arg=="--feed-rate") options.feedRate=realNumber(value(),0,10,"feed rate");
        else if (arg=="--trace-every") { options.traceEvery=number(value(),1200,"trace interval"); if (!options.traceEvery) throw std::invalid_argument("trace interval must be positive"); }
        else if (arg=="--trace") options.trace=std::string(value());
        else if (arg=="--theme") {
            const auto theme=value();
            if (theme=="dark") options.darkMode=true;
            else if (theme=="light") options.darkMode=false;
            else throw std::invalid_argument("theme must be dark or light");
        }
        else if (arg=="--no-inspection") options.noInspection=true;
        else if (arg=="--frames") options.frameLimit=number(value(),100000,"frame limit");
        else if (arg=="--no-signals") options.noSignals=true;
        else if (arg=="--no-polarity") options.noPolarity=true;
        else if (arg=="--wound") options.wound=true;
        else if (arg=="--no-energy") options.noEnergy=true;
        else if (arg=="--no-feeding") options.noFeeding=true;
        else if (arg=="--initial-energy") options.initialEnergy=realNumber(value(),0,1,"initial energy");
        else if (arg=="--zoom") options.zoom=realNumber(value(),.65f,12,"zoom");
        else if (arg=="--inspect-id") options.inspectId=number(value(),std::numeric_limits<std::uint32_t>::max(),"inspect ID");
        else if (arg=="--particles") options.count=number(value(),al::MaxParticles,"particle count");
        else if (arg=="--seed") options.seed=number(value(),std::numeric_limits<std::uint32_t>::max(),"seed");
        else if (arg=="--ticks") options.ticks=number(value(),120000,"tick count");
        else if (arg=="--capture") options.capture=value();
        else if (arg=="--dump-state") options.dump=value();
        else if (arg=="--view") {
            const auto view=value();
            if (view=="microscope") options.mode=0;
            else if (view=="particles") options.mode=1;
            else if (view=="density") options.mode=2;
            else if (view=="regulation") options.mode=3;
            else if (view=="energy") options.mode=4;
            else if (view=="nutrients") options.mode=5;
            else if (view=="roles") options.mode=6;
            else throw std::invalid_argument("view must be microscope, particles, density, regulation, energy, nutrients, or roles");
        }
        else if (arg=="--preset") {
            const auto preset=value();
            if (preset=="membranes") options.preset=al::Preset::Membranes;
            else if (preset=="pursuit") options.preset=al::Preset::Pursuit;
            else if (preset=="symbiosis") options.preset=al::Preset::Symbiosis;
            else if (preset=="protocells") options.preset=al::Preset::Protocells;
            else if (preset=="filaments") options.preset=al::Preset::Filaments;
            else if (preset=="ecosystem") options.preset=al::Preset::Ecosystem;
            else if (preset=="tissue") options.preset=al::Preset::Tissue;
            else throw std::invalid_argument("preset must be membranes, pursuit, symbiosis, protocells, filaments, ecosystem, or tissue");
        } else throw std::invalid_argument("unknown option: "+std::string(arg));
    }
    if (options.count==0) throw std::invalid_argument("particle count must be positive");
    if (options.capacity && options.capacity<options.count) throw std::invalid_argument("capacity must be at least the initial particle count");
    if (!options.capture.empty() && !options.headless) throw std::invalid_argument("--capture requires --headless; use S in the interactive app");
    if (options.inspectId && options.capture.empty()) throw std::invalid_argument("--inspect-id requires --capture");
    if ((!options.dump.empty() || options.wound || options.inspectId) && !options.headless) throw std::invalid_argument("--dump-state, --wound, and --inspect-id require --headless");
    if ((!options.trace.empty() || options.feedingCycle) && !options.headless) throw std::invalid_argument("--trace and --feeding-cycle require --headless");
    if (!options.evolvePrefix.empty() && !options.evolveLifePrefix.empty()) throw std::invalid_argument("choose one evolution task");
    if (options.warmupTicks && options.headless) throw std::invalid_argument("--warmup is for windowed runs; use --ticks for headless runs");
    return options;
}

void help() {
    std::cout<<"Artificial Life Lab 0.11 - local control and multicellular selection\n\n"
        "Usage: artlife [--particles N] [--seed N] [--preset NAME] [--paused] [--debug-gpu]\n"
        "       artlife --headless [--ticks N] [--capture image.bmp] [--view NAME] [options]\n"
        "       artlife --self-test\n\n"
        "Presets: membranes, pursuit, symbiosis, protocells, filaments, ecosystem, tissue. Default: 8192 patches, ecosystem, seed 42.\n"
        "Views: microscope (transmitted stain), particles, density, regulation, energy, nutrients, roles.\n"
        "Energy: --no-energy, --no-feeding, --initial-energy 0..1. Inspection: --inspect-id N (headless capture).\n"
        "Camera: --zoom 0.65..12.\n"
        "Appearance: --theme dark (default) or light; T toggles backgrounds.\n"
        "Information: --info opens the selected environment's guide; I toggles the Info tab.\n"
        "Profiling: --profile --frames N (windowed); --warmup N prepares a developed state; --no-inspection starts with mouseover off.\n"
        "Experiments: --no-signals, --no-polarity, --wound (headless, halfway), --dump-state state.csv (headless).\n"
        "Active tissue: --no-active, --no-contraction, --no-chemotaxis, --no-motility, --feed-rate 0..10.\n"
        "Time series: --trace metrics.csv (headless); --trace-every N ticks (default 120); --feeding-cycle (on/off/on thirds).\n"
        "Ecology: --capacity N, --growth-rate 0..0.5, --mutation-rate 0..1, --no-growth, --no-mutations, --no-recycling, --uniform-founders.\n"
        "Development: --no-differentiation fixes neutral effort; --no-sharing disables local energy exchange.\n"
        "Structure: --preset tissue, --no-bonds, --plant-refuge 0..2 (Tissue 0.4), --self-test-structure.\n"
        "Neural: --neural, --controller FILE (repeatable), --no-neural, --blind-controller, --no-neural-memory, --no-controller-actuation.\n"
        "Tissue: --oscillatory-tissue restores the legacy activation-gated motor.\n"
        "Life cycles: --propagules (Tissue), --no-budding, --bud-period 5..300, --founder-size 1..128. O toggles budding.\n"
        "Evolution: --evolve PREFIX (navigation) or --evolve-life PREFIX --life-seconds 60..240.\n"
        "Validation: --validate-life PREFIX --controller FILE repeats held-out life trials.\n"
        "Search: --generations 1..128 --population 4..64. --self-test-neural compares GPU/CPU controllers.\n"
        "Plants: --plant-growth 0..4, --plant-spread 0..2, --no-plant-growth, --no-plant-spread, --hide-plants.\n"
        "Pursuit: --pursuit 0..4 (Ecosystem default 1.8), --no-pursuit. Plant defaults: growth 0.08, spread 0.02.\n"
        "Growth: --growth-reserve 0..1 (Ecosystem default 0.35). --self-test-plants runs controlled GPU experiments.\n"
        "Controls: Space pause, N single tick, R reseed, 1-7 preset, V view, Q nutrients, D wound at cursor,\n"
        "          I information, H mouseover checkbox, L roles, C chasing, B structural mechanics, U neural control, P plant backdrop, G nutrient supply, [/] speed, F home, S screenshot, scroll zoom, drag to pan, Esc quit.\n"
        "Headless mode exits 77 if no Vulkan device is available (CTest skip).\n";
}

al::Parameters configured(const Options& options, al::Preset preset) {
    auto params=al::parametersFor(preset);
    if (preset==al::Preset::Tissue && options.oscillatoryTissue) { params.active=true; params.motility=1.6f; }
    if (options.noSignals) params.signals=false;
    if (options.noPolarity) { params.anisotropy=0; params.alignment=0; }
    if (options.noActive) { params.active=false; params.contraction=0; params.chemotaxis=0; params.motility=0; params.pursuit=0; }
    if (options.noContraction) params.contraction=0;
    if (options.noChemotaxis) params.chemotaxis=0;
    if (options.noMotility) { params.motility=0; params.pursuit=0; }
    if (options.noEnergy) params.energyEnabled=false;
    if (options.feedRate) params.feedRate=*options.feedRate;
    if (options.noFeeding) params.feedRate=0;
    if (options.growthRate) params.growthRate=*options.growthRate;
    if (options.mutationRate) params.mutationRate=*options.mutationRate;
    if (options.noGrowth) params.growthRate=0;
    if (options.noMutations) params.mutationRate=0;
    if (options.noRecycling) { params.recycleYield=0; params.mineralization=0; }
    if (options.noDifferentiation) params.differentiation=false;
    if (options.noSharing) params.sharingRate=0;
    if (options.pursuit) params.pursuit=*options.pursuit;
    if (options.noPursuit || options.noActive || options.noMotility) params.pursuit=0;
    if (options.plantGrowth) params.plantGrowth=*options.plantGrowth;
    if (options.plantRefuge) params.plantRefuge=*options.plantRefuge;
    if (options.plantSpread) params.plantSpread=*options.plantSpread;
    if (options.growthReserve) params.growthReserve=*options.growthReserve;
    if (options.noPlantGrowth) params.plantGrowth=0;
    if (options.noPlantSpread) params.plantSpread=0;
    if (options.noBonds) params.bondStrength=params.bendStrength=0;
    if (params.structure) {
        params.propagules=options.propagules; params.budding=!options.noBudding;
        if (params.propagules) params.controllers=al::developmentalControllers();
        if (options.budPeriod) params.budPeriod=*options.budPeriod;
        if (options.controllers) params.controllers=options.controllers;
        params.neural=options.neural && !options.noNeural;
        params.blindController=options.blindController; params.noNeuralMemory=options.noNeuralMemory;
        params.noNeuralActuation=options.noNeuralActuation;
    }
    al::validateParameters(params);
    return params;
}

std::vector<al::Particle> initialState(const Options& options, const al::Parameters& params) {
    auto state=params.structure ? al::seedTissue(options.count,options.seed,options.founderSize.value_or(params.propagules ? 8u : 128u)) : params.ecology ? al::seedEcosystem(options.count,options.seed) : al::seedParticles(options.count,options.seed,params.morphogenesis);
    for (auto& p : state) {
        p.energy=options.initialEnergy;
        if (params.controllers) {
            const auto cohort=p.id/options.founderSize.value_or(params.propagules ? 8u : 128u);
            p.controller=(cohort+(params.propagules ? cohort/al::SpeciesCount : 0))%params.controllers->size();
        }
    }
    if (params.vegetation) {
        const auto environment=al::seedResources(true,options.seed);
        for (auto& p:state) p.food=al::sampleFood(environment,p.x,p.y,true).concentration;
    }
    if (params.ecology && options.uniformFounders) for (auto& p : state) p.genome=al::packGenome(.45f,.45f,.45f,.7f);
    return state;
}

void verifyState(const std::vector<al::Particle>& state, const std::vector<al::Particle>& initial, const al::Parameters& params) {
    al::validateParticles(state,params.ecology);
    if (params.ecology) {
        std::unordered_set<std::uint32_t> ids;
        for (const auto& p : state) {
            if (!ids.insert(p.id).second || (p.generation && (p.parentId==0xffffffffu || p.parentId>=p.id)))
                throw std::runtime_error("invalid ecological ancestry or duplicate particle ID");
            if (std::hypot(p.vx,p.vy)>params.maxSpeed+.002f) throw std::runtime_error("GPU speed bound exceeded");
        }
        return;
    }
    if (state.size()!=initial.size()) throw std::runtime_error("GPU particle count changed");
    for (std::size_t i=0;i<state.size();++i) {
        if (state[i].id!=initial[i].id || state[i].species!=initial[i].species)
            throw std::runtime_error("GPU particle identity changed");
        if (std::hypot(state[i].vx,state[i].vy)>params.maxSpeed+0.002f)
            throw std::runtime_error("GPU speed bound exceeded");
    }
}

int selfTest(al::Gpu& gpu) {
    using namespace al;
    for (int scene=0;scene<13;++scene) {
        auto params=parametersFor(scene>=5 ? (scene%2 ? Preset::Protocells : Preset::Filaments) : scene%2 ? Preset::Pursuit : Preset::Membranes);
        auto initial=seedParticles(scene==2 || scene==7 ? 1025 : 257,17,params.morphogenesis);
        if (scene==1) {
            initial[0].x=0.01f; initial[0].y=0.01f;
            initial[1].x=WorldWidth-0.01f; initial[1].y=WorldHeight-0.01f;
            initial[2].x=24; initial[2].y=24;
            initial[3].x=24; initial[3].y=24;
        }
        if (scene==2) for (std::size_t i=0;i<initial.size();++i) {
            initial[i].x=100+(i%33)*0.1f; initial[i].y=100+(i/33)*0.1f;
        }
        if (scene==3) params.radius=4;
        if (scene==4) params.radius=80;
        if (scene==6) {
            initial[0].x=.01f; initial[1].x=WorldWidth-.01f;
            initial[0].y=initial[1].y=0;
            initial[2]=initial[3]; initial[2].id=2;
        }
        if (scene==7) for (std::size_t i=0;i<initial.size();++i) {
            initial[i].x=100+(i%33)*.1f; initial[i].y=100+(i/33)*.1f;
        }
        if (scene==8) params.signals=false;
        if (scene==9) params.alignment=params.anisotropy=0;
        if (scene>=10) {
            params=parametersFor(Preset::Protocells); params.feedRate=0;
            params.maintenance=2; params.uptakeRate=scene==10 ? 2.0f : 0.0f;
            for (std::size_t i=0;i<initial.size();++i) {
                initial[i].energy=0;
                initial[i].x=100+(i%17)*.02f; initial[i].y=100+(i/17)*.02f;
            }
        }
        if (scene==12) {
            params=parametersFor(Preset::Membranes); params.strength=0; params.friction=0;
            for (auto& p : initial) { p.x=0; p.y=10; p.vx=-1e-6f; }
        }
        auto referenceResources=seedResources();
        const auto expected=referenceStep(initial,params,&referenceResources);
        gpu.seed(initial); gpu.advance(1,params);
        const auto actual=gpu.readParticles();
        verifyState(actual,initial,params);
        float error=0;
        for (std::size_t i=0;i<actual.size();++i) error=std::max({error,
            std::abs(displacement(actual[i].x-expected[i].x,WorldWidth)),
            std::abs(displacement(actual[i].y-expected[i].y,WorldHeight)),
            std::abs(actual[i].vx-expected[i].vx),std::abs(actual[i].vy-expected[i].vy),
            std::abs(actual[i].activator-expected[i].activator),std::abs(actual[i].inhibitor-expected[i].inhibitor),
            std::abs(actual[i].membrane-expected[i].membrane),std::abs(actual[i].density-expected[i].density),
            std::abs(actual[i].polarityX-expected[i].polarityX),std::abs(actual[i].polarityY-expected[i].polarityY),
            std::abs(actual[i].tension-expected[i].tension)});
        for (std::size_t i=0;i<actual.size();++i) error=std::max({error,std::abs(actual[i].energy-expected[i].energy),std::abs(actual[i].activity-expected[i].activity)});
        const auto field=gpu.readResources();
        for (unsigned i=0;i<ResourceCount;++i) error=std::max({error,std::abs(field[i].fuel-referenceResources[i].fuel),std::abs(field[i].allocation-referenceResources[i].allocation)});
        std::cout<<"GPU scene "<<scene<<": max component error "<<error<<'\n';
        if (error>0.025f) throw std::runtime_error("GPU differs from all-pairs reference");
        if (scene==0 || scene==5) {
            constexpr unsigned comparisonTicks=32;
            auto multistep=initial;
            auto multistepResources=seedResources();
            for (unsigned tick=0;tick<comparisonTicks;++tick) multistep=referenceStep(multistep,params,&multistepResources);
            gpu.seed(initial); gpu.advance(comparisonTicks,params);
            const auto result=gpu.readParticles();
            verifyState(result,initial,params);
            for (std::size_t i=0;i<result.size();++i)
                if (std::abs(result[i].vx-multistep[i].vx)>0.025f || std::abs(result[i].vy-multistep[i].vy)>0.025f ||
                    std::abs(result[i].membrane-multistep[i].membrane)>.001f || std::abs(result[i].activator-multistep[i].activator)>.001f ||
                    std::abs(result[i].tension-multistep[i].tension)>.001f || std::abs(result[i].energy-multistep[i].energy)>.001f ||
                    std::abs(result[i].polarityX-multistep[i].polarityX)>.002f || std::abs(result[i].polarityY-multistep[i].polarityY)>.002f)
                    throw std::runtime_error("GPU multiple-tick dispatch differs from reference");
            gpu.advance(240-comparisonTicks,params);
            verifyState(gpu.readParticles(),initial,params);
            // Upload resets the ping-pong state as well as positions.
            gpu.seed(initial); gpu.advance(1,params);
            const auto repeated=gpu.readParticles();
            verifyState(repeated,initial,params);
            for (std::size_t i=0;i<actual.size();++i)
                if (std::abs(actual[i].vx-repeated[i].vx)>0.025f || std::abs(actual[i].vy-repeated[i].vy)>0.025f)
                    throw std::runtime_error("GPU reset is not repeatable within tolerance");
            gpu.requestInspection(123);
            std::optional<Gpu::Snapshot> snapshot;
            const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(10);
            while (!snapshot && std::chrono::steady_clock::now()<deadline) { snapshot=gpu.pollInspection(); SDL_Delay(1); }
            if (!snapshot || snapshot->tick!=123 || snapshot->particles.size()!=initial.size()) throw std::runtime_error("asynchronous inspection failed");
            verifyState(snapshot->particles,initial,params);
            gpu.requestInspection(124); gpu.seed(initial);
            for (unsigned n=0;n<20;++n) {
                if (gpu.pollInspection()) throw std::runtime_error("inspection from previous generation was not discarded");
                SDL_Delay(1);
            }
            if (scene==5) {
                gpu.advance(16,params);
                const auto before=gpu.readResources();
                const auto material=gpu.readParticles();
                gpu.seed(exciseDisk(material,material.front().x,material.front().y,10),false);
                const auto after=gpu.readResources();
                for (unsigned i=0;i<ResourceCount;++i) if (before[i].fuel!=after[i].fuel) throw std::runtime_error("wounding replenished the food field");
            }
        }
    }
    for (unsigned scene=0;scene<5;++scene) {
        auto params=parametersFor(Preset::Ecosystem);
        params.strength=0; params.signals=false; params.motility=0;
        params.feedRate=params.maintenance=params.signalCost=params.motionCost=params.uptakeRate=0;
        params.growthRate=scene==4 ? .1f : 0;
        params.mutationRate=scene==1 ? 1.0f : 0;
        auto initial=seedEcosystem(1,42);
        initial.front().id=17; initial.front().energy=.8f; initial.front().biomass=scene==4 ? .9f : 1.9f;
        initial.front().genome=packGenome(.5f,.5f,.5f,.5f);
        initial.front().x=WorldWidth-.01f;
        if (scene==2) initial.front().starvation=params.deathDelay+.1f;
        const unsigned capacity=scene==3 ? 1 : scene==4 ? 259 : 2;
        auto field=seedResources();
        auto expected=referenceStep(initial,params,&field);
        EcologyStats referenceStats; referenceStats.nextId=18;
        ecologyStep(expected,params,field,referenceStats,capacity);
        gpu.seed(initial,true,capacity); gpu.advance(1,params);
        auto actual=gpu.readParticles(); const auto actualStats=gpu.readEcologyStats();
        verifyState(actual,initial,params);
        if (actual.size()!=expected.size() || actualStats.alive!=expected.size() || actualStats.births!=referenceStats.births ||
            actualStats.deaths!=referenceStats.deaths || actualStats.mutations!=referenceStats.mutations || actualStats.lineages!=referenceStats.lineages)
            throw std::runtime_error("GPU lifecycle counters differ from reference");
        const auto order=[](const auto& a,const auto& b) { return a.id<b.id; };
        std::sort(actual.begin(),actual.end(),order); std::sort(expected.begin(),expected.end(),order);
        for (unsigned i=0;i<actual.size();++i) {
            const auto& a=actual[i]; const auto& e=expected[i];
            if (a.id!=e.id || a.genome!=e.genome || a.regulatoryGenome!=e.regulatoryGenome || a.parentId!=e.parentId || a.generation!=e.generation ||
                std::abs(a.biomass-e.biomass)>.00001f || std::abs(a.energy-e.energy)>.00001f ||
                std::abs(displacement(a.x-e.x,WorldWidth))>.001f || std::abs(displacement(a.y-e.y,WorldHeight))>.001f)
                throw std::runtime_error("GPU inheritance, division, or growth differs from reference");
        }
        const auto actualField=gpu.readResources();
        for (unsigned i=0;i<ResourceCount;++i) if (actualField[i].recycled!=field[i].recycled || actualField[i].recycledFine!=field[i].recycledFine || std::abs(actualField[i].fuel-field[i].fuel)>.00001f)
            throw std::runtime_error("GPU recycling ledger differs from reference");
        gpu.requestEcologyStats(); gpu.seed(initial,true,capacity);
        for (unsigned n=0;n<10;++n) { if (gpu.pollEcologyStats()) throw std::runtime_error("stale population snapshot survived reset"); SDL_Delay(1); }
        std::cout<<"GPU ecology scene "<<scene<<": growth, division, ancestry, mutation and recycling agree\n";
    }
    {
        auto params=parametersFor(Preset::Ecosystem);
        params.strength=0; params.signals=false; params.motility=0;
        params.feedRate=params.maintenance=params.signalCost=params.motionCost=params.uptakeRate=params.growthRate=params.mutationRate=0;
        auto parents=seedEcosystem(97,91);
        for (auto& p : parents) { p.biomass=1.9f; p.energy=.8f; p.species=p.id%4; }
        gpu.seed(parents,true,147); gpu.advance(1,params);
        auto result=gpu.readParticles(); auto stats=gpu.readEcologyStats();
        verifyState(result,parents,params);
        double mass=0,energy=0; std::unordered_set<unsigned> ids;
        std::array<unsigned,4> families{};
        for (const auto& p : result) { mass+=p.biomass; energy+=p.energy; ids.insert(p.id); ++families[p.species]; }
        if (result.size()!=147 || stats.births!=50 || stats.capacityHits!=47 || stats.lineages!=families ||
            std::abs(mass-97*1.9)>1e-4 || std::abs(energy-(97*.8-50*.04))>1e-4)
            throw std::runtime_error("parallel division violated population or resource budgets");
        for (const auto& p : parents) if (!ids.contains(p.id)) throw std::runtime_error("birth capacity displaced a surviving parent");
        gpu.advance(1,params); stats=gpu.readEcologyStats();
        if (stats.alive!=147 || stats.births!=50 || stats.nextId!=147) throw std::runtime_error("full population lost parents or allocated phantom IDs");
        for (auto& p : parents) { p.x=100; p.y=100; p.starvation=params.deathDelay+1; }
        auto reference=parents; auto field=seedResources(); EcologyStats referenceStats; referenceStats.nextId=97;
        reference=referenceStep(reference,params,&field); ecologyStep(reference,params,field,referenceStats,194);
        gpu.seed(parents,true,194); gpu.advance(1,params);
        if (!gpu.readParticles().empty() || gpu.readEcologyStats().deaths!=97) throw std::runtime_error("dense simultaneous mortality left phantom life");
        const auto deposited=gpu.readResources()[resourceIndex(100,100)];
        const auto expectedDeposit=field[resourceIndex(100,100)];
        if (deposited.recycled!=expectedDeposit.recycled || deposited.recycledFine!=expectedDeposit.recycledFine)
            throw std::runtime_error("concurrent recycling lost nutrient deposits");
    }
    for (unsigned scene=0;scene<5;++scene) {
        auto params=parametersFor(Preset::Ecosystem);
        params.strength=params.feedRate=params.uptakeRate=params.maintenance=params.signalCost=params.motionCost=params.growthRate=0;
        params.motility=0; params.signals=false; params.response=params.roleResponse=0;
        const unsigned count=scene==1 ? 129 : scene==4 ? 257 : 2;
        auto initial=seedEcosystem(count,42);
        for (auto& p:initial) {
            p.x=scene==1 ? .01f+(p.id%17)*.02f : p.id ? WorldWidth-.1f : .1f;
            p.y=200; p.species=0; p.energy=p.id%2 ? 0 : 1;
        }
        if (scene==1) params.sharingRate=30;
        if (scene==2) initial[1].species=1;
        if (scene==3) { params.uptakeRate=2; initial[0].energy=.999f; initial[1].energy=.5f; }
        if (scene==4) {
            params=parametersFor(Preset::Ecosystem); params.growthRate=0;
            initial=seedEcosystem(count,91);
            for (auto& p:initial) { p.energy=(p.id%5)*.2f; p.regulatoryGenome=packGenome((p.id%3)*.5f,.5f,.8f,.7f); }
        }
        auto field=seedResources(); auto expected=initial;
        const unsigned ticks=scene==4 ? 32 : 1;
        for (unsigned tick=0;tick<ticks;++tick) expected=referenceStep(expected,params,&field);
        gpu.seed(initial,true,count); gpu.advance(ticks,params); auto actual=gpu.readParticles();
        std::sort(actual.begin(),actual.end(),[](const auto& a,const auto& b){return a.id<b.id;});
        std::sort(expected.begin(),expected.end(),[](const auto& a,const auto& b){return a.id<b.id;});
        verifyState(actual,initial,params);
        if (actual.size()!=expected.size()) throw std::runtime_error("development reference population mismatch");
        double before=0,after=0;
        for (unsigned i=0;i<count;++i) {
            before+=initial[i].energy; after+=actual[i].energy;
            if (std::abs(actual[i].energy-expected[i].energy)>.0001f ||
                std::abs(actual[i].energyFlux-expected[i].energyFlux)>.005f ||
                std::abs(actual[i].feeding-expected[i].feeding)>.0001f ||
                std::abs(actual[i].movement-expected[i].movement)>.0001f)
                throw std::runtime_error("GPU sharing or regulatory development differs from all-pairs reference");
        }
        if (scene<3 && std::abs(before-after)>.0001) throw std::runtime_error("GPU transport lost energy in a closed ledger");
        if (scene==0 && actual[1].energy<=0) throw std::runtime_error("GPU did not transport across periodic seam");
        if (scene==2 && actual[1].energy!=0) throw std::runtime_error("GPU shared reserves across foreign families");
        const auto actualField=gpu.readResources();
        for (unsigned i=0;i<ResourceCount;++i) if (std::abs(actualField[i].fuel-field[i].fuel)>.0001f)
            throw std::runtime_error("GPU transport/uptake resource ledger differs from reference");
        std::cout<<"GPU development scene "<<scene<<": local exchange, headroom and allocation agree\n";
    }
    {
        auto params=parametersFor(Preset::Ecosystem);
        params.strength=params.signalCost=params.motionCost=params.growthRate=params.response=params.roleResponse=0;
        params.vegetation=false;
        params.motility=0; params.signals=false; params.uptakeRate=.7f; params.maintenance=.1f; params.feedRate=.5f;
        auto pair=seedEcosystem(2,42);
        for (auto& p:pair) { p.x=15+2*p.id; p.y=200; p.species=0; }
        pair[0].energy=.2f; pair[1].energy=.01f; pair[0].membrane=1; pair[1].membrane=0;
        pair[0].feeding=.9f; pair[0].movement=.02f; pair[1].feeding=.02f; pair[1].movement=.9f;
        gpu.seed(pair,true,2); gpu.advance(2400,params); auto shared=gpu.readParticles();
        params.sharingRate=0; gpu.seed(pair,true,2); gpu.advance(2400,params); auto isolated=gpu.readParticles();
        const auto receiver=[](const auto& s)->const Particle& {
            return *std::find_if(s.begin(),s.end(),[](const auto& p){return p.id==1;});
        };
        if (shared.size()!=2 || isolated.size()!=2 || receiver(shared).energy<.2f ||
            receiver(shared).activity<.95f || receiver(isolated).activity>.01f)
            throw std::runtime_error("GPU feeder could not support attached motor tissue relative to sharing ablation");
        std::cout<<"GPU feeding experiment: receiver energy "<<receiver(shared).energy<<", work "<<receiver(shared).activity
            <<"; without sharing work "<<receiver(isolated).activity<<'\n';
    }
    std::cout<<"PASS: GPU reference comparisons, development and conservative sharing, parallel birth/death ledgers, seams, dense bins, odd dispatch sizes, reset, long-run bounds\n";
    return 0;
}

// Diagnostic grouping by initial seed IDs is used only to remove translation
// from sampled material deformation. Simulation and body recognition ignore it.
void traceSample(std::ostream& out, al::Gpu& gpu, unsigned tick, const al::Parameters& params,
                 std::vector<al::Particle>& previous, unsigned& previousTick) {
    using namespace al;
    const auto particles=gpu.readParticles();
    double speed=0,a=0,inhibitor=0,energy=0,activity=0,fuel=0;
    for (const auto& p : particles) {
        speed+=std::hypot(p.vx,p.vy); a+=p.activator; inhibitor+=p.inhibitor;
        energy+=p.energy; activity+=p.activity;
    }
    const auto field=gpu.readResources();
    for (const auto& c : field) fuel+=c.fuel;
    struct Shift { double x{},y{}; unsigned n{}; };
    std::vector<Shift> shifts((MaxParticles+255)/256);
    struct Geometry { float originX{},originY{}; double x{},y{},xx{},xy{},yy{}; unsigned n{}; };
    std::vector<Geometry> geometry(shifts.size());
    std::vector<std::pair<float,float>> delta(particles.size());
    std::unordered_map<std::uint32_t,const Particle*> byId;
    for (const auto& p : previous) byId[p.id]=&p;
    for (unsigned j=0;j<particles.size();++j) {
        if (params.ecology) break; // Seed groups no longer describe descendants.
        const auto& p=particles[j]; const auto* old=byId[p.id];
        auto& g=geometry[p.id/256];
        if (!g.n) { g.originX=p.x; g.originY=p.y; }
        const double gx=displacement(p.x-g.originX,WorldWidth),gy=displacement(p.y-g.originY,WorldHeight);
        g.x+=gx; g.y+=gy; g.xx+=gx*gx; g.xy+=gx*gy; g.yy+=gy*gy; ++g.n;
        if (!old) continue;
        const float dx=displacement(p.x-old->x,WorldWidth),dy=displacement(p.y-old->y,WorldHeight);
        delta[j]={dx,dy}; auto& s=shifts[p.id/256]; s.x+=dx; s.y+=dy; ++s.n;
    }
    double translation=0,deformation=0,radius=0,aspect=0;
    for (const auto& g : geometry) if (g.n) {
        const double xx=std::max(0.0,g.xx/g.n-g.x/g.n*g.x/g.n);
        const double yy=std::max(0.0,g.yy/g.n-g.y/g.n*g.y/g.n);
        const double xy=g.xy/g.n-g.x/g.n*g.y/g.n;
        const double difference=std::hypot(xx-yy,2*xy);
        radius+=g.n*std::sqrt(xx+yy);
        aspect+=g.n*std::sqrt((xx+yy+difference)/std::max(1e-6,xx+yy-difference));
    }
    for (const auto& s : shifts) if (s.n) translation+=std::hypot(s.x,s.y);
    for (unsigned j=0;j<particles.size();++j) {
        if (params.ecology) break;
        const auto& s=shifts[particles[j].id/256];
        if (s.n && byId[particles[j].id]) deformation+=std::pow(delta[j].first-s.x/s.n,2)+std::pow(delta[j].second-s.y/s.n,2);
    }
    const double n=std::max<std::size_t>(1,particles.size()),elapsed=std::max(TickDt,(tick-previousTick)*TickDt);
    Inspection inspection; inspection.update(particles,tick,params.radius*.35f,{},params.structure);
    std::unordered_set<unsigned> bodies;
    unsigned largest=0;
    double withinBodyVariation=0,bodyRadius=0;
    for (const auto& p : particles) if (const auto hit=inspection.hover(p.x,p.y,.001f)) {
        if (bodies.insert(hit->body.id).second) {
            withinBodyVariation+=hit->body.patches*std::sqrt(hit->body.feedingVariance+hit->body.movementVariance);
            bodyRadius+=hit->body.patches*hit->body.radius;
        }
        largest=std::max(largest,hit->body.patches);
    }
    double biomass=0,detritus=0,injected=0,plantMass=0,production=0,grazed=0,intake=0,growth=0,alignment=0;
    unsigned growing=0,branches=0,connections=0,neuralCells=0; double bondStrain=0,neuralPaid=0,neuralMemory=0;
    const auto cellIndex=indexCells(particles,params.structure);
    std::unordered_set<std::uint64_t> genotypes;
    std::unordered_set<std::uint32_t> regulatoryGenotypes;
    double feeding=0,movement=0,flux=0,edgeFeeding=0,coreFeeding=0;
    unsigned edgeCount=0,coreCount=0;
    unsigned generation=0;
    for (const auto& p : particles) {
        if (neuralActive(p,params)) {
            ++neuralCells; neuralPaid+=p.neuralPaid;
            for (const auto value:p.neuralMemory) neuralMemory+=value*value;
        }
        if (params.structure) {
            branches+=bondDegree(p)>=3; bondStrain+=p.bondStrain;
            for (const auto id:p.bonds) if (id!=NoCell && p.id<id && cellIndex.contains(id)) ++connections;
        }
        biomass+=p.biomass; genotypes.insert((static_cast<std::uint64_t>(p.regulatoryGenome)<<32)|p.genome);
        regulatoryGenotypes.insert(p.regulatoryGenome); generation=std::max(generation,p.generation);
        feeding+=p.feeding; movement+=p.movement; flux+=std::abs(p.energyFlux);
        intake+=p.intake; growth+=p.growth; alignment+=p.foraging; growing+=p.growth>1e-6f;
        if (p.membrane>.7f) { edgeFeeding+=p.feeding; ++edgeCount; }
        if (p.membrane<.3f) { coreFeeding+=p.feeding; ++coreCount; }
    }
    for (const auto& c : field) {
        detritus+=c.detritus+c.recycled/RecycleScale+c.recycledFine/FineRecycleScale; injected+=c.injected;
        plantMass+=c.plants; production+=c.produced; grazed+=c.grazed;
    }
    const auto ecology=params.ecology ? gpu.readEcologyStats() : EcologyStats{};
    out<<tick<<','<<tick*TickDt<<','<<params.feedRate<<','<<speed/n<<','<<a/n<<','<<inhibitor/n
       <<','<<energy/n<<','<<activity/n<<','<<fuel<<','<<translation/n/elapsed
       <<','<<std::sqrt(deformation/n)/elapsed<<','<<radius/n<<','<<aspect/n<<','<<bodies.size()<<','<<largest
       <<','<<particles.size()<<','<<biomass<<','<<ecology.births<<','<<ecology.deaths<<','<<ecology.mutations<<','<<genotypes.size()<<','<<generation
       <<','<<detritus<<','<<injected;
    for (const auto count : ecology.lineages) out<<','<<count;
    out<<','<<(params.ecology ? crossFamilyContacts(particles,params.radius) : 0)
       <<','<<feeding/n<<','<<movement/n<<','<<(particles.empty() ? 0 : std::max(0.0,1-feeding/n-movement/n))<<','<<withinBodyVariation/n
       <<','<<edgeFeeding/std::max(1u,edgeCount)<<','<<coreFeeding/std::max(1u,coreCount)
       <<','<<flux/n<<','<<regulatoryGenotypes.size()<<','<<plantMass<<','<<production<<','<<grazed
       <<','<<intake/n<<','<<growth/n<<','<<growing<<','<<alignment/n<<','<<bodyRadius/n<<','<<connections<<','<<branches<<','<<bondStrain/n<<','<<neuralCells<<','<<neuralPaid/n<<','<<std::sqrt(neuralMemory/(4*n));
    std::unordered_map<unsigned,unsigned> organisms; unsigned fertile=0,organismGeneration=0,developedOffspring=0,largestOrganism=0;
    for (const auto& p:particles) if (p.organism!=NoCell) {
        ++organisms[p.organism]; fertile+=p.germline; organismGeneration=std::max(organismGeneration,p.organismGeneration);
    }
    for (const auto& [id,count]:organisms) largestOrganism=std::max(largestOrganism,count);
    std::unordered_set<unsigned> offspring;
    for (const auto& p:particles) if (p.organismGeneration && organisms[p.organism]>=4) offspring.insert(p.organism);
    developedOffspring=static_cast<unsigned>(offspring.size());
    out<<','<<ecology.propagules<<','<<organisms.size()<<','<<fertile<<','<<organismGeneration<<','<<largestOrganism<<','<<developedOffspring<<'\n';
    previous=particles; previousTick=tick;
}

int headless(al::Gpu& gpu, const Options& options) {
    using namespace al;
    if (!options.validateLifePrefix.empty()) {
        if (!options.controllers || options.controllers->size()!=1) throw std::invalid_argument("life validation requires exactly one --controller FILE");
        return validateLife(gpu,options.controllers->front(),options.validateLifePrefix,options.lifeSeconds);
    }
    if (!options.evolveLifePrefix.empty()) return evolveLife(gpu,options.evolveLifePrefix,options.generations,options.population,options.seed,options.lifeSeconds);
    if (options.propaguleTest) return propaguleExperiments(gpu,options.capture);
    if (!options.evolvePrefix.empty()) return evolveControllers(gpu,options.evolvePrefix,options.generations,options.population,options.seed);
    if (options.neuralTest) return neuralExperiments(gpu);
    if (options.selfTest) return selfTest(gpu);
    if (options.plantTest) return plantExperiments(gpu,options.capture);
    if (options.socialTest) return socialExperiments(gpu,options.capture);
    if (options.structureTest) return structureExperiments(gpu,options.capture);
    auto params=configured(options,options.preset);
    auto initial=initialState(options,params);
    const unsigned capacity=params.ecology ? (options.capacity ? options.capacity : std::min(MaxParticles,std::max(1024u,options.count*4))) : 0;
    const auto environment=seedResources(params.vegetation,options.seed);
    gpu.seed(initial,true,capacity,&environment);
    const float normalFeed=params.feedRate;
    std::ofstream trace;
    std::vector<Particle> lastSample;
    unsigned lastSampleTick=0;
    if (!options.trace.empty()) {
        trace.open(options.trace);
        if (!trace) throw std::runtime_error("failed to open trace CSV");
        trace<<"tick,seconds,feed_rate,mean_speed,activator,inhibitor,energy,activity,field_fuel,seed_translation_speed,seed_deformation_speed,seed_radius,seed_aspect,body_count,largest_body,population,biomass,births,deaths,mutations,genotypes,max_generation,detritus,injected,lineage_1,lineage_2,lineage_3,lineage_4,cross_family_contacts,feeding_effort,movement_effort,support_effort,within_body_variation,edge_feeding,core_feeding,mean_abs_flux,regulatory_genotypes,field_plants,plant_production,grazed,mean_intake,mean_growth,growing_patches,foraging_alignment,body_radius,bond_edges,branch_points,mean_bond_strain,neural_cells,neural_paid,neural_memory,propagules,organism_lineages,fertile_cells,max_organism_generation,largest_organism,developed_offspring\n"<<std::setprecision(9);
        traceSample(trace,gpu,0,params,lastSample,lastSampleTick);
    }
    const auto start=std::chrono::steady_clock::now();
    bool wounded=false;
    for (unsigned tick=0;tick<options.ticks;) {
        if (options.feedingCycle) params.feedRate=tick>=options.ticks/3 && tick<2*options.ticks/3 ? 0 : normalFeed;
        if (options.wound && !wounded && tick>=options.ticks/2) {
            const auto before=gpu.readParticles();
            if (before.empty()) { wounded=true; continue; }
            initial=exciseDisk(before,before.front().x,before.front().y,10);
            gpu.seed(initial,false); wounded=true;
            std::cout<<"Wound at tick "<<tick<<": removed "<<before.size()-initial.size()<<" patches\n";
        }
        unsigned stop=options.wound && !wounded ? options.ticks/2 : options.ticks;
        if (trace.is_open()) stop=std::min(stop,(tick/options.traceEvery+1)*options.traceEvery);
        if (options.feedingCycle) {
            if (tick<options.ticks/3) stop=std::min(stop,options.ticks/3);
            else if (tick<2*options.ticks/3) stop=std::min(stop,2*options.ticks/3);
        }
        const unsigned batch=std::min(8u,stop-tick);
        gpu.advance(batch,params); tick+=batch;
        if (trace.is_open() && (tick%options.traceEvery==0 || tick==options.ticks)) traceSample(trace,gpu,tick,params,lastSample,lastSampleTick);
    }
    if (trace.is_open()) { trace.close(); if (!trace) throw std::runtime_error("failed to write trace CSV"); }
    const auto state=gpu.readParticles();
    verifyState(state,initial,params);
    validateResources(gpu.readResources());
    double meanSpeed=0;
    for (const auto& p : state) meanSpeed+=std::hypot(p.vx,p.vy)/state.size();
    std::cout<<"particles="<<state.size()<<" ticks="<<options.ticks<<" simulated_seconds="<<options.ticks*TickDt
        <<" mean_speed="<<meanSpeed<<" elapsed_seconds="
        <<std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count()<<'\n';
    if (params.morphogenesis) {
        double meanA=0,meanI=0; unsigned boundary=0,interior=0;
        for (const auto& p : state) { meanA+=p.activator/state.size(); meanI+=p.inhibitor/state.size(); boundary+=p.membrane>.7f; interior+=p.membrane<.3f; }
        std::cout<<"mean_activator="<<meanA<<" mean_inhibitor="<<meanI<<" boundary_patches="<<boundary<<" interior_patches="<<interior<<'\n';
    }
    if (params.energyEnabled) {
        double stored=0,fuel=0,activity=0;
        for (const auto& p : state) { stored+=p.energy; activity+=p.activity/state.size(); }
        for (const auto& cell : gpu.readResources()) fuel+=cell.fuel;
        std::cout<<"stored_energy="<<stored<<" mean_energy="<<stored/std::max<std::size_t>(1,state.size())<<" mean_activity="<<activity<<" field_fuel="<<fuel<<'\n';
    }
    if (params.ecology) {
        const auto s=gpu.readEcologyStats();
        unsigned families=0; for (const auto n : s.lineages) families+=n;
        if (s.alive!=state.size() || s.alive>capacity || families!=s.alive) throw std::runtime_error("population counters disagree with live particles");
        std::cout<<"population="<<s.alive<<" capacity="<<capacity<<" births="<<s.births<<" deaths="<<s.deaths<<" mutations="<<s.mutations<<" propagules="<<s.propagules<<'\n';
        double plantMass=0,production=0,grazed=0,biomass=0,growth=0;
        for (const auto& c:gpu.readResources()) { plantMass+=c.plants; production+=c.produced; grazed+=c.grazed; }
        for (const auto& p:state) { biomass+=p.biomass; growth+=p.growth; }
        std::cout<<"biomass="<<biomass<<" growth_per_second="<<growth<<" plants="<<plantMass<<" plant_production="<<production<<" grazed="<<grazed<<'\n';
    }
    if (!options.dump.empty()) {
        std::ofstream csv(options.dump);
        csv<<"id,species,x,y,vx,vy,activator,inhibitor,membrane,density,polarity_x,polarity_y,energy,activity,tension,biomass,starvation,genome,parent_id,generation,feeding_effort,movement_effort,support_effort,energy_flux,regulatory_genome,intake,growth,sensed_food,foraging_alignment,bond_count,bond_strain,bond_frame";
        for (unsigned i=0;i<BondSlots;++i) csv<<",bond_"<<i<<",rest_"<<i<<",angle_"<<i;
        csv<<",controller,neural_active,neural_tick,neural_paid";
        for (unsigned i=0;i<4;++i) csv<<",memory_"<<i<<",action_"<<i<<",neural_role_"<<i;
        csv<<",organism_id,organism_parent,organism_generation,germline,organism_age,bud_clock\n"<<std::setprecision(9);
        for (const auto& p : state) { csv<<p.id<<','<<p.species<<','<<p.x<<','<<p.y<<','<<p.vx<<','<<p.vy<<','<<p.activator<<','<<p.inhibitor<<','<<p.membrane<<','<<p.density<<','<<p.polarityX<<','<<p.polarityY<<','<<p.energy<<','<<p.activity<<','<<p.tension<<','<<p.biomass<<','<<p.starvation<<','<<p.genome<<','<<p.parentId<<','<<p.generation<<','<<p.feeding<<','<<p.movement<<','<<supportEffort(p)<<','<<p.energyFlux<<','<<p.regulatoryGenome<<','<<p.intake<<','<<p.growth<<','<<p.food<<','<<p.foraging<<','<<p.bondCount<<','<<p.bondStrain<<','<<p.bondFrame;
            for (unsigned i=0;i<BondSlots;++i) csv<<','<<p.bonds[i]<<','<<p.bondLengths[i]<<','<<p.bondAngles[i];
            csv<<','<<p.controller<<','<<neuralActive(p,params)<<','<<p.neuralTicks<<','<<p.neuralPaid;
            for (unsigned i=0;i<4;++i) csv<<','<<p.neuralMemory[i]<<','<<p.neuralActions[i]<<','<<p.neuralRoles[i];
            csv<<','<<p.organism<<','<<p.organismParent<<','<<p.organismGeneration<<','<<p.germline<<','<<p.organismAge<<','<<p.budClock<<'\n';
        }
        csv.close(); if (!csv) throw std::runtime_error("failed to write state CSV");
    }
    if (!options.capture.empty()) {
        Overlay overlay;
        UiState ui{params,options.preset,static_cast<unsigned>(state.size()),options.seed,options.ticks,true,1,0,options.zoom,options.mode};
        Camera camera{WorldWidth/2,WorldHeight/2,options.zoom};
        float mx=-1,my=-1;
        if (options.inspectId) {
            const auto found=std::find_if(state.begin(),state.end(),[&](const auto& p) { return p.id==*options.inspectId; });
            if (found==state.end()) throw std::invalid_argument("inspect ID is not in current state");
            camera.x=found->x; camera.y=found->y;
            Inspection inspection; inspection.update(state,options.ticks,params.radius*.35f,{},params.structure);
            ui.inspection=inspection.hover(found->x,found->y,1);
            const auto canvas=Overlay::canvas(1440,900);
            mx=canvas.x+canvas.w*.5f; my=canvas.y+canvas.h*.5f;
            std::cout<<"inspected_patch="<<found->id<<" body_patches="<<ui.inspection->body.patches<<'\n';
        }
        ui.camera=camera;
        ui.darkMode=options.darkMode;
        ui.infoOpen=options.infoOpen;
        ui.inspectionEnabled=!options.noInspection;
        ui.plantsVisible=!options.hidePlants;
        if (params.ecology) ui.ecology=gpu.readEcologyStats();
        ui.capacity=gpu.capacity();
        overlay.build(1440,900,ui,mx,my);
        gpu.frame(0,params,camera,options.mode,1440,900,Overlay::canvas(1440,900),overlay.vertices(),options.darkMode,ui.plantsVisible);
        gpu.capture(options.capture);
        std::cout<<"Saved "<<options.capture<<'\n';
    }
    return 0;
}

int interactive(al::Gpu& gpu, SDL_Window* window, const Options& options) {
    using namespace al;
    UiState state{configured(options,options.preset),options.preset,options.count,options.seed,0,options.paused,1,0,1,options.mode};
    state.darkMode=options.darkMode;
    state.infoOpen=options.infoOpen;
    state.inspectionEnabled=!options.noInspection;
    state.plantsVisible=!options.hidePlants;
    Camera camera{WorldWidth/2,WorldHeight/2,options.zoom};
    Overlay overlay;
    Inspection inspection;
    std::future<std::pair<std::uint64_t,Inspection>> inspectionWorker;
    std::stop_source inspectionStop;
    std::uint64_t inspectionGeneration=0;
    auto lastInspection=std::chrono::steady_clock::now()-std::chrono::seconds(1);
    auto lastPopulation=lastInspection;
    bool running=true, dragging=false, step=false, capture=false;
    double accumulator=0;
    auto previous=std::chrono::steady_clock::now(), fpsStart=previous;
    unsigned frames=0;
    struct Sample { double frame, events, ui, inspection, gpu, wait, record, submit; unsigned ticks; std::size_t vertices; };
    std::vector<Sample> samples;
    unsigned totalFrames=0;
    const auto reset=[&]() {
        state.count=options.count;
        const auto initial=initialState(options,state.parameters);
        const unsigned capacity=state.parameters.ecology ? (options.capacity ? options.capacity : std::min(MaxParticles,std::max(1024u,options.count*4))) : 0;
        const auto environment=seedResources(state.parameters.vegetation,options.seed);
        gpu.seed(initial,true,capacity,&environment);
        state.capacity=gpu.capacity();
        state.ecology={}; state.ecology.alive=options.count;
        for (const auto& p : initial) ++state.ecology.lineages[p.species];
        lastPopulation=std::chrono::steady_clock::now()-std::chrono::seconds(1);
        inspection.clear(); state.inspection.reset();
        inspectionStop.request_stop(); ++inspectionGeneration;
        state.tick=0; accumulator=0;
    };
    reset();
    if (options.warmupTicks) {
        SDL_SetWindowTitle(window,"Artificial Life Lab / preparing developed world");
        for (unsigned tick=0;tick<options.warmupTicks;) {
            const auto batch=std::min(8u,options.warmupTicks-tick);
            gpu.advance(batch,state.parameters); tick+=batch;
            if (tick%120==0) SDL_PumpEvents();
        }
        state.tick=options.warmupTicks;
        if (state.parameters.ecology) { state.ecology=gpu.readEcologyStats(); state.count=state.ecology.alive; }
        else gpu.readParticles(); // Finish preparation before measuring desktop frames.
        SDL_SetWindowTitle(window,"Artificial Life Lab");
        previous=fpsStart=std::chrono::steady_clock::now();
        std::cout<<"Prepared ticks="<<state.tick<<" population="<<state.count<<'\n';
    }
    const auto act=[&](Action action) {
        switch (action) {
        case Action::Pause: state.paused=!state.paused; accumulator=0; break;
        case Action::Step: state.paused=true; step=true; accumulator=0; break;
        case Action::Reset: reset(); break;
        case Action::Membranes: case Action::Pursuit: case Action::Symbiosis: case Action::Protocells: case Action::Filaments: case Action::Ecosystem: case Action::Tissue:
            state.preset=action==Action::Membranes ? Preset::Membranes : action==Action::Pursuit ? Preset::Pursuit :
                action==Action::Symbiosis ? Preset::Symbiosis : action==Action::Protocells ? Preset::Protocells : action==Action::Filaments ? Preset::Filaments : action==Action::Tissue ? Preset::Tissue : Preset::Ecosystem;
            state.parameters=configured(options,state.preset);
            reset(); break;
        case Action::Microscope: state.mode=0; state.infoOpen=false; break;
        case Action::Particles: state.mode=1; state.infoOpen=false; break;
        case Action::Density: state.mode=2; state.infoOpen=false; break;
        case Action::Regulation: state.mode=3; state.infoOpen=false; break;
        case Action::Energy: state.mode=4; state.infoOpen=false; break;
        case Action::Nutrients: state.mode=5; state.infoOpen=false; break;
        case Action::Roles: state.mode=6; state.infoOpen=false; break;
        case Action::Budding:
            if (state.parameters.structure) {
                if (!state.parameters.propagules) { state.parameters.propagules=true; state.parameters.budding=true; }
                else state.parameters.budding=!state.parameters.budding;
            }
            break;
        case Action::Neural:
            if (state.parameters.structure) state.parameters.neural=!state.parameters.neural;
            break;
        case Action::Structure:
            if (state.parameters.structure) {
                const bool on=state.parameters.bondStrength>0 || state.parameters.bendStrength>0;
                const auto defaults=parametersFor(state.preset);
                state.parameters.bondStrength=on ? 0 : defaults.bondStrength;
                state.parameters.bendStrength=on ? 0 : defaults.bendStrength;
            }
            break;
        case Action::Plants: state.plantsVisible=!state.plantsVisible; break;
        case Action::Chasing: {
            const float baseline=parametersFor(state.preset).pursuit;
            const float rate=options.pursuit.value_or(baseline);
            state.parameters.pursuit=state.parameters.pursuit>0 ? 0 : (rate>0 ? rate : baseline);
            break;
        }
        case Action::Info: state.infoOpen=!state.infoOpen; dragging=false; break;
        case Action::Inspection:
            state.inspectionEnabled=!state.inspectionEnabled;
            if (!state.inspectionEnabled) {
                state.inspection.reset(); inspection.clear();
                inspectionStop.request_stop(); ++inspectionGeneration; gpu.discardInspection();
            }
            lastInspection=std::chrono::steady_clock::now()-std::chrono::seconds(1);
            break;
        case Action::Feeding: {
            const float rate=options.feedRate.value_or(parametersFor(state.preset).feedRate);
            state.parameters.feedRate=state.parameters.feedRate>0 ? 0 : (rate>0 ? rate : parametersFor(state.preset).feedRate);
            break;
        }
        case Action::Theme: state.darkMode=!state.darkMode; break;
        case Action::Slower: state.speed=std::max(.125f,state.speed*.5f); accumulator=0; break;
        case Action::Faster: state.speed=std::min(8.0f,state.speed*2); accumulator=0; break;
        case Action::Capture: capture=true; break;
        }
    };
    while (running) {
        const auto frameStart=std::chrono::steady_clock::now();
        int width=0,height=0,logicalWidth=0,logicalHeight=0;
        SDL_GetWindowSizeInPixels(window,&width,&height);
        SDL_GetWindowSize(window,&logicalWidth,&logicalHeight);
        if (width<=0 || height<=0 || logicalWidth<=0 || logicalHeight<=0 || (SDL_GetWindowFlags(window)&SDL_WINDOW_MINIMIZED)) {
            SDL_Event event;
            while (SDL_PollEvent(&event)) if (event.type==SDL_EVENT_QUIT || event.type==SDL_EVENT_WINDOW_CLOSE_REQUESTED) running=false;
            previous=std::chrono::steady_clock::now();
            SDL_Delay(20); continue;
        }
        const float scaleX=static_cast<float>(width)/logicalWidth, scaleY=static_cast<float>(height)/logicalHeight;
        const auto canvas=Overlay::canvas(width,height);
        float mx=0,my=0;
        SDL_GetMouseState(&mx,&my); mx*=scaleX; my*=scaleY;
        state.zoom=camera.zoom;
        const auto uiBeforeStart=std::chrono::steady_clock::now();
        if (overlay.needsLayout(width,height)) overlay.build(width,height,state,mx,my);
        const auto eventsStart=std::chrono::steady_clock::now();
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type==SDL_EVENT_QUIT || event.type==SDL_EVENT_WINDOW_CLOSE_REQUESTED) running=false;
            if (event.type==SDL_EVENT_KEY_DOWN && !event.key.repeat) {
                switch (event.key.key) {
                case SDLK_ESCAPE: running=false; break;
                case SDLK_SPACE: act(Action::Pause); break;
                case SDLK_N: act(Action::Step); break;
                case SDLK_R: act(Action::Reset); break;
                case SDLK_1: act(Action::Membranes); break;
                case SDLK_2: act(Action::Pursuit); break;
                case SDLK_3: act(Action::Symbiosis); break;
                case SDLK_4: act(Action::Protocells); break;
                case SDLK_5: act(Action::Filaments); break;
                case SDLK_6: act(Action::Ecosystem); break;
                case SDLK_7: act(Action::Tissue); break;
                case SDLK_B: act(Action::Structure); break;
                case SDLK_U: act(Action::Neural); break;
                case SDLK_O: act(Action::Budding); break;
                case SDLK_V: state.mode=(state.mode+1)%7; state.infoOpen=false; break;
                case SDLK_L: state.mode=6; state.infoOpen=false; break;
                case SDLK_P: act(Action::Plants); break;
                case SDLK_C: act(Action::Chasing); break;
                case SDLK_Q: act(Action::Nutrients); break;
                case SDLK_I: act(Action::Info); break;
                case SDLK_H: act(Action::Inspection); break;
                case SDLK_G: act(Action::Feeding); break;
                case SDLK_T: act(Action::Theme); break;
                case SDLK_D:
                    if (!state.infoOpen && mx>=canvas.x && my>=canvas.y && my<canvas.y+canvas.h) {
                        const auto view=cameraView(camera,canvas);
                        auto before=gpu.readParticles();
                        try {
                            const auto after=exciseDisk(before,view.x+(mx-canvas.x-canvas.w*.5f)/canvas.w*view.width,
                                view.y+(my-canvas.y-canvas.h*.5f)/canvas.h*view.height,12);
                            if (after.size()!=before.size()) { gpu.seed(after,false); state.count=static_cast<unsigned>(after.size()); accumulator=0; inspection.clear(); state.inspection.reset(); inspectionStop.request_stop(); ++inspectionGeneration; }
                        } catch (const std::invalid_argument&) { SDL_Log("Wound ignored: at least one patch must remain"); }
                    }
                    break;
                case SDLK_LEFTBRACKET: act(Action::Slower); break;
                case SDLK_RIGHTBRACKET: act(Action::Faster); break;
                case SDLK_F: camera=Camera{}; break;
                case SDLK_S: act(Action::Capture); break;
                default: break;
                }
            }
            if (event.type==SDL_EVENT_MOUSE_BUTTON_DOWN) {
                const float x=event.button.x*scaleX,y=event.button.y*scaleY;
                if (event.button.button==SDL_BUTTON_LEFT) {
                    if (const auto action=overlay.hit(x,y)) act(*action);
                    else if (!state.infoOpen && x>=canvas.x && y>=canvas.y && y<canvas.y+canvas.h) dragging=true;
                }
                if (!state.infoOpen && event.button.button==SDL_BUTTON_MIDDLE && x>=canvas.x && y>=canvas.y && y<canvas.y+canvas.h) dragging=true;
            }
            if (event.type==SDL_EVENT_MOUSE_BUTTON_UP) dragging=false;
            if (event.type==SDL_EVENT_WINDOW_FOCUS_LOST) dragging=false;
            if (event.type==SDL_EVENT_MOUSE_MOTION && dragging) {
                const auto view=cameraView(camera,canvas);
                camera.x-=event.motion.xrel*scaleX/canvas.w*view.width;
                camera.y-=event.motion.yrel*scaleY/canvas.h*view.height;
                camera.x=std::clamp(camera.x,0.0f,WorldWidth);
                camera.y=std::clamp(camera.y,0.0f,WorldHeight);
            }
            if (!state.infoOpen && event.type==SDL_EVENT_MOUSE_WHEEL && mx>=canvas.x && my>=canvas.y && my<canvas.y+canvas.h) {
                const auto before=cameraView(camera,canvas);
                const float wheel=event.wheel.direction==SDL_MOUSEWHEEL_FLIPPED ? -event.wheel.y : event.wheel.y;
                camera.zoom=std::clamp(camera.zoom*std::exp(wheel*.12f),.65f,12.0f);
                const auto after=cameraView(camera,canvas);
                camera.x+=(mx-canvas.x-canvas.w*.5f)/canvas.w*(before.width-after.width);
                camera.y+=(my-canvas.y-canvas.h*.5f)/canvas.h*(before.height-after.height);
                camera.x=std::clamp(camera.x,0.0f,WorldWidth);
                camera.y=std::clamp(camera.y,0.0f,WorldHeight);
            }
        }
        if (!running) break;
        const auto now=std::chrono::steady_clock::now();
        const double elapsed=std::min(.1,std::chrono::duration<double>(now-previous).count()); previous=now;
        unsigned ticks=0;
        if (!state.paused) {
            constexpr unsigned maxFrameTicks=32;
            accumulator=std::min(accumulator+elapsed*state.speed,maxFrameTicks*static_cast<double>(TickDt));
            while (accumulator>=TickDt && ticks<maxFrameTicks) { accumulator-=TickDt; ++ticks; }
        }
        if (step) { ticks=1; step=false; }
        state.tick+=ticks;
        ++frames;
        const double fpsElapsed=std::chrono::duration<double>(now-fpsStart).count();
        if (fpsElapsed>=.5) { state.fps=static_cast<float>(frames/fpsElapsed); frames=0; fpsStart=now; }
        state.zoom=camera.zoom;
        state.camera=camera;
        const auto inspectStart=std::chrono::steady_clock::now();
        if (auto population=gpu.pollEcologyStats()) if (state.parameters.ecology) {
            state.ecology=*population; state.count=population->alive;
        }
        if (state.parameters.ecology && now-lastPopulation>=std::chrono::milliseconds(500)) {
            gpu.requestEcologyStats(); lastPopulation=now;
        }
        if (inspectionWorker.valid() && inspectionWorker.wait_for(std::chrono::seconds(0))==std::future_status::ready) {
            auto [generation,result]=inspectionWorker.get();
            if (generation==inspectionGeneration) inspection=std::move(result);
        }
        if (!state.inspectionEnabled) gpu.pollInspection(); // Retire discarded work without mapping/copying it.
        if (state.inspectionEnabled && !state.infoOpen && !inspectionWorker.valid()) if (auto snapshot=gpu.pollInspection()) {
            inspectionStop=std::stop_source{};
            const auto token=inspectionStop.get_token();
            const auto radius=state.parameters.radius*.35f;
            const auto generation=inspectionGeneration;
            inspectionWorker=std::async(std::launch::async,[snapshot=std::move(*snapshot),radius,generation,token,structural=state.parameters.structure]() mutable {
                Inspection result; result.update(std::move(snapshot.particles),snapshot.tick,radius,token,structural);
                return std::pair{generation,std::move(result)};
            });
        }
        state.inspection.reset();
        if (state.inspectionEnabled && !state.infoOpen && mx>=canvas.x && my>=canvas.y && my<canvas.y+canvas.h && !overlay.hit(mx,my)) {
            const auto view=cameraView(camera,canvas);
            const float wx=view.x+(mx-canvas.x-canvas.w*.5f)/canvas.w*view.width;
            const float wy=view.y+(my-canvas.y-canvas.h*.5f)/canvas.h*view.height;
            state.inspection=inspection.hover(wx,wy,std::max(5.0f,8*view.width/canvas.w));
            if (!inspectionWorker.valid() && now-lastInspection>=std::chrono::milliseconds(200)) { gpu.requestInspection(state.tick-ticks); lastInspection=now; }
        }
        const auto uiAfterStart=std::chrono::steady_clock::now();
        overlay.build(width,height,state,mx,my);
        const auto gpuStart=std::chrono::steady_clock::now();
        gpu.frame(ticks,state.parameters,camera,state.mode,width,height,canvas,overlay.vertices(),state.darkMode,state.plantsVisible);
        const auto gpuEnd=std::chrono::steady_clock::now();
        if (capture) {
            std::filesystem::create_directories("captures");
            const auto stamp=std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
            const auto path="captures/artlife-"+std::to_string(stamp)+".bmp";
            gpu.capture(path); std::cout<<"Saved "<<path<<'\n'; capture=false;
        }
        SDL_Delay(1);
        ++totalFrames;
        if (options.profile) {
            const auto ms=[](auto a,auto b) { return std::chrono::duration<double,std::milli>(b-a).count(); };
            const auto& gpuMetrics=gpu.frameMetrics();
            samples.push_back({ms(frameStart,std::chrono::steady_clock::now()),ms(eventsStart,now),
                ms(uiBeforeStart,eventsStart)+ms(uiAfterStart,gpuStart),ms(inspectStart,uiAfterStart),ms(gpuStart,gpuEnd),
                gpuMetrics.swapWaitMs,gpuMetrics.recordMs,gpuMetrics.submitMs,ticks,overlay.vertices().size()});
        }
        if (options.frameLimit && totalFrames>=options.frameLimit) running=false;
    }
    inspectionStop.request_stop();
    if (options.profile && !samples.empty()) {
        const auto mean=[&](auto value) { double sum=0; for(const auto& s:samples) sum+=value(s); return sum/samples.size(); };
        std::vector<double> durations; for (const auto& s:samples) durations.push_back(s.frame);
        std::sort(durations.begin(),durations.end());
        std::cout<<"PROFILE frames="<<samples.size()<<" mean_ms="<<mean([](auto s){return s.frame;})
            <<" p95_ms="<<durations[static_cast<std::size_t>((durations.size()-1)*.95)]
            <<" events_ms="<<mean([](auto s){return s.events;})<<" ui_ms="<<mean([](auto s){return s.ui;})
            <<" inspection_ms="<<mean([](auto s){return s.inspection;})<<" gpu_cpu_ms="<<mean([](auto s){return s.gpu;})
            <<" swap_wait_ms="<<mean([](auto s){return s.wait;})<<" record_ms="<<mean([](auto s){return s.record;})
            <<" submit_ms="<<mean([](auto s){return s.submit;})<<" ticks_per_frame="<<mean([](auto s){return s.ticks;})
            <<" ui_vertices="<<mean([](auto s){return s.vertices;})<<'\n';
    }
    return 0;
}
}

int main(int argc, char** argv) {
    bool headlessMode=false;
    try {
        const auto options=parse(argc,argv);
        if (options.help) { help(); return 0; }
        headlessMode=options.headless;
        // SDL's offscreen driver allows compute and texture rendering without a display.
        // Explicit user driver selection takes priority.
        if (options.headless && !SDL_getenv("SDL_VIDEODRIVER")) SDL_SetHint(SDL_HINT_VIDEO_DRIVER,"offscreen");
        if (!SDL_Init(SDL_INIT_VIDEO)) {
            std::cerr<<"SDL video unavailable: "<<SDL_GetError()<<'\n';
            return options.headless ? 77 : 1;
        }
        struct Quit { ~Quit() { SDL_Quit(); } } quit;
        std::unique_ptr<SDL_Window,decltype(&SDL_DestroyWindow)> window(nullptr,SDL_DestroyWindow);
        if (!options.headless) {
            window.reset(SDL_CreateWindow("Artificial Life Lab",1440,900,SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY));
            if (!window) throw std::runtime_error(std::string("create window: ")+SDL_GetError());
            SDL_SetWindowMinimumSize(window.get(),960,680);
        }
        al::Gpu gpu(window.get(),options.debug);
        std::cout<<"Graphics backend: "<<gpu.driver()<<'\n';
        std::cout<<"GPU: "<<gpu.deviceName()<<'\n'<<"GPU driver: "<<gpu.deviceDriver()<<'\n';
        return options.headless ? headless(gpu,options) : interactive(gpu,window.get(),options);
    } catch (const al::GpuUnavailable& e) {
        std::cerr<<(headlessMode ? "SKIP: " : "ERROR: ")<<e.what()<<'\n'; return headlessMode ? 77 : 1;
    } catch (const std::exception& e) { std::cerr<<"ERROR: "<<e.what()<<'\n'; return 1; }
}
