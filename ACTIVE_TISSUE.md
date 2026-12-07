# Active, resource-driven bodies

Protocells/Filaments remain controlled fixed-population environments. The new
default Ecosystem adds growth, turnover and heredity; see
[ECOSYSTEM.md](ECOSYSTEM.md) and [DIFFERENTIATION.md](DIFFERENTIATION.md).
Its current particle stride is 112 bytes; references
to 64-byte particles below describe the earlier active-tissue milestone.

Protocells and Filaments now use local activation/recovery, paid contractile
stress, and nutrient-directed polarity. Membranes, Pursuit, and Symbiosis retain
their original Particle Life rules as comparisons. This is the next development
milestone before growth, turnover, and heredity.

## What to look for

```sh
./build/bin/artlife --preset protocells --particles 2048
./build/bin/artlife --preset filaments --particles 2048
```

Zoom into a body and let it run for at least 30 simulated seconds. Protocells
changes shape as material activates, contracts, recovers, and releases tension.
Filaments retains stronger directional mechanics and can bend and elongate.
Use V to see regulation or energy; hover shows patch tension and body mean
activator/inhibitor as well as the existing energy and motion statistics.

G stops external replenishment. Remaining food and reserves can still fund work;
activity subsides after these are exhausted. G restores the preset's feed rate,
so surviving material can become active again. Food sensing steers patches up
the local nutrient gradient. This establishes a local mechanism, not a claim of
successful organism-level foraging or evolved navigation.

## Local mechanisms

Each patch senses nearby material and a continuous sample of the existing food
grid. There is no body centre, destination, body-wide phase, animation clock,
or ID-dependent force in these rules.

For activation a, slow inhibitor i, exposure e, food concentration n, and paid
work fraction w:

```text
reaction = 10*a*(1-a)*(a-0.5) - 3*(i-0.5) + 0.04 + 0.08*e + 0.08*(n-0.5)
da/dt = diffusion*(short_range_mean_a-a) + w*response*reaction
di/dt = 0.5*diffusion*(long_range_mean_i-i) + w*0.2*response*(a_new-i)
```

Activation is fast and inhibitor recovery is slower. The local circuit can cycle
under steady conditions; neighbour exchange and food availability affect its
phase and timing. All regulatory values are bounded to [0,1]. Fully starved
patches can still exchange signals passively, but cannot fund local reactions.

Contractile stress has its own memory:

```text
target_tension = paid_work * activator
dtension/dt = 2*(target_tension-tension)
pair_scale = 1 - contraction*mean_pair_tension
preferred_force_range = interaction_radius*pair_scale
preferred_core_spacing = 0.22*preferred_force_range
pressure_target = target_density / pair_scale^2
```

Building tension requires paid activity. Existing tension releases gradually
without funding, rather than switching abruptly with each tick's allocation.
This is an abstract active-material model, not an accounting of physical elastic
energy. Contraction adds a term to requested active work alongside motility and
regulation. Pair stress remains symmetric and does not inject net pair momentum;
motility explicitly drives material against the damped environment.

Tension reuses a previously reserved particle word. Particle stride remains
64 bytes, with CPU layout assertions and shader ABI checks.

Food sensing uses bilinear interpolation at food-cell centres, with a matching
continuous gradient and periodic seams. Uptake remains the existing conservative
cell allocation; interpolation does not create or remove food. The gradient
biases the patch's polarity relaxation, and paid activation drives motion along
its polarity. Strong local steering can destroy collective alignment, so the
default steering is deliberately modest, especially for Filaments.

Both active presets use friction 5, diffusion 0.6, and food replenishment 4 units
per cell per simulated second, multiplied by the existing supply map.
Protocells uses contraction 0.38, motility 0.65, and steering 0.5; Filaments uses
0.28, 0.45, and 0.25 respectively. These are selected experiment settings, not
evolved genomes or universal constants.

## Measurements and causal comparisons

```sh
./build/bin/artlife --headless --particles 512 --ticks 14400 --trace active.csv
./build/bin/artlife --headless --particles 512 --ticks 14400 --trace food-cycle.csv --feeding-cycle
./build/bin/artlife --headless --particles 512 --ticks 7200 --trace no-contraction.csv --no-contraction
./build/bin/artlife --headless --particles 512 --ticks 7200 --trace no-steering.csv --no-chemotaxis
./build/bin/artlife --headless --particles 512 --ticks 7200 --trace no-motion.csv --no-motility
./build/bin/artlife --headless --particles 512 --ticks 7200 --trace passive.csv --no-active
```

