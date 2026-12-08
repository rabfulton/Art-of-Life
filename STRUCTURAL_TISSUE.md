# Persistent tissue and directional growth (0.8)

This document records the 0.8 mechanical baseline. Optional recurrent controllers
and the updated 288-byte particle layout are described in
[NEURAL_CONTROLLERS.md](NEURAL_CONTROLLERS.md). Version 0.10 further adds
[funded propagules and developmental ancestry](DEVELOPMENTAL_LIFE_CYCLES.md),
with 320-byte particle state.

Version 0.8 adds stable, breakable cell connections and angular memory.
It is a separate Tissue environment (7), preserving Ecosystem (6) as a reference.
This milestone establishes mechanics and local directional division before the
neural-controller/evolution laboratory. It does not claim evolved body plans.

Implementation:

- Cell IDs identify connections independently of GPU storage order, compaction,
  division, deaths and wounds. A GPU hash index resolves live cells each tick.
- Up to eight reciprocal connections per cell store rest length and material
  angle. Spring forces and relative-angle elasticity preserve local anatomy while
  allowing whole bodies to translate and rotate.
- Local division attaches a daughter to its parent, conserves biomass and pair
  centre of mass, and pays the existing reserve/reproduction costs. Local degree
  and inherited shape affect growth direction. Cells do not acquire global body
  coordinates or a target silhouette.
- Stretch breaks connections; missing/dead cells leave no permanent tethers.
  Existing strain can relax passively; active contraction remains energy gated.
- Reference experiments cover force/torque balance, rotation/translation, sparse
  stable IDs and particle permutations, elastic memory, broken connections,
  division, resource accounting and GPU/CPU agreement.
- Validate native NVIDIA desktop rendering, input and a developed world, with
  hover enabled, before publishing a tested checkpoint to main.

The initial Tissue inocula use a procedural branching construction to expose the
mechanics. These are constructed founders, not evolutionary discoveries. Neural
local update rules, faithful organism-level reproduction and a diverse archive
of evolved developmental programs follow this substrate.

Constructed Tissue founders after ten simulated seconds (seed 17, 1,024 cells;
native Microscope rendering with the plant backdrop hidden):

![Branching and filament-like constructed Tissue founders](docs/images/tissue-branches.png)

## Explore

```sh
./build/bin/artlife --preset tissue
./build/bin/artlife --preset tissue --particles 512 --zoom 2
./build/bin/artlife --preset tissue --no-bonds
./build/bin/artlife --preset tissue --plant-refuge 0
./build/bin/artlife --self-test-structure --capture build/structure-growth
```

Key **7** or the Tissue button selects the environment. **B** / Memory toggles
spring and angular forces together, without resetting cells or their velocities.
**R** reseeds with the current settings. Selecting an environment restores its
configured settings. **D** wounds at the cursor, **H** controls mouseover work,
**I** opens the guide, and the existing display/food/time/camera controls apply.
Hover reports live degree, strain and sampled edible material. Connected-body
statistics use the persistent graph in Tissue; other environments retain their
physical contact definition. Graph edges need not lie inside the hover radius.

## Structural mechanics

Each reciprocal edge stores a stable target ID, length `L` and material angle
`alpha`. Eight slots are available per cell. The current growth rule stops
adding daughters at degree three. Existing edges retain their values when
particles are reordered, divided or compacted.

With active contraction disabled, the elastic energy is

```text
E_length = sum_edges 0.5 * k_length * (distance - L)^2
E_angle  = sum_centres sum_neighbor_pairs 0.5 * k_angle * wrap(theta - theta_rest)^2
theta_rest = alpha_b - alpha_a
```

Forces are the negative gradient. Each cell gathers contributions both as a
hinge centre and as an endpoint of neighboring hinges. Relative angles make this
independent of world orientation. No fixed world-space shape anchor is used.
The material frame is estimated from existing connections so new daughter edges
use the current orientation. Force/torque balance applies to this passive elastic
term; the complete model still contains active propulsion and nonreciprocal
social forces. The existing force multiplier, damping and velocity limit apply.

Tissue uses spring stiffness 2.5, angular stiffness 8 and a stretch limit of 2.6
times rest length. Active contraction changes the instantaneous target length,
with the existing energy-gated stress dynamics. Missing cells, nonreciprocal
edges, degenerate coincidence and excessive stretch remove a connection.
There is currently no automatic reconnection or wound healing.

Division uses the local material frame and existing connection directions:
tips extend away from their parent, with an inherited curvature bias; degree-two
cells grow towards an open angular sector. Daughters attach five world units
apart. Equal/opposite displacement preserves their pair's centre of mass;
splitting preserves biomass and deducts the existing 0.04 reserve cost.
New links are reciprocal. A newborn starts with its parent connection rather
than duplicating all the parent's neighbors.

This makes branching trees possible. Closed meshes, sealed membranes and
organism-level reproduction need further topology operations. Mutations still
occur during local cell division; they are not yet mutations of a faithfully
reproducing whole-body program.

## Food feedback and rootstock

Branching cultures graze much more of the habitat than compact colonies.
Unrestrained expansion exhausted almost all plants and the default culture died.
Tissue therefore retains 0.65 reserve units before growth, uses maintenance /
motion / signalling rates of 0.012 / 0.003 / 0.002, and a starvation delay of
35 simulated seconds. Plant multiplication and spread remain 0.08 / 0.02.

