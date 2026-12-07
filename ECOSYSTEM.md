# Ecosystem: growth, heredity and interacting material bodies

Version 0.4 adds an **Ecosystem** environment, selected by default or with key 6.
Version 0.5 extends it with heritable effort regulation and conservative local
energy sharing; see [DIFFERENTIATION.md](DIFFERENTIATION.md). The lifecycle below
still applies; historical ecological measurements predate this extension.
Version 0.6 adds growing plants, mineral-limited regrowth, wider food sensing and
biomass-scaled contact size; see [PLANTS_AND_FORAGING.md](PLANTS_AND_FORAGING.md).
Version 0.7 slows plant recovery and adds energy-funded collective chasing; see
[PURSUIT_AND_REGROWTH.md](PURSUIT_AND_REGROWTH.md). The current growth reserve is
0.35 and maximum growth rate 0.12/s; the equations and default measurements below
describe the earlier 0.4 lifecycle checkpoint.
The earlier five environments remain available for comparison. Ecosystem adds
food-funded biomass growth, local patch reproduction, starvation, recycling,
inherited traits, mutation, and differential survival/reproduction in a shared
world. Bodies assemble and change through local material interactions.

## Explore

```sh
./build/bin/artlife
./build/bin/artlife --preset ecosystem --particles 2048
./build/bin/artlife --preset ecosystem --uniform-founders
```

Allow at least 30–180 simulated seconds. `]` speeds up time, scroll zooms, hover
inspects a patch/body, and I opens the environment guide. Q selects **Nutrients**:
green shows available food, amber shows decomposing remains, and coloured material
shows the living population. V cycles all seven display modes; L selects Roles.
G stops/restores
external food input; food already present and recycled material remain available.
If every patch dies, feeding alone does not reseed the world. R starts again.

The sidebar shows living members of each founder family and cumulative births,
deaths and mutations. Population counters download asynchronously in a 64-byte
snapshot twice per wall second. The simulation and rendering stay on the GPU.
Hover additionally shows biomass, generation, parent ID and four normalized traits:
shape, movement, metabolism and adhesion. Body statistics describe current spatial
connectivity, not a permanent organism identity.

## Founders, genes and interactions

The default inoculum contains four designed founder profiles: compact adhesive
material, elongated material, faster moving material, and slower adhesive material
with directional mechanics. Inocula now have randomized positions, sizes, outlines
and chemical phases, repeatable by seed; see
[APPEARANCE_AND_SEEDING.md](APPEARANCE_AND_SEEDING.md). Founder totals are balanced
to within one patch. Colours identify founder ancestry and
stay with descendants; colour alone does not identify a new species or genotype.

Each patch carries four 8-bit genes, packed into one word:

| Gene | Local effect |
| --- | --- |
| Elongation | Biases pair forces and boundary polarity toward directional material |
| Movement | Sets active propulsion and its requested energy cost |
| Metabolism | Trades higher food uptake against higher maintenance |
| Adhesion | Changes cohesion; genetic distance also changes compatibility |

Genetically similar material can cohere, while sufficiently different material
has weaker adhesion or repels at longer range. Neighbouring patches still exchange
regulatory signals and share the same finite food supply. Competition therefore
includes direct mechanical contact and depletion of locally shared resources.
There are no scripted chase targets, body centres, silhouette templates, global
fitness scores, or automatic respawns.

The mixed founders deliberately provide initial variety. `--uniform-founders`
instead gives all initial patches the same DNA, retaining four ancestry labels.
Those labels gate cooperative energy sharing at physical contacts. Since version
0.7 they also determine cyclic chasing preferences. The control separates new
inherited variation from initial genetic diversity; it retains both interaction
rules. Use `--no-pursuit` to disable chasing separately.
The four mechanical genes now accompany four regulatory genes. This is a bounded
evolutionary substrate, not demonstrated open-ended
evolution or autonomous invention of complex organs.

## Resource-funded growth and reproduction

Food is an abstract combined nutrient/energy currency. One unit of biomass costs
one stored resource unit. After maintenance and work have been paid, growth is:

```text
growth = min(2 - biomass, growth_rate * dt * paid_activity, max(0, energy - 0.3))
biomass += growth
energy -= growth
```

