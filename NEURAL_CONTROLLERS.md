# Recurrent controllers, evolutionary search and a quieter habitat palette (0.9)

This document records the 0.9 controller milestone. Version 0.10 adds
[developmental life cycles](DEVELOPMENTAL_LIFE_CYCLES.md) and extends particle
state to 320 bytes and simulation uniforms to 304 bytes.

Version 0.11 further changes default Tissue regulation and adds selection for
multicellular offspring; see [LOCAL_CONTROL_AND_SELECTION.md](LOCAL_CONTROL_AND_SELECTION.md).
The original navigation arena keeps its published parameters.

Tissue now supports shared recurrent neural programs. The included forager was
selected by a genetic search running the actual GPU simulation. The existing
Tissue controller remains the default comparison; **U** enables/disables neural
control in the same world. This milestone demonstrates evolved navigation in a
controlled task. It does not establish evolved anatomy, whole-organism
reproduction or open-ended ecological evolution.

## Try it

```sh
./build/bin/artlife --neural
./build/bin/artlife --neural --particles 1024 --seed 17
./build/bin/artlife --controller docs/controllers/forager.aln
./build/bin/artlife --evolve build/foragers --generations 16 --population 24 --seed 42
./build/bin/artlife --controller build/foragers-best.aln
./build/bin/artlife --self-test-neural
```

**7** selects Tissue. **U** / Neural toggles its neural program without reseeding;
**B** controls elastic shape memory separately. **R** reseeds with the current
settings. The information guide and mouseover card include neural status,
program index, recurrent-state magnitude and paid controller cost.

`--neural` selects Tissue and enables its compiled-in forager. `--controller FILE`
loads and enables a program and also selects Tissue; repeat it to populate a
shared library of up to 16 programs. Initial Tissue cohorts receive successive
program indices, which daughters retain. No model files are required to use the
compiled-in program.

Controls for experiments:

- `--no-neural`: start with the previous local regulator and food steering.
- `--blind-controller`: remove plant concentration and directional food inputs.
- `--no-neural-memory`: zero recurrent inputs/state while keeping the controller.
- `--no-controller-actuation`: suppress the controller's actuator requests.

U preserves developed chemical/physical state and recurrent values; switching
off does not rewind a trajectory. Use R for a fresh comparison. The learned
weights remain fixed during interactive life. Recurrent state changes are not
weight learning.

## Local controller

Each program has **360 float weights**, with 12 local inputs and four recurrent
values, 12 hidden units and 12 outputs. Hidden/output activation is softsign,
`x / (1 + abs(x))`. All program weights must be finite and lie in [-4,4].

The inputs are reserve, local plant fraction, forward/lateral food gradients in
the cell's own frame, boundary exposure, connection degree, strain, activator,
inhibitor, reserve flux, neighbour alignment and biomass. There is no absolute
world position, target location, global body centre or fitness signal in the
controller inputs. The local-frame transformation is checked under rotation.

Eight outputs request:

| Request | Bound/effect |
| --- | --- |
| Steering | Up to +/-3 radians per simulated second |
| Propulsion | 0–1.5 multiplier on existing motility |
| Contraction | 0–1 requested stress target |
| Growth direction | Up to +/-60 degrees relative to the local growth rule |
| Growth rate | 0–1 multiplier on already-funded, food-gated growth |
| Feeding/movement | Competing targets, normalized with structural support |
| Signal | Bounded contribution to activator when signalling is enabled |

The remaining four outputs propose recurrent state. A proposed update mixes
75% old state and 25% output, then commits only the paid fraction. The program
runs every six physics ticks: **20 Hz**, alongside 120 Hz mechanics. Cached
actuator requests remain bounded between updates.

Neural control replaces direct food-gradient steering and the old effort target
while enabled. Neighbour alignment, physical forces and optional cyclic pursuit
remain separate. Motor and contraction requests enter the same work bill as
their applied actions. A controller additionally requests 0.002 reserve units
per cell per simulated second; paid activity gates actuation and memory changes.
It cannot create resources or approve its own work budget. Passive elasticity
and existing inertia still behave as before.

```mermaid
flowchart LR
  S[Local sensing] --> N[Shared neural program]
  M[Four state values per cell] --> N
  N --> R[Bounded requests and proposed state]
  R --> E[Reserve and work budget]
  E --> A[Paid actuation]
  E --> M
  A --> P[Physical simulation]
  P --> S
```

Somatic division copies the program index and developed memory, and gives the
daughter a fresh update clock. The controller library is immutable during an
interactive run. Existing mechanical/regulatory gene mutations continue; the
sidebar's genotype/mutation counters describe those genes, not neural-weight
evolution. Neural weights evolve in the separate laboratory.

## Evolution laboratory

`--evolve PREFIX` runs a population of programs against a fixed three-cell
connected body. Each evaluation uses two 12-second navigation episodes, starting
at different headings near a finite food patch. Basal food steering, social
pursuit, growth, signalling and role changes are disabled in this task. The
network must steer and propel the body using its local food inputs.

Fitness is final minus initial reserves plus a small approach term:

```text
fitness = final_reserves - initial_reserves + 0.01 * (initial_distance - final_distance)
```

