# Local control and selection for multicellular offspring (0.11)

## Why Tissue pulsed

The old Tissue preset inherited the activation/recovery oscillator from the
Protocells experiments. Its local activator entered propulsion as a direct
multiplier. Cells began with similar chemical states, used the same reaction
kinetics and exchanged signals. They therefore acted as a synchronized throttle,
even when neural steering was enabled. This was a model artifact, rather than an
intentional display animation or a fixed sinusoidal force.

A native NVIDIA diagnostic sampled 1,024 cells every six physics ticks (20 Hz)
for 50 simulated seconds, with growth disabled. Measurements after the first ten
seconds gave a dominant speed component around **0.15 Hz** (about 6.5 simulated
seconds), plus a weaker component near 0.45 Hz. The reported 0.5 Hz observation
was not reproduced exactly at 1x; display speed, the observed population and
higher harmonics can affect the apparent pulse. Wall-clock frame pacing is a
separate question.

Removing contraction barely changed the oscillation. Removing signaling held
activation steady and removed most of the speed variation. The speed coefficient
of variation (standard deviation / mean) was approximately:

| Case | Speed CV |
| --- | ---: |
| Previous Tissue | 0.653 |
| Previous Tissue with neural control | 0.459 |
| Previous Tissue without contraction | 0.652 |
| Previous Tissue without signaling | 0.061 |
| Revised Tissue | 0.024 |
| Revised Tissue with neural control | 0.043 |

The [sampled curves](docs/experiments/tissue-pulse.csv) include the causal controls;
this compact export retains every fourth sample (5 Hz) from the 20 Hz diagnostic.

![Measured neural Tissue speed and signaling](docs/images/tissue-local-control.png)

Default Tissue now uses the non-oscillatory local chemical regulator and removes
activator multiplication from its motor. Neural motor output or the basal motor
sets the request, subject to the existing reserve/work payment. Motility is
retuned from 1.6 to 0.8 to account for removal of the roughly half-on chemical
gate. The structural boundary steering factor is preserved. Signals, roles,
contraction, food steering, resource limits and passive mechanics remain local.
Protocells, Filaments and Ecosystem retain their previous experimental dynamics.

Use `--oscillatory-tissue` to restore the previous Tissue kinetics, motility and
activation-gated propulsion for comparison. The published navigation arena also
keeps its original fixed parameters, so this change does not silently redefine
that benchmark.

```sh
./build/bin/artlife --preset tissue
./build/bin/artlife --preset tissue --oscillatory-tissue
./build/bin/artlife --headless --preset tissue --particles 1024 --no-growth \
  --ticks 6000 --trace pulse.csv --trace-every 6
```

`--trace-every N` samples every N physics ticks (1..1200; default 120). The old
one-second interval was too sparse for confidently investigating a reported
half-Hertz cycle. The diagnostic can now resolve speed, signaling and reserves
without inferring them from presentation FPS.

## Developmental search

```sh
./build/bin/artlife --evolve-life build/developer --generations 6 --population 6 \
  --life-seconds 120 --seed 42
./build/bin/artlife --propagules --controller build/developer-best.aln \
  --particles 512 --capacity 8192
```

The new search evaluates programs in the actual GPU lifecycle simulation, starting
from **one cell** with a fixed mechanical/regulatory genome. All 360 neural
weights can mutate, including growth, contraction, role and signal output heads.
The original `--evolve` navigation task retains its separate objective and frozen
body heads.

A successful offspring must have a living germline cell in a reciprocal connected
component of at least four cells, all belonging to its developmental lineage,
with mean reserves above 0.1. Founder tissue, sterile fragments, four disconnected
cells, foreign tissue and depleted bodies do not qualify. A smaller bonus
recognizes successful offspring that themselves have a living descendant lineage.

```text
fitness = successful_offspring + 0.1 * reproductive_successful_offspring
        + 0.02 * funded_buds + 0.0001 * terminal_reserves
```

Any capacity-allocation failure invalidates an evaluation (fitness -1). This
prevents a full particle buffer from silently changing the reproductive task.
The small bud/reserve terms guide early selection without making single-cell
shedding equivalent to successful multicellular development.

Training uses habitat seeds 17 and 42. Each program is evaluated independently;
there is no competition between candidate arenas. Episodes default to 120
simulated seconds and accept 60..240. The 512-slot arena uses the existing field
budgets, root refuge and 45-second maturation/cooldown. Plant stores near the
initial cell are at least four units per resource cell, giving every program the
same starting food opportunity. Mineral input remains explicit. Growth rate is
0.16 for the task, compared with 0.08 in normal Tissue. Pursuit and within-habitat
DNA mutations are disabled to isolate controller changes.

The initial population includes the published navigation program, a neutral
program and perturbed navigation programs. Selection retains elites, applies
bounded mutations to all neural heads, and occasionally averages two elite
programs. Elite scores are cached on the two fixed training habitats; their
bodies and memories are always new when independently tested. This is a compact
genetic search, not online weight learning or a developmental diversity archive.