The default growth rate is 0.075 units per simulated second. Biomass affects
material density, pair interactions, maintenance, uptake surface and rendered size.
Growing existing biomass before creating a patch matters: adding particles by
splitting fixed mass alone would only change resolution.

A patch can reproduce when biomass is at least 1.8 and reserve is at least 0.18.
When a slot is available it pays 0.04 reserve, then the retained parent and a new
daughter share biomass and remaining reserves equally. They separate along the
local director, preserving the pair's mean position, including periodic seams.
There is no new material or energy gift at birth.

This is local patch budding/division. The retained parent keeps its identity and
ancestry depth; the new daughter records parent ID and generation + 1. Colony
growth, separation and fragmentation follow mechanics. It is not an explicit
whole-organism replication programme.

A daughter normally inherits both exact genomes and the developed effort state.
With probability 0.12, one of the eight gene bytes
changes by +12 or -12 byte units, clamped to 0–255. Mutation never changes the
parent or founder label. Birth randomness uses integer hashing of birth identity,
genome and simulation tick; atomic scheduling means runs are statistically
repeatable rather than bit-identical.

## Starvation and recycling

Low reserve below 0.015 combined with paid activity below 0.2 accumulates starvation
time. Funded material reduces that time twice as fast as it accumulates. After
one starved second, biomass decays at 0.015 units per second. A patch dies after
20 starved seconds or below biomass 0.25. Particles shrink as their biomass falls.

By default, 80% of decayed biomass and the dying patch's remaining biomass/reserve
returns locally as detritus. Bulk mortality deposits are rounded down at 1/4096
unit resolution. Small per-tick decay uses a separate 1/16777216 accumulator, so
gradual recycling does not vanish below the bulk quantum. Both worst-case sums
fit separate 32-bit atomics at the supported population/decay limits. Detritus
remains in a separate pool, avoiding loss when food is already full.
It mineralizes back to food at up to 0.8 units per cell per second and respects
the food cell's capacity of 2. External supply then fills remaining space, at
default rate 2 times the existing spatial supply map.

Maintenance, active work, the birth charge, unrecovered remains and fixed-point
rounding are explicit resource sinks. External supply is an explicit source;
the field records actual injected input after capacity limits. Biomass + stored
reserves + food + detritus is measured in nutrient equivalents, not physical
mass/thermodynamic energy. No complete biochemical chemistry is claimed.

## GPU allocation and diagnostics

Each tick runs the existing food, spatial indexing, perception and simulation
passes, then four lifecycle passes:

1. Clear the destination slots and temporary population counters.
2. Classify living/dead material and accumulate recycling with integer atomics.
3. Compact all surviving parents into a reserved prefix, then put daughters in
   the remaining suffix. Births cannot displace surviving parents.
4. Publish living counts and cumulative birth/death/mutation counters.

The slot allocation defaults to four times the initial population, at least 1,024
and at most 262,144. `--capacity N` overrides it. At capacity, births wait without
charging or losing material. Dead slots do not participate in sensing, forces,
food requests or rendering. All tick work remains on the GPU; dispatch currently
covers the allocated slots, with immediate exits for inactive ones.

Particles now occupy 112 bytes, including biomass, starvation, parent, generation,
effort allocation, net energy exchange and the regulatory genome. Perception is
48 bytes, including local contact conductance.
Resource cells occupy 48 bytes, including minerals, plants, detritus, pending
recycling and production/grazing/input totals.
CPU layout assertions, SPIR-V validation and descriptor/stride tests cover these
layouts. Population counters have their own small asynchronous readback, separate
from the optional particle/body inspection worker. Reset and wounds invalidate
old readbacks. Wounding preserves food and cumulative history while explicitly
removing the excised material from the world.

## Experiments

```sh
./build/bin/artlife --headless --particles 2048 --ticks 36000 --trace ecosystem.csv --dump-state descendants.csv
./build/bin/artlife --headless --particles 2048 --ticks 12000 --uniform-founders --trace common-ancestor.csv
./build/bin/artlife --headless --particles 2048 --ticks 12000 --uniform-founders --no-mutations --trace fixed-dna.csv
./build/bin/artlife --headless --particles 2048 --ticks 12000 --no-growth --trace no-growth.csv
./build/bin/artlife --headless --particles 2048 --ticks 12000 --no-feeding --trace closed.csv
./build/bin/artlife --headless --particles 2048 --ticks 12000 --no-recycling --trace no-recycling.csv
```