`--trace` samples each simulated second, including time zero and the final tick.
Columns include speed, activation/recovery, reserves, paid activity, remaining
food, seed translation/deformation speeds, seed radius/aspect, connected-body
count, and largest connected body. `--feeding-cycle` switches replenishment off
for the middle third and restores it for the final third. `--feed-rate 0..10`
overrides the preset rate. File-write failures are reported.

Seed grouping in these diagnostics uses initial IDs in groups of 256, solely to
remove translation and measure changes in the same starting material. Connected
bodies are still classified from current positions. Seed metrics are not lineage
or organism identities; radius/aspect assumes each seeded set remains compact
enough for minimum-image coordinates. Trace sampling downloads state and costs
CPU/GPU synchronization, so use windowed profiling to measure desktop FPS.

`--no-contraction`, `--no-chemotaxis`, and `--no-motility` isolate their respective
mechanisms. `--no-active` switches to the original regulatory equation and removes
all three active mechanisms, while retaining current preset damping, diffusion,
and feeding settings. It is a combined control, not an exact replay of version
0.3. `--no-signals` freezes chemistry; it does not remove stored activation or
disable every mechanical mechanism. `--no-energy` disables the budget and food
sensing, using neutral food concentration and zero food gradient.

The GPU test checks late behaviour across seeds 17, 42, and 91, rather than only
startup pictures: chemical variation, body size variation, deformation beyond
rigid translation, substantial surviving connected bodies, and elongated
Filaments. It also measures the contraction ablation and starvation/recovery.
Long-run trajectories are statistical, not bit-identical across GPU dispatches.

## Native validation results

All 29 checks pass on the NVIDIA RTX 3060 Ti, driver 615.71.09, using native
Vulkan. The four CPU test executables also pass AddressSanitizer and
UndefinedBehaviorSanitizer (leak detection disabled for the tracing environment).
CPU/GPU comparisons now include stress and 32 consecutive simulation ticks.

For 512 patches, seeds 17/42/91, measuring seconds 30–60:

| Measurement across seeds | Protocells | Filaments |
| --- | ---: | ---: |
| Mean paid activity | 0.52–0.56 | 0.55–0.69 |
| Temporal span of mean activator | 0.28–0.31 | 0.39–0.58 |
| Temporal span of seed radius | 0.98–1.28 units | 3.71–4.85 units |
| Mean material deformation speed | 3.65–3.69 units/s | 7.45–8.86 units/s |
| Mean seed aspect ratio | 1.37–1.54 | 2.40–3.77 |

For seed 42, removing contraction reduced Protocells' material deformation speed
from 3.65 to 1.53 units/s. This measures material movement after removing seeded
group translation, not boundary speed alone.

In the 120-second on/off/on feeding experiment, mean paid activity during seconds
65–80 was 0.000 for Protocells and 0.002 for Filaments. During seconds 105–120,
after replenishment resumed, it recovered to 0.474 and 0.523. Corresponding
deformation speeds increased from 0.275 to 3.63 and from 0.614 to 6.68 units/s.
Passive mechanics need not stop when active work stops.

These are controlled model experiments, not a claim of evolution, biological
fidelity, or guaranteed behaviour at every population/density. The food field,
fixed world size, and initial patch grouping all affect the outcomes.

A real desktop-window check exercised hover, theme changes, feeding, preset
changes, reset, resizing, pause, and capture. Separate 1,200-frame native window
runs at 1440 by 900 with the cursor over the canvas measured:

| Preset / count | Mean frame time | Approximate mean FPS | CPU-loop p95 |
| --- | ---: | ---: | ---: |
| Protocells / 8,192 | 8.38 ms | 119 | 32.39 ms |
| Filaments / 8,192 | 8.38 ms | 119 | 32.73 ms |
| Protocells / 131,072 | 9.57 ms | 104 | 29.35 ms |

The long frame-time tail also occurred in separate paused, inspection-disabled,
and active-mechanism-disabled comparisons (about 33 ms p95, about 119–120 FPS
mean). It is not explained by active simulation or inspection alone. Smooth
presentation pacing remains a separate investigation; mean FPS does not prove
uniform delivery. These are initial desktop runs, not long-term throughput
guarantees, and CPU command timings do not measure GPU execution time.

## Next milestone

Material is still fixed except for deliberate wounds. There is no growth,
replacement of lost material, death/recycling, persistent bond graph, impermeable
membrane, inheritance, or reproduction. The next step is resource-funded biomass
growth and local patch division, balanced by starvation turnover and recycling.
That needs its own matter ledger and GPU slot allocation; splitting fixed mass
into more particles alone would only change resolution. Heritable parameters and
reproduction follow once a body can maintain and renew itself.
