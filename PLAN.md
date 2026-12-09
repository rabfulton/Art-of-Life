# Artificial Life Lab: research and architecture

Status: baseline and first morphogenesis substrate implemented. Local perception,
signals, polarity, density regulation, and state-dependent mechanics now support
compact differentiated bodies and filaments. See [MORPHOGENESIS.md](MORPHOGENESIS.md)
for equations and ablation results. Development was brought forward from milestone
3 to provide a richer substrate before genetics. A finite food field now funds
maintenance and active work; particle/body hover inspection and translucent stain
rendering are implemented. See [ENERGY_AND_INSPECTION.md](ENERGY_AND_INSPECTION.md).
Food-funded growth, local patch reproduction, starvation, recycling and inherited
four-trait genomes with mutation are now implemented in the Ecosystem environment.
See [ECOSYSTEM.md](ECOSYSTEM.md). Permeability barriers and
replication of adult body plans remain future work. CPU
reference, shader layouts, Vulkan compute, and offscreen views are validated on
the native NVIDIA RTX 3060 Ti (driver 615.71.09).
Use real hardware for GPU development; software Vulkan is an optional CI check.
Native hover, theme switching, reset/preset changes and resizing are validated.
Black/light backgrounds, sharp translucent contours, background inspection, and
interactive profiling are implemented; see [PERFORMANCE_AND_RENDERING.md](PERFORMANCE_AND_RENDERING.md).
Protocells and Filaments now include local activation/recovery, paid contractile
stress with finite memory, nutrient-directed polarity, and motility. Multi-seed
long-run and food-interruption experiments validate sustained dynamics rather
than only initial assembly. See [ACTIVE_TISSUE.md](ACTIVE_TISSUE.md). Those
foundations now support differential survival and reproduction in a shared
resource world. Heritable regulation of feeding, movement and structural effort,
plus conservative local reserve sharing, are implemented in the next substrate;
see [DIFFERENTIATION.md](DIFFERENTIATION.md). Growing mineral-limited plant biomass,
grazing, finite-range food seeking and food-funded body expansion are implemented;
see [PLANTS_AND_FORAGING.md](PLANTS_AND_FORAGING.md), and
[PURSUIT_AND_REGROWTH.md](PURSUIT_AND_REGROWTH.md) for slower food recovery and
energy-funded collective chasing. Persistent connections, angular memory and
directional division are implemented in the experimental Tissue environment;
see [STRUCTURAL_TISSUE.md](STRUCTURAL_TISSUE.md). Shared recurrent programs,
cell-local memory and an offline GPU genetic search are now implemented;
[NEURAL_CONTROLLERS.md](NEURAL_CONTROLLERS.md) records evolved food navigation and
sensing/memory/actuation controls. The first task shows a sensing advantage,
without a memory advantage or evolved anatomy. Next research milestones include
developmental fitness tasks, held-out adaptive-advantage experiments,
predation/other resource strategies, checkpoints and specimen discovery tools.
Funded single-cell propagules and faithful program/DNA inheritance now connect
local growth to multigeneration developmental lineages; see
[DEVELOPMENTAL_LIFE_CYCLES.md](DEVELOPMENTAL_LIFE_CYCLES.md). One constructed
germline cell per lineage controls budding. A first GPU search now selects
programs for connected fertile multicellular offspring, with held-out baseline,
memory, sensing and growth-head controls; see
[LOCAL_CONTROL_AND_SELECTION.md](LOCAL_CONTROL_AND_SELECTION.md). The initial
gain depends substantially on growth control. The next experiments should test
coordination and developmental diversity beyond faster growth and the current
constructed germline substrate. Tissue no longer inherits the global chemical
motor pulse used by the earlier active presets.

## Purpose

Build a portable digital microscopy lab for evolving particle organisms. The
visualiser should be beautiful to watch and provide enough instrumentation to
explain why structures persist, reproduce, or disappear. The research goal is to
evolve development and self-maintenance, alongside morphology and behaviour.

More computation should fund independent worlds, longer experiments, and repeated
evaluations as well as larger populations. Attractive motion is not evidence of
evolution: inheritance, variation, and differential reproductive success must be
measured separately.

## Research foundations