Consumer growth is multiplied by `smoothstep(0.10, 0.35, sampled_plant_fraction)`.
It slows when nearby plants decline, rather than converting every available
reserve into more hungry tissue. It remains bounded by the existing biomass,
growth-rate, paid-work and reserve limits.

Tissue also protects up to **0.4 existing plant units per resource cell**, out of
a capacity of eight. Grazing can take only `max(0, plants - refuge)`. This is
inedible rootstock within the same plant store, not a replenishment floor:
cells with fewer plants are never filled to 0.4, empty plants do not spontaneously
respawn, and growth still consumes minerals. Plants, including roots, are fully
included in the nutrient ledger. `--plant-refuge 0` disables this protection.
Ecosystem's default remains zero; its existing growth/energy settings are retained.

## GPU and inspection

The existing clear/index passes also build an open-addressed stable-ID table for
Tissue. Table size is the next power of two at least twice allocated capacity;
each entry is two 32-bit integers. Probes are bounded, and table memory depends
on allocated capacity rather than the largest historical ID. No CPU topology
download is needed to step or render the simulation.

Particle stride is now 224 bytes (112 existing bytes plus connection data),
perception/resource cells remain 48 bytes, and simulation uniforms are 272 bytes.
At 32,768 slots, the ID table occupies 524,288 bytes. Other presets bypass the
structural calculations. Shader reflection checks the new resource bindings,
uniform offsets and element strides.

The state CSV adds each edge ID, rest length, material angle, frame and measured
strain. Trace CSV adds live graph edge count, branch points and mean strain.
Hover classifies structural components on the existing asynchronous CPU worker.

## Evidence and limits

CPU tests compare force against a numerical derivative of elastic energy and
check net force/torque, rotation/periodic translation, storage permutations,
missing cells and stretch fractures. In a disturbed chain, residual elastic
shape energy after five seconds was about 0.000074 with angular memory versus
2.73 with angular forces disabled. This is a controlled mechanical comparison,
not a fitness measurement.

Native GPU tests cover sparse stable IDs, intentionally colliding hash keys,
reordered buffers, periodic seams, fractures and deaths, directional division,
protected grazing, local growth restraint and food-rich growth. A capacity stress
test retains all 97 parents and creates 50 daughters in 147 slots while conserving
biomass and deducting exactly their reproduction reserve cost.

The default 8,192-cell culture with the combined food controls retained 4,359
cells, all four founder families, 3,470 edges and 658 branch points after five
simulated minutes in a diagnostic run. Mean paid activity was 0.998. Births rose
from 650 at 200 seconds to 2,591 at 300 seconds. This demonstrates continued
local activity and growth over that interval, not indefinite coexistence or
evolved anatomical advantage. GPU scheduling changes numerical trajectories.

The tests also exercise three founder placements through growth, mortality and
compaction, and check a closed Tissue nutrient budget. A neural controller still
needs to demonstrate an advantage against controlled sensor/memory/actuator
ablations and in unfamiliar habitats before claiming adaptive behaviour.


The final food-rich controlled experiment grew a three-cell seed into 18 cells
with total biomass 30.0 and six branch points over 30 simulated seconds. Basal
propulsion, social pursuit and operating costs were disabled, and plants started
at capacity. This demonstrates local growth and structural inheritance, not an
advantage in the normal habitat. The fixed-camera native sequence runs at about
seven times simulated speed:

![Local growth from a small structural seed](docs/images/structural-growth.gif)

The maximum component error in the ten short GPU/CPU structural reference scenes
was about 0.000012. All 48 CTest checks passed on the RTX 3060 Ti. AddressSanitizer
and UndefinedBehaviorSanitizer passed the structural, plant and social CPU tests
with leak detection disabled under sandbox tracing.

Native input checks cover keyboard/button selection of Tissue, B, single steps,
retained hover preference and the structural inspection card/information guide at
960 by 680. At 1440 by 900, RelWithDebInfo, 600-frame Microscope runs with mouseover
enabled and the pointer in the canvas gave:

| Scene | Population at preparation | Mean FPS | CPU-loop p95 |
| --- | ---: | ---: | ---: |
| Initial Tissue | 8,192 | 119.9 | 31.91 ms |
| Tissue after five simulated minutes | 4,331 | 119.8 | 32.11 ms |
| Ecosystem after five simulated minutes | 2,188 | 119.1 | 31.40 ms |

Both developed runs used `--warmup 36000`, initially 8,192 cells and 32,768 slots.
They contained living populations; empty-world timings from an early failed
balance were discarded. These are CPU wall/presentation timings, not GPU
timestamps. Mean FPS does not establish uniform frame pacing. No other project
GPU jobs ran during profiling, and the earlier Ecosystem remains available as a
comparison.

## Next: the controller laboratory

The structural milestone supplies actuators and anatomy that local controllers
can affect. The next implementation should introduce a shared small recurrent
network per inherited program, cell-local memory and bounded outputs for steering,
contraction, signals and directional growth. Weights should live in a shared GPU
program table rather than being copied into every cell.

Program inheritance should then pass through funded buds/propagules. Ordinary
somatic division should copy a program faithfully; offspring mutations should
change the inherited program. The present per-cell mutation rule is a baseline
for this transition, not a substitute for it.

Search should preserve different successful structures and behaviours in an
archive, evaluate acquisition/reproduction across different habitats and reserve
unseen layouts for validation. Compare evolved controllers against memory,
sensing and actuation ablations. Complexity, colourful morphology and a high
mutation count alone are insufficient evidence of adaptive development.