`--growth-rate 0..0.5`, `--mutation-rate 0..1`, and `--feed-rate 0..10` allow
controlled sweeps. The older `--no-energy` control is incompatible with Ecosystem,
whose lifecycle requires an energy budget; it remains available in older presets.

Trace CSV includes population, total biomass, cumulative births/deaths/mutations,
living genotype count, maximum ancestry depth, detritus, actual external input,
founder counts, and nearby pairs from different founder families. A contact means
minimum-image distance below the interaction radius; it is not automatically
predation, cooperation or organism-level mating. Seed geometry columns are zero
in Ecosystem because seed groups no longer describe descendants. Closed-budget
tests include pending recycling, and no-growth/no-mutation controls test causality.

For a developed desktop performance measurement:

```sh
./build/bin/artlife --warmup 36000 --profile --frames 1200
```

The warmup prepares 300 simulated seconds on the native GPU before measuring
windowed frames. It can take tens of seconds; ordinary launches start immediately.
R resets to the original inoculum. Headless throughput does not establish desktop
FPS; inspect the selected physical GPU and frame-time distribution.

## Remaining boundaries

There is no explicit predation, impermeable membrane, persistent bond network,
extracellular signal transport, full birth-history browser, checkpoint/resume,
or whole-organism genome/replication transaction. Geometry-defined bodies can
merge or split and can include several families. New genotypes do not by
themselves demonstrate improved adaptation or new biological species. Longer
held-out comparisons and richer material/regulatory genes remain useful research
directions after this measurable ecological foundation.

## Validation and observed behaviour

The native NVIDIA RTX 3060 Ti / 615.71.09 driver passes the lifecycle, render and
shader checks. The suite has 37 checks, including CPU/GPU resource-ledger cases,
simultaneous capacity-limited births, concurrent recycling, odd slot counts,
extinction, reset/readback generations, multi-seed ecological runs and mutation
controls. All five CPU test executables also pass AddressSanitizer and
UndefinedBehaviorSanitizer, with leak detection disabled for the tracing environment.

For three 200-second runs starting with 2,048 patches and an 8,192-slot limit:

These historical examples use the earlier inoculum layout. New randomized
initial conditions change the trajectories; the same budget and coexistence
checks are rerun for the current seeding.

| Seed | Living patches | Births / deaths | Living genotypes | Max generation | Peak cross-family contacts |
| --- | ---: | ---: | ---: | ---: | ---: |
| 17 | 2,908 | 2,078 / 1,218 | 49 | 6 | 656 |
| 42 | 3,255 | 2,386 / 1,179 | 54 | 5 | 547 |
| 91 | 2,901 | 1,741 / 888 | 50 | 7 | 1,504 |

All four founder families remained in each run, and births and deaths continued
during the final minute. Contacts are transient: they need not be nonzero in
every snapshot. None of these final populations was pinned to the slot limit.

The common-ancestor test started with one genotype. After 100 seconds it had
14 living genotypes and 1,150 births. With mutations disabled it still reproduced
(1,291 births), but retained exactly one genotype. Repeated runs vary
because GPU neighbour summation/atomic scheduling is not bit-identical. These
measurements demonstrate inherited novelty, not an adaptive advantage by themselves.

The no-feeding control checks that total food + detritus + reserve + biomass
never increases between samples. Resource starvation substantially reduces
reproduction without adding replacement life automatically.

A real desktop run exercised the minimum-size guide, feeding, hover ancestry,
nutrient/light views, reset, time speed and pause. A GPU-screenshot timelapse shows
the inoculum developing into differently shaped, moving and contacting colonies.
The recorded frames include the simulation clock and population counters.

At 1440 by 900, the initial 8,192-patch desktop run averaged about 119 FPS.
After `--warmup 36000`, a world with 7,042 living patches averaged 8.39 ms/frame
(about 119 FPS) across 600 frames with hover enabled. The CPU-loop p95 was
31.43 ms: mean FPS does not establish uniform presentation pacing. CPU frame
timings are not GPU timestamp measurements.

Warmup/headless simulation submissions now use a bounded window of 16 outstanding
fences. This fixes driver host-memory exhaustion from queuing thousands of
uncompleted command buffers, without adding per-tick particle downloads. The
60,000-tick no-readback regression and developed-world warmup both pass natively.