| Work | Useful idea | Role in this project |
| --- | --- | --- |
| [Particle Life / Clusters](https://particle-life.com/about/project.html) | Local, species-dependent interactions | First controllable baseline for collective organisation |
| [Particle Lenia](https://google-research.github.io/self-organising-systems/particle-lenia/) | Density-dependent particle interactions and organic forms | Later reference model; reproduce before extending |
| [Flow-Lenia](https://arxiv.org/abs/2506.08569) | Conserved mass and locally carried parameters | Inform resource accounting and coexistence experiments |
| [Growing neural cellular automata](https://distill.pub/2020/growing-ca/) | Local developmental rules, persistence, regeneration | Inform eventual cell regulation and differentiation |
| [Karl Sims' evolved creatures](https://www.karlsims.com/evolved-virtual-creatures.html) | Joint evolution of body and controller | Inform genotype-to-body mapping and evaluation |
| [ALIEN](https://www.alien-project.org/) | Existing GPU particle organisms and ecology | Study capabilities and tradeoffs; avoid duplicating work blindly |
| [MAP-Elites](https://arxiv.org/abs/1504.04909) | Maintain diverse successful behaviours | Organism discovery and browsing in breeding mode |
| [ASAL](https://arxiv.org/abs/2412.17799) | Automated discovery using learned visual representations | Optional later search assistant; separate from ecological validation |

The eventual combination of particle organisation, explicit resource accounting,
and an evolvable developmental programme is a proposed model. Its behaviour is a
research question, not a promised result.

## World model

- Particles represent cellular material, with position, velocity, cell state,
  resource stores, stable identity, genome reference, and optional bonds.
- 2D fields represent nutrients, chemical signals, waste, and energy sources.
- Genomes initially contain bounded parameters for adhesion, sensing, movement,
  uptake, and reproduction. Later, local regulatory networks govern development.
- Global environmental rules remain fixed within an experiment. Distinguish
  searching world rules from evolving organism genomes.
- Resource transactions explicitly account for uptake, maintenance, growth,
  reproduction, death, and recycling. Active movement has a defined cost.
- Early reproduction is an explicit resource-funded mechanism such as budding.
  Evolving replication machinery itself is a separate, harder goal.

## Evolution experiments

**Ecology mode:** organisms reproduce inside one shared world. Selection follows
from access to resources and viable descendants.

**Breeding mode:** evaluate genomes in independent arenas, mutate, and select.
Start with a simple genetic algorithm; add MAP-Elites to preserve diversity across
behavioural dimensions such as speed, symmetry, fragmentation, and efficiency.
Evaluate on multiple seeds and held-out environments. Archive ancestry and the
parameters needed to reproduce each evaluation.

## Technology decisions

- C++20 and CMake, without mandatory network access during configuration.
- [SDL3 GPU](https://wiki.libsdl.org/SDL3/CategoryGPU) for graphics and compute;
  Vulkan first, Metal and Direct3D 12 as portability targets.
- HLSL shaders compiled ahead of time. Initial Vulkan artifacts use glslang;
  SDL_shadercross is the planned path to additional backend formats.
- Initial interface uses a small built-in overlay with no downloaded assets.
  Move to Dear ImGui when genome editors, inspectors, and experiment dashboards
  justify the dependency; its SDL GPU backend already exists.
- Avoid an OpenGL compute requirement: native macOS OpenGL stops before compute
  support. Avoid a CUDA requirement to retain GPU vendor portability.
- Verify representative kernels and resource layouts on each backend before
  claiming support. Portable API choice alone does not establish portability.

## GPU architecture

```text
experiment commands
    -> fixed simulation ticks
    -> spatial index
    -> local interactions / development
    -> resource exchange / environmental fields
    -> births, deaths, population updates
    -> rendering + asynchronous metrics + periodic checkpoints
```

Keep particle state on the GPU between simulation and rendering. The CPU handles
commands, interface, file operations, and occasional asynchronous downloads.

- Use a uniform spatial grid, with no fixed per-cell occupancy limit. Start with
  linked lists; benchmark a count/scan/scatter representation later. Dense clusters
  remain a worst case, so measure neighbour counts and density distributions.
- Use separate input/output particle buffers and explicit pass boundaries between
  dependent dispatches. Do not rely on dispatch order as a memory barrier.
- Preserve stable IDs independently of spatial order. Derive stochastic updates
  from seed, identity, and tick rather than GPU invocation order.
- Resolve competing resource requests and birth allocation explicitly; never
  permit data races to manufacture mass or energy.
- Fixed simulation ticks are independent of display rate. Bound interactive
  catch-up work and report simulation time rather than implying wall-clock speed.
- Save state, random generator state, model version, and parameters. Exact
  floating-point replay across different GPUs is not assumed.
- Keep the simulation usable without a window for batch experiments and tests.
- Maintain a small all-pairs CPU reference for correctness checks, including
  periodic boundaries, crowded cells, odd workgroup sizes, and numerical bounds.

Start benchmarking at 32,768 particles; sweep particle count, density, neighbour
radius, field resolution, and model complexity. Larger populations and 60 Hz
presentation are targets to measure, not unqualified performance claims.

## Visual experience

Two views share the same underlying state:

1. **Microscope:** smooth reconstructed surfaces, translucent membranes, subtle
   lighting, restrained glow, trails, and smooth camera movement.
2. **Analysis:** particles, bonds, chemical gradients, cell roles, resource flows,
   and ancestry, with colour choices that expose what is actually measured.

Support pause, single tick, speed control, deterministic reseeding, presets, zoom,
pan, organism follow/inspection, specimen library, checkpoint forks, history,
diversity browsing, and image/video export. Organism tools follow the introduction
of explicit organism identity; particle species are not automatically lineages.

## Milestones and acceptance

### 1. Instrumented particle world (first implementation)

- Native SDL3 GPU application, compute simulation, GPU rendering.
- Spatially indexed short-range particle interactions on a periodic 2D world.
- Several reproducible presets; controls for pause, step, speed, reset, camera,
  and microscope/particle/density views.
- Organic density reconstruction, informative overlay, offscreen screenshot.
- CPU reference tests and headless GPU validation with finite-state and boundary
  checks. Compare the GPU step against the reference on adversarial small cases.
- Document build/run commands, model equations, tested platforms, and limitations.
- This is a particle organisation baseline, not yet genetic evolution.

### 2. Resources and heredity

- Nutrient fields, bounded uptake, maintenance costs, death/recycling.
- Explicit organism identity, bounded genomes, resource-funded reproduction,
  mutation, ancestry, and population metrics.
- Conservation and transaction tests; evaluate heritable advantage over repeated
  trials and explain which mutation caused it.

### 3. Development and discovery

- Local regulation, differentiation, adhesion/bonds, growth and repair.
- Batch arenas, genetic algorithm controls, MAP-Elites, specimen library.
- Behavioural diversity metrics, held-out evaluations, checkpoints and forks.

### 4. Polish and scale

- Rich analysis tools, recording/export, parameter sweep dashboards.
- Profile neighbour queries, memory traffic, high density, and render overdraw.
- Validate and package Windows/Linux/macOS builds with backend-specific shaders.

## First scientific success criterion

A lineage develops a heritable advantage that persists across repeated trials,
and we can identify which inherited change caused it.