Food uptake and expenditure are measured independently from the resource ledger.
Selection retains elites; offspring receive bounded weight mutations and
occasional averaged crossover with archived programs. A 4 by 4 archive retains
the best observed program in bins of motor output and heading change. It
preserves different navigation solutions, not ecological species.

For this initial navigation experiment, contraction, growth, role and signalling
output heads remain neutral. Steering, motor, recurrent heads and hidden weights
can evolve. The other actuators are implemented and checked against the CPU
model, but have not been selected for useful anatomy in this task.

Output files are `PREFIX-best.aln`, `PREFIX-evolution.csv`,
`PREFIX-archive.csv`, selected `PREFIX-cell-N.aln` files and
`PREFIX-validation.csv`. The archive CSV identifies occupied bins. Use selected
checkpoint files with repeated `--controller` arguments to mix programs.

The `.aln` format is versioned plain text with network dimensions followed by
360 round-trip-safe floats. Loading rejects incompatible dimensions, missing or
trailing data and non-finite/out-of-range weights. It introduces no Python or
machine-learning-framework dependency into the app.

## Observed navigation result

The included checkpoint used seed 42, 16 generations and 24 candidates. Best
two-episode training fitness rose from **0.496 to 1.705**, while food uptake rose
from about 1.015 to 1.936 units. Eleven of sixteen archive bins were occupied.
The recorded [training](docs/controllers/forager-evolution.csv),
[archive](docs/controllers/forager-archive.csv) and
[validation](docs/controllers/forager-validation.csv) tables accompany the checkpoint.
Five further trials changed the heading, orientation and food distance:

| Condition | Mean fitness | Mean food intake | Mean expenditure |
| --- | ---: | ---: | ---: |
| Full controller | 1.636 | 1.895 | 0.741 |
| Food sensing removed | -0.796 | 0 | 0.772 |
| Recurrent memory removed | 1.688 | 1.966 | 0.767 |
| Actuation removed | -0.456 | 0 | 0.456 |

This shows a food-sensing advantage on the navigation task. **Memory removal
slightly improved this result**: the task does not demonstrate an adaptive need
for recurrent memory. New temporal tasks and coordination/development objectives
are required before claiming that advantage. These five variants are a limited
validation set, not generalization to arbitrary habitats.

![Evolution trace and navigation ablations](docs/images/neural-evolution.png)

In one normal-habitat diagnostic with 8,192 initial cells and 32,768 slots,
five simulated minutes with the deployed controller retained 5,115 cells, all
four founder families, 4,455 connections and 1,155 branch points. Mean paid
activity was 0.981. This verifies viability over that interval; it is not a
controlled comparison proving higher ecological fitness than the old regulator.

## Rendering and implementation

Plants use a lower-opacity **sage/moss** palette, mineral nutrients a muted
**slate blue**, and remains a warmer, less saturated **umber**. The diagnostic
map retains greater contrast than the plant backdrop. Light-slide staining is
also quieter. Organism colours, contours and consumer-only Density retain their
roles. P still toggles the backdrop while Q always shows the resource map.

Programs are uploaded to a shared GPU table. A separate inference pass proposes
actions/state after resource allocation; the simulation pass charges work and
commits the paid state. CPU and GPU use the same operation order and update
clock. Particle stride is 288 bytes; recurrent state, action cache, program ID,
clock and cost add 64 bytes. Perception/resource cells remain 48 bytes, proposals
are 48 bytes, programs 1,440 bytes and simulation uniforms 288 bytes. Shader
reflection validates bindings, offsets and strides.

The next biological step is funded organism-level propagules with faithful
developmental-program inheritance, followed by tasks where coordination, memory
and body construction provide measurable benefits. More neurons alone would not
establish those properties.

## Validation on native hardware

The optimized RelWithDebInfo build passed all **53 CTest checks** on the NVIDIA
RTX 3060 Ti (driver 615.71.09). The final periodic-distance correction in the
search evaluator also passed the targeted evolution/inference checks. CPU neural,
structural and plant tests passed AddressSanitizer/UndefinedBehaviorSanitizer
with leak detection disabled for the process-tracing environment.

Native interaction exercised U and the Neural button, B and the structural
button, single stepping, environment changes, the retained mouseover preference,
the expanded neural hover card and Info at the minimum 960 by 680 window size.
Rendered-image checks cover muted food visibility in both themes, the plant
backdrop toggle, consumer-only Density and the always-visible resource map.

Native desktop profiles used 600 frames, 1440 by 900, microscope view, mouseover
enabled and 8,192 initial cells. Developed worlds received 36,000 warmup ticks
(five simulated minutes). This separate profile ended with 5,060 neural cells;
small trajectory differences between GPU runs are expected.

| World | Mean frame | Approx. FPS | 95th percentile |
| --- | ---: | ---: | ---: |
| Neural Tissue, initial | 8.41 ms | 119 | 31.77 ms |
| Neural Tissue, developed | 8.33 ms | 120 | 31.94 ms |
| Default Ecosystem, developed (2,565 cells) | 8.38 ms | 119 | 31.51 ms |

These are wall-clock desktop frame times. Command recording, submission and
presentation waits are CPU-side measurements, not GPU execution timestamps.
The roughly 32 ms tail still permits occasional uneven presentation; the mean
frame rate does not establish uniformly smooth frames or performance on other
hardware. The neural kernels add work only when enabled.
