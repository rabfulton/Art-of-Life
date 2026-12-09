#pragma once

#include <array>
#include <cstdint>
#include <cstddef>
#include <string_view>
#include <vector>
#include <unordered_map>
#include <memory>
#include <string>

namespace al {
constexpr float WorldWidth = 1024.0f;
constexpr float WorldHeight = 640.0f;
constexpr float TickDt = 1.0f / 120.0f;
constexpr std::uint32_t SpeciesCount = 4;
constexpr std::uint32_t MaxParticles = 262144;
constexpr std::uint32_t NoCell=0xffffffffu;
constexpr unsigned BondSlots=8;
constexpr unsigned NeuralInputs=12,NeuralMemory=4,NeuralHidden=12,NeuralOutputs=12;
constexpr unsigned NeuralWeights=(NeuralInputs+NeuralMemory+1)*NeuralHidden+(NeuralHidden+1)*NeuralOutputs;
constexpr unsigned NeuralPeriod=6,MaxControllers=16;
struct ControllerProgram { std::array<float,NeuralWeights> weights{}; };
using ControllerLibrary=std::vector<ControllerProgram>;

// Matches HLSL StructuredBuffer layout. Identity is independent of storage order.
struct alignas(16) Particle {
    float x{}, y{}, vx{}, vy{};
    std::uint32_t species{}, id{};
    float tension=0;
    std::uint32_t genome{};
    float activator = .25f, inhibitor = .15f, membrane = .5f, density = 0;
    float polarityX = 1, polarityY = 0, energy = .75f, activity = 1;
    float biomass=1, starvation=0;
    std::uint32_t parentId=0xffffffffu, generation=0;
    float feeding=1.0f/3, movement=1.0f/3, energyFlux=0;
    std::uint32_t regulatoryGenome=128u|(128u<<8)|(191u<<16)|(191u<<24);
    float intake=0, growth=0, food=0, foraging=0;
    std::array<std::uint32_t,BondSlots> bonds{NoCell,NoCell,NoCell,NoCell,NoCell,NoCell,NoCell,NoCell};
    std::array<float,BondSlots> bondLengths{},bondAngles{};
    float bondFrame=0,bondStrain=0,bondCount=0,bondPadding=0;
    std::array<float,4> neuralMemory{},neuralActions{},neuralRoles{};
    std::uint32_t controller=NoCell,neuralTicks=0;
    float neuralPaid=0,neuralPadding=0;
    std::uint32_t organism=NoCell,organismParent=NoCell,organismGeneration=0,germline=0;
    float organismAge=0,budClock=0,lifePadding0=0,lifePadding1=0;
};
static_assert(sizeof(Particle) == 320);
static_assert(offsetof(Particle,tension)==24 && offsetof(Particle,activator)==32 && offsetof(Particle,polarityX)==48);
static_assert(offsetof(Particle,feeding)==80 && offsetof(Particle,regulatoryGenome)==92);
static_assert(offsetof(Particle,intake)==96);
static_assert(offsetof(Particle,bonds)==112 && offsetof(Particle,bondLengths)==144 && offsetof(Particle,bondAngles)==176);
static_assert(offsetof(Particle,bondFrame)==208);
static_assert(offsetof(Particle,neuralMemory)==224 && offsetof(Particle,controller)==272);
static_assert(offsetof(Particle,organism)==288 && offsetof(Particle,organismAge)==304);

struct alignas(16) Perception {
    float density{}, activator{}, inhibitor{}, weight{};
    float outwardX{}, outwardY{}, polarityX{}, polarityY{};
    float conductance{}, chaseX{}, chaseY{}, foreignWeight{};
};
static_assert(sizeof(Perception) == 48);

struct Parameters {
    float radius = 24.0f;
    float strength = 42.0f;
    float friction = 3.5f;
    float maxSpeed = 55.0f;
    float repulsion = 3.0f;
    std::array<float, 16> attraction{};
    bool morphogenesis = false, signals = true;
    float targetDensity = 16, pressure = 2, anisotropy = .15f, alignment = 3;
    float diffusion = 2, response = 2, motility = 0;
    bool active = false;
    float contraction = 0, chemotaxis = 0;
    bool energyEnabled = false;
    float uptakeRate = .18f, maintenance = .06f, signalCost = .025f, motionCost = .025f, feedRate = 6;
    bool ecology=false;
    float growthRate=.06f, deathDelay=20, mutationRate=.12f, recycleYield=.8f;
    float decayRate=.015f, mineralization=.8f;
    bool differentiation=false;
    float sharingRate=0, roleResponse=1;
    bool vegetation=false;
    float plantGrowth=.08f, plantSpread=.02f, growthReserve=.3f;
    float pursuit=0;
    bool structure=false;
    float bondStrength=2.5f,bendStrength=8,bondBreak=2.6f;
    float plantRefuge=0;
    bool neural=false,blindController=false,noNeuralMemory=false,noNeuralActuation=false;
    float neuralCost=.002f;
    std::shared_ptr<const ControllerLibrary> controllers;
    bool propagules=false,budding=true;
    float budPeriod=45;
};

constexpr unsigned ResourceWidth = 64, ResourceHeight = 40, ResourceCount = ResourceWidth * ResourceHeight;
constexpr float ResourceCapacity = 2, DemandScale = 65536;
constexpr float PlantCapacity=8, FoodSenseRadius=48;
struct alignas(16) ResourceCell {
    float fuel = ResourceCapacity, allocation = 0;
    std::uint32_t demand = 0;
    float supply = 1;
    float detritus=0;
    std::uint32_t recycled=0;
    float injected=0;
    std::uint32_t recycledFine=0;
    float plants=0, grazed=0, produced=0, reserved=0;
};
static_assert(sizeof(ResourceCell)==48);
static_assert(offsetof(ResourceCell,plants)==32);
using ResourceField = std::array<ResourceCell,ResourceCount>;
constexpr float SocialRadius=64;
struct SocialCell { std::uint32_t weight{}, momentX{}, momentY{}, count{}; };
static_assert(sizeof(SocialCell)==16);
using SocialField=std::array<SocialCell,ResourceCount*SpeciesCount>;
struct SocialSignal { float x{},y{},weight{}; };
SocialField aggregateSocial(const std::vector<Particle>& particles);
SocialSignal sampleSocial(const SocialField& field,const Particle& particle);
constexpr float RecycleScale=4096, BiomassCost=1;
constexpr float FineRecycleScale=16777216;
struct Traits { float elongation{}, motility{}, metabolism{}, adhesion{}; };
struct RegulatoryTraits { float feedingBias{}, movementBias{}, boundaryResponse{}, chemicalResponse{}; };
Traits traits(std::uint32_t genome);
RegulatoryTraits regulatoryTraits(std::uint32_t genome);
std::uint32_t packGenome(float elongation,float motility,float metabolism,float adhesion);
struct alignas(16) EcologyStats {
    std::uint32_t alive{}, parents{}, candidates{}, emitted{};
    std::uint32_t nextId{}, births{}, deaths{}, mutations{};
    std::uint32_t capacityHits{}, tick{}, propagules{}, reserved1{};
    std::array<std::uint32_t,4> lineages{};
};
static_assert(sizeof(EcologyStats)==64);
std::vector<Particle> seedEcosystem(std::uint32_t count,std::uint32_t seed);
void grow(Particle& p,const Parameters& params);
float supportEffort(const Particle& p);
float transportWeight(const Particle& p,const Particle& q,const Parameters& params);
void ecologyStep(std::vector<Particle>& particles,const Parameters& params,ResourceField& resources,
                 EcologyStats& stats,unsigned capacity);
std::uint64_t crossFamilyContacts(const std::vector<Particle>& particles,float radius);
struct EnergyBudget { float uptake{}, maintenance{}, work{}; };
ResourceField seedResources(bool vegetation=false,std::uint32_t seed=42);
void advanceResources(const Parameters& params,ResourceField& resources);
void validateResources(const ResourceField& field);
unsigned resourceIndex(float x, float y);
struct FoodSample { float concentration{}, gradientX{}, gradientY{}; };
void differentiate(Particle& p,const Parameters& params,FoodSample food);
FoodSample sampleFood(const ResourceField& field, float x, float y,bool vegetation=false);
std::uint32_t energyDemand(const Particle& p, const Parameters& params);
void allocateResources(const std::vector<Particle>& particles, const Parameters& params, ResourceField& resources);
EnergyBudget metabolize(Particle& particle, const Parameters& params, const ResourceCell& cell,float pursuitEffort=0);

enum class Preset { Membranes, Pursuit, Symbiosis, Protocells, Filaments, Ecosystem, Tissue };
std::string_view presetName(Preset preset);
Parameters parametersFor(Preset preset);
std::vector<Particle> seedParticles(std::uint32_t count, std::uint32_t seed, bool bodies = false);
std::vector<Particle> seedTissue(std::uint32_t count,std::uint32_t seed,unsigned founderSize=128);
constexpr float BudCost=.12f;
bool readyToBud(const Particle& cell,const Parameters& params);
void releasePropagule(Particle& parent,Particle& child);
void connectCells(Particle& a,Particle& b);
unsigned bondDegree(const Particle& p);
float growthHeading(const Particle& p,bool neural=false);
void attachDaughter(Particle& parent,Particle& child,bool neural=false);
struct StructuralForce { float x{},y{},frame{},strain{}; unsigned degree{}; };
using CellIndex=std::unordered_map<std::uint32_t,const Particle*>;
CellIndex indexCells(const std::vector<Particle>& particles,bool enabled=true);
StructuralForce structuralForce(const Particle& p,const CellIndex& cells,const Parameters& params);
void updateStructure(Particle& p,const CellIndex& cells,const Parameters& params,float& ax,float& ay);
struct alignas(16) NeuralProposal { std::array<float,4> memory{},actions{},roles{}; };
static_assert(sizeof(NeuralProposal)==48 && sizeof(ControllerProgram)==1440);
bool neuralActive(const Particle& p,const Parameters& params);
float neuralMotor(const Particle& p,const Parameters& params);
NeuralProposal proposeController(const Particle& p,const Perception& sense,const Parameters& params,FoodSample food);
void commitController(Particle& p,const Parameters& params,const NeuralProposal& proposal);
void validateController(const ControllerProgram& program);
std::shared_ptr<const ControllerLibrary> defaultControllers();
std::shared_ptr<const ControllerLibrary> developmentalControllers();
ControllerProgram loadController(const std::string& path);
void saveController(const ControllerProgram& program,const std::string& path);
std::vector<Particle> exciseDisk(const std::vector<Particle>& particles, float x, float y, float radius);
float wrap(float value, float extent);
float displacement(float value, float extent);
void validateParameters(const Parameters& parameters);
void validateParticles(const std::vector<Particle>& particles,bool allowEmpty=false);
std::vector<Particle> referenceStep(const std::vector<Particle>& particles, const Parameters& parameters, ResourceField* resources = nullptr);
std::vector<Particle> gridStep(const std::vector<Particle>& particles, const Parameters& parameters, ResourceField* resources = nullptr);
} // namespace al
