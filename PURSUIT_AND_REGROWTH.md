# Ecological chasing and slower food recovery

Version 0.7 responds to overly fast food regeneration and brings some of the
original Pursuit preset's nonreciprocal movement into the living Ecosystem.
This records the 0.7 checkpoint; [STRUCTURAL_TISSUE.md](STRUCTURAL_TISSUE.md)
describes the 0.8 structural extension and current state layout.

## Food recovery

Default plant multiplication falls from 0.8 to **0.08 per simulated second**.
The spreading coefficient falls from 0.12 to **0.02**. Plants still consume
minerals, recover from surviving material and respect their carrying capacity;
neither the initial plant stocks nor the resource budget has been inflated.

At average habitat fertility with adequate minerals, ideal logistic recovery from
10% to 90% capacity takes approximately 96 simulated seconds instead of 10.
Spreading is six times weaker, so depleted areas also receive neighboring biomass
more slowly. The CPU control experiment starts a cell at 0.8 plant units and
compares the new rate against 0.8 over five seconds with finite stored minerals.

## Collective pursuit

Each founder family is attracted toward the next family in a cycle and evades
the previous family. This is an explicit experimental interaction rule inspired
by Pursuit, rather than evolved prey recognition. Mechanical cohesion, local
regulation, growth and nutrient sensing retain their separate roles.

Patches sense foreign material within 64 world units using a 16-unit social grid.
Each grid cell holds four family records with quantized biomass and position
moments. Integer accumulation is independent of insertion order. The existing
grid clear/index passes also clear and populate this grid; there are no extra
simulation dispatches for social aggregation.

Perception samples nearby family centroids. Weighted direction vectors use the
kernel `(1-distance/64)^2`, with preference +1 for the next family and -0.8 for
the previous family. Dividing by `4 + total_foreign_weight` bounds the response
and avoids enormous forces near large bodies. The signal acts on patches; it
does not require global organism centers or scripted paths.

Pursuit strength defaults to 1.8. The existing inherited movement trait and local
movement investment scale its force. Requested work includes the magnitude of
the commanded pursuit force, and paid activity gates the applied force. Empty
reserves cannot fund chasing. The original short-range tissue cohesion is not
replaced by the cyclic rule.

Ecosystem basal motility rises from 1.0 to 1.6, damping falls from 4.5 to 3.2 and
the speed limit rises from 35 to 45 world units per second. These settings keep
the tissue more mobile between encounters while preserving bounded velocities.
Maintenance falls from 0.045 to 0.025, chemical-work cost from 0.018 to 0.006,
and motion-work cost from 0.018 to 0.008. Growth retains 0.35 reserve units instead
of 0.10. These changes leave more fuel for foraging after a local clearing forms;
growth, work and maintenance still compete for the same finite reserve.
The original Pursuit preset remains available unchanged with key 2.

**C**, or the **Chasing** button, toggles social pursuit without reseeding or
changing the food field. The effect on motion follows the simulation's inertia;
turning chasing off does not instantly erase existing velocity.
R reseeds with the current chasing setting. Selecting an environment restores
its configured parameters; key 6 restores Ecosystem's configured pursuit strength.

```sh
./build/bin/artlife
./build/bin/artlife --pursuit 2.5
./build/bin/artlife --no-pursuit
./build/bin/artlife --plant-growth 0.04 --plant-spread 0.01
./build/bin/artlife --self-test-social --capture build/pursuit-demo
```

`--no-active` and `--no-motility` disable pursuit as well as basal propulsion.
Chasing has no digestion or resource-transfer effect on living opponents.

## Validation

The controlled two-body GPU experiment disables basal propulsion and food
steering. Over eight simulated seconds, pursuing and evading bodies move about
39.1 and 31.3 world units farther in the chase direction than matched bodies with
pursuit disabled. Both bodies stay connected. The extra movement consumes about
12.27 reserve units across the 64 patches. This is a controlled favorable-energy
experiment, not a typical-world speed or fitness claim.

The native frame sequence below shows those eight seconds at approximately four
times real speed, with a fixed camera and magnification:

![Connected bodies chasing and evading on the native GPU](docs/images/collective-pursuit.gif)

Short CPU/GPU comparisons cover periodic sensing, mixed dense bins, 32 ticks of
pursuit and energy starvation. Maximum observed component error was 0.000153.
CPU checks cover the disabled-pursuit control, same-family exclusion, finite range,
energy payment, spatial/all-pairs agreement, slow plant recovery and worst-case
integer-bin capacity. AddressSanitizer and UndefinedBehaviorSanitizer pass the
plant and social property tests with leak detection disabled under sandbox tracing.

Native 200-second Ecosystem runs with 2,048 initial patches and 8,192 slots:

| Seed | Living patches | Births / deaths | Living genotypes | Max generation |
| --- | ---: | ---: | ---: | ---: |
| 17 | 2,620 | 5,485 / 4,913 | 119 | 11 |
| 42 | 2,447 | 5,357 / 4,958 | 97 | 13 |
| 91 | 2,572 | 5,729 / 5,205 | 135 | 11 |

All four ancestry labels remain in each run, with births and deaths continuing
after 140 seconds. Family three accounts for 85–92% of living patches: these
observations do not establish balanced or indefinite coexistence. Peak local
cross-family contact counts are 3,576–5,180. Late within-body effort variation is
0.144–0.149, and exposed tissue retains greater feeding investment than cores.
Mutation, growth, differentiation and sharing ablations, ancestry checks and the
closed nutrient budget are covered by the ecological regression suite.

An earlier integration shader held social-force temporaries across the mechanical
neighbor traversal and reproduced Vulkan device loss / NVIDIA Xid 109 on driver
615.71.09. The calculation now follows that traversal. The driver/compiler cause
has not been established; the measurements here use the revised shader.

All 45 CTest checks pass on the RTX 3060 Ti. Native interaction checks cover C,
the Chasing button, reseed/preset behavior, the information guide, P/H controls
and the 483-pixel inspection card at the minimum 960 by 680 window size.

At 1440 by 900, after `--warmup 36000` (five simulated minutes), 600-frame desktop
runs with mouseover enabled gave:

| View | Population after preparation | Mean FPS | CPU-loop p95 |
| --- | ---: | ---: | ---: |
| Microscope | 2,374 | 118.6 | 32.01 ms |
| Nutrients | 2,353 | 117.9 | 29.83 ms |

Each run started with 8,192 patches and retained 32,768 allocated slots. Mean FPS
does not establish uniform presentation pacing. These are CPU-loop/presentation
measurements, not GPU timestamp timings; no other project GPU tests ran alongside.
The initial 8,192-patch Microscope run averaged 117.6 FPS over 600 frames with
mouseover enabled, with a CPU-loop p95 of 31.47 ms.

The social grid occupies 163,840 bytes. Patch positions are quantized to 1/32 of a
world unit and biomass to 1/16. Even all 262,144 maximum-size patches in one bin
fit the unsigned 32-bit accumulators. Particle/perception/resource strides remain
112/48/48 bytes and simulation uniforms remain 256 bytes.