The search saves `PREFIX-best.aln`, `PREFIX-life-evolution.csv` and
`PREFIX-life-validation.csv`. Validation uses unseen habitat seeds 91, 123 and
271, comparing the selected program with the original navigation program,
food-sensing removal, memory removal, actuator removal, budding removal, and
transfer to normal growth rate. Further controls restore the baseline output
weights for all body heads, or just the growth head, keeping the selected hidden
network intact. `--validate-life PREFIX --controller FILE` repeats these nine
conditions without rerunning selection. An actuator-disabled program can still undergo
passive physical motion; it makes no neural growth requests.

The germline rule and the growth substrate are constructed. Selecting for a
four-cell fertile descendant is a first developmental objective, not evidence
that elaborate anatomy, coordination or a need for memory has evolved. The
validation table must be used to assess any claimed advantage over the baseline.

## Observed selection result

The included [developer program](docs/controllers/developer.aln) used six
candidates, six generations, seed 42 and 120-second episodes. Its average count
of successful offspring on the two training habitats rose from 1.5 to 3. The
[training trace](docs/experiments/developer-training.csv) and
[held-out measurements](docs/experiments/developer-validation.csv) accompany it.

| Condition | Successful offspring in habitats 91 / 123 / 271 | Mean |
| --- | --- | ---: |
| Selected program | 2 / 3 / 3 | 2.67 |
| Original navigation program | 2 / 2 / 1 | 1.67 |
| Food sensing removed | 2 / 1 / 2 | 1.67 |
| Recurrent memory removed | 2 / 2 / 2 | 2.00 |
| Body output heads restored to baseline | 2 / 2 / 2 | 2.00 |
| Only growth head restored to baseline | 2 / 1 / 2 | 1.67 |
| Normal Tissue growth rate | 1 / 1 / 1 | 1.00 |
| Actuation removed | 0 / 0 / 0 | 0 |
| Budding removed | 0 / 0 / 0 | 0 |

No validation trial hit the particle allocation limit. Much of the gain depends
on growth control: restoring that output head removes the observed advantage.
Removing memory also reduced success on two of the three habitats, but this small
set does not establish a general requirement for memory. Growth-rate transfer
is weaker than the accelerated training task. These results support inherited
reproductive control on this task; they do not demonstrate sophisticated body
coordination or evolved complex anatomy.

![Training and held-out developmental controls](docs/images/developmental-selection.png)

`--propagules` now starts with both the navigation program and selected developer
in a shared immutable library. Founder cohorts retain their program through
somatic growth and budding. Assignment distributes the two programs across all
four founder families. Hover shows program 0 or 1. Colour continues to indicate
founder ancestry, not controller or biological species. Explicit `--controller`
arguments replace this default library, allowing matched comparisons or other
program mixtures. Ordinary `--neural` Tissue keeps the navigation program.

The mixed habitat is an exploratory deployment, not the controlled arena used
for the measurements above. Its inherited mechanical genes, interactions and
normal growth rate can change the programs' relative success.

## Validation

The CPU and shader checks cover the retained legacy motor, direct paid Tissue
motor, offspring scoring controls and both embedded controller programs. Native
GPU regressions include a 20 Hz pulse test with signaling/contraction controls,
short evolutionary search and all held-out report conditions, plus the existing
reference, resource, growth and rendering checks. The particle/uniform layouts
remain 320/304 bytes; this milestone adds no per-cell storage or extra inference
passes.

All **59 checks passed** in native GPU batches on the RTX 3060 Ti, driver
615.71.09. All twelve CPU model checks also passed AddressSanitizer/
UndefinedBehaviorSanitizer (leak detection disabled for process tracing).
Native 960 by 680 interaction covered the field guide, both neural programs,
hover ancestry, budding/neural/structural toggles, reseeding and stepping.

After the other running simulation was closed, isolated RelWithDebInfo desktop
profiles used 600 frames at 1440 by 900 with mouseover enabled. Each world started
with 8,192 cells and 32,768 slots; developed runs received 36,000 warmup ticks.

| World | Cells after warmup | Mean frame | Approx. FPS | 95th percentile |
| --- | ---: | ---: | ---: | ---: |
| Neural Tissue, initial | 8,192 | 8.39 ms | 119 | 31.65 ms |
| Neural Tissue, developed | 5,276 | 8.41 ms | 119 | 31.86 ms |
| Mixed lifecycle, developed | 5,778 | 8.43 ms | 119 | 31.47 ms |
| Default Ecosystem, developed | 2,186 | 8.43 ms | 119 | 31.36 ms |

These are wall-clock desktop frame measurements, not GPU execution timestamps.
The presentation tail still permits uneven frames; removing a chemical motor
cycle does not fix every source of visual stutter. Portability and larger
populations remain separate validation work.
