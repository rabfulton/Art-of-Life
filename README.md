# Artificial Life Lab

A native 2D particle laboratory using **SDL3 GPU compute and rendering**.
The default Ecosystem couples local development to resource-funded growth,
reproduction, starvation and recycling. Patches inherit genes affecting shape,
movement, metabolism and adhesion, with occasional mutations. Coloured founder
families share food and interact mechanically as bodies form, move and fragment.
Ecosystem patches also inherit regulatory genes that divide a limited effort
budget between feeding, movement and support. Nearby related material exchanges
reserves, allowing feeding regions to support other tissue. See
[DIFFERENTIATION.md](DIFFERENTIATION.md) for the model, controls and evidence.
Living plant biomass now grows from minerals and spreads through the habitat.
Consumers sense food within 48 world units, graze it and gain physical body size.
See [PLANTS_AND_FORAGING.md](PLANTS_AND_FORAGING.md) for equations and controlled
growth/foraging experiments.
Ecosystem also includes energy-funded cyclic chasing/evasion inspired by Pursuit,
with slower plant recovery. See [PURSUIT_AND_REGROWTH.md](PURSUIT_AND_REGROWTH.md).
A separate **Tissue** environment (key **7**) adds persistent cell connections,
angular shape memory and local directional growth. Press **B** to compare with
structural forces disabled. Tissue limits expansion in depleted patches and
retains mineral-funded plant rootstock after grazing. Its branching founders and growth rule are currently constructed.
See [STRUCTURAL_TISSUE.md](STRUCTURAL_TISSUE.md) for the model and experiments.
An optional shared recurrent controller (**U**, or start with `--neural`) now
steers Tissue using local sensing. A GPU genetic search selected the included
forager; weights remain fixed during interactive life. See
[NEURAL_CONTROLLERS.md](NEURAL_CONTROLLERS.md) for the search, held-out results and
limits: this demonstrates evolved navigation, with body evolution still ahead.
Tissue now uses local chemical regulation and paid motor requests without the
old shared activation throttle. `--oscillatory-tissue` restores that comparison.
Optional **funded propagules** (`--propagules`, **O**) now establish daughter
developmental lineages that inherit a program, grow tissue and can reproduce
again. Mutations in this mode occur at budding; somatic tissue copies DNA
faithfully. It now starts with both a forager and a program selected for fertile
multicellular offspring. See [DEVELOPMENTAL_LIFE_CYCLES.md](DEVELOPMENTAL_LIFE_CYCLES.md)
and [LOCAL_CONTROL_AND_SELECTION.md](LOCAL_CONTROL_AND_SELECTION.md) for the
pulse investigation, developmental search and measured limits.
The earlier five presets remain available as baselines and controlled experiments.
See [ECOSYSTEM.md](ECOSYSTEM.md) for the lifecycle, heredity, measurements and limits.

The research direction, architecture, references, and milestones are in
[PLAN.md](PLAN.md).
The new model, experiments, measured results, and limitations are described in
[MORPHOGENESIS.md](MORPHOGENESIS.md).
The new energy budget, stained-slide rendering, and hover statistics are described
in [ENERGY_AND_INSPECTION.md](ENERGY_AND_INSPECTION.md).
Black/light rendering, crisp contours, and native desktop performance findings
are described in [PERFORMANCE_AND_RENDERING.md](PERFORMANCE_AND_RENDERING.md).
The current active model, time-series experiments, causal comparisons, and
remaining limitations are in [ACTIVE_TISSUE.md](ACTIVE_TISSUE.md).
The current material shading, irregular Ecosystem inocula and mouseover checkbox
are described in [APPEARANCE_AND_SEEDING.md](APPEARANCE_AND_SEEDING.md).

## Build

Requires a C++20 compiler, CMake 3.24+, SDL3 3.2+ development files,
`glslangValidator`, and a working Vulkan driver. `spirv-val` and Python 3 enable
additional shader/layout/render checks. No dependencies are downloaded by CMake.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
./build/bin/artlife
```

New single-configuration builds default to Release. Use Release or RelWithDebInfo
for interactive performance; a Debug build can greatly increase CPU analysis and
UI costs.

For a multi-configuration generator, pass `--config Release` to the build and run
`build/bin/Release/artlife`. On Windows the executable has the `.exe` extension.
If SDL3 is in a custom prefix, supply `-DCMAKE_PREFIX_PATH=/path/to/prefix`.

The implemented backend is **Vulkan**. HLSL sources and SDL3 GPU provide a path to
Metal and Direct3D 12; shader packaging and validation for those backends remain
future work. macOS does not currently have an out-of-the-box build.

## Explore

The default world starts with 8,192 material patches in the Ecosystem preset, a
1024 by 640 periodic domain, and seed 42. Choose a preset using keys 1–7.
Preset changes reset to the same
seed so comparisons start from the same particle configuration.

| Control | Action |
| --- | --- |
| Space | Pause/resume |
| N | Pause and advance exactly one simulation tick |
| R | Reset the current preset to the current seed |
| 1 / 2 / 3 | Original Membranes / Pursuit / Symbiosis presets |
| 4 / 5 | Active Protocells / Filaments presets |
| 6 | Growing, reproducing Ecosystem with inherited traits |
| 7 | Tissue with persistent connections, angular memory and directional division |
| O / Budding button | Enable/pause funded propagules in Tissue |
| U / Neural button | Toggle the optional recurrent program in Tissue |
| B / Memory button | Toggle structural forces in Tissue; R reseeds with the current setting |
| V | Cycle microscope / particles / density / regulation / energy / nutrients / roles |
| Q | Show the nutrient and decomposing-remains map |
| L / Roles tab | Show feeding (teal), movement (amber), support (violet) investment |
| P / Plants button | Toggle the plant backdrop; Q still shows the food map |
| C / Chasing button | Toggle Ecosystem chasing/evasion without resetting |
| I / Info tab | Open/close the selected environment's model guide and shortcuts |
| Hover material | Inspect patch state and connected-body statistics |
| H / Mouseover Info checkbox | Enable/disable the hover card and inspection work |
| G | Toggle mineral input in Ecosystem; direct food supply in fixed-population presets |
| T | Toggle black background / light stained slide |
| D over canvas | Excise material; observe the local wound response |
| [ / ] | Halve/double requested simulation speed, 0.125–8x |
| Scroll over canvas | Zoom around the cursor |
| Left or middle drag on canvas | Pan |
| F | Reset camera |
| S or Save Image | Save a BMP in `captures/` |
| Escape | Quit |

The microscope view defaults to black with a sharp antialiased outline and a faint
translucent interior. T switches to a light stained slide with the same defined
contour. Particle view
uses smaller splats to reveal discrete state. Density view shows total occupancy.
Colour in microscope/particle views represents species in the original presets
and continuous material state in Protocells/Filaments. In Ecosystem, colours track
founder ancestry; they do not imply a biological species. The Regulation view
shows activator (amber), boundary character (teal), and inhibitor (violet). Colour
in that view represents current material state. Energy view maps low reserves to
magenta, intermediate reserves to amber and high reserves to teal. Hover cards show sampled particle values and statistics for
the physically connected aggregate, including total energy and patch count.
The active presets take several simulated seconds to develop. Watch a body for
30–60 simulated seconds, then toggle feeding with G to observe depletion and
recovery. Hover also reports contractile tension and body activation/recovery.
Ecosystem adds biomass growth, patch reproduction, starvation and recycling.
Hover shows biomass, parent ID, ancestry depth and local genes. Q shows plants in
sage, minerals in slate blue and decomposing remains in umber. Watch 30–180 simulated seconds to see
population change; `--uniform-founders` starts every patch with identical DNA.
Roles are continuous investments that sum to one, rather than assigned cell
types. Hover reports patch/body effort and signed local energy exchange per
simulated second. Use `--no-sharing` or `--no-differentiation` for controls.
Ecosystem food is growing plant biomass, with mineral nutrients and detritus in
separate stores. Subtle sage granules depict the plant field; grazing depletes it and
surviving plants regrow and spread. P hides the backdrop, and Density remains a
consumer-only view. Hover includes intake and growth per simulated second,
sampled food, body biomass and radius of gyration. G stops mineral replenishment;
plants can continue using remaining minerals and recycled material.
Plant growth/spread now default to 0.08/0.02 so clearings persist longer. C toggles
longer-range cyclic chasing between founder families, with paid movement and
local body cohesion retained. Use `--pursuit 0..4` or `--no-pursuit` to compare.
Ecosystem inocula have random positions, sizes, outlines and chemical phases,
repeatable by seed. The Mouseover Info checkbox below Reset World, or H, disables
both hover overlays and particle-inspection work; it retains its state across
resets and preset changes. `--no-inspection` starts with it off.
The Info tab follows the selected environment, explains what to observe and the
model's limits, and shows current settings and keyboard/mouse controls. Simulation
continues while reading; Space pauses it. Select any display tab or press I to
return. `--info` opens the guide at startup or includes it in a headless capture.

Simulation advances in fixed **1/120 second ticks**, independently of rendering.
Interactive catch-up is bounded at 32 ticks/frame; under load, simulated time runs
slower than the requested speed. The footer reports actual simulation time and
presentation FPS. Units are abstract, not biological measurements.

```sh
./build/bin/artlife --particles 8192 --seed 123 --preset pursuit
./build/bin/artlife --particles 2048 --preset filaments
./build/bin/artlife --neural
./build/bin/artlife --propagules --particles 512 --capacity 8192
./build/bin/artlife --controller docs/controllers/forager.aln
./build/bin/artlife --propagules --controller docs/controllers/developer.aln
./build/bin/artlife --preset ecosystem --particles 2048 --view nutrients
./build/bin/artlife --view energy
./build/bin/artlife --theme light
./build/bin/artlife --profile --frames 240
./build/bin/artlife --paused --view particles
./build/bin/artlife --help
```

## Offscreen experiments and captures

Offscreen runs execute the same GPU kernels and renderer without a window.
They validate particle state after the requested ticks and report elapsed time
through completion of the GPU particle readback. Capture time is excluded from that timing.

```sh
./build/bin/artlife --headless --particles 32768 --seed 42 --ticks 600 --capture world.bmp
./build/bin/artlife --headless --preset symbiosis --view density --ticks 600 --capture density.bmp
./build/bin/artlife --headless --particles 512 --ticks 14400 --trace dynamics.csv --feeding-cycle
./build/bin/artlife --headless --particles 512 --ticks 7200 --trace control.csv --no-contraction
```

Use `--ticks 0` for the initial state. Maximum particle count is 262,144; it is an
allocation limit, not a real-time performance promise. Capture files are BMP
regardless of filename extension. Image/video codecs and complete-world checkpoints are later
milestones; neural-program checkpoints are supported by the evolution lab.

SDL's offscreen video driver is selected for headless mode unless
`SDL_VIDEODRIVER` is explicitly set. A Vulkan driver is still required. You can
select a software Vulkan ICD, such as SwiftShader or Lavapipe, using
`VK_DRIVER_FILES=/absolute/path/to/icd.json`. This is useful for correctness checks;
software rendering is not representative of hardware performance.

## Validate

```sh
ctest --test-dir build --output-on-failure
./build/bin/artlife --self-test
```

- Model tests compare a spatial grid against an all-pairs reference across all
  presets, minimum/maximum interaction radius, periodic seams, coincident
  particles, dense cells, and numerical bounds.
- GPU tests compare actual compute readback against that reference, including
  multi-tick dispatch, reset, and long-run bounds.
- Morphogenesis tests check local differentiation, translation/rotation
  covariance, state-dependent mechanics, signalling/polarity ablations, and
  material/identity preservation after wounds.
- Energy and inspection tests check finite-food sharing, source/sink accounting,
  starvation, energy ablation, periodic body detection, fragmentation, asynchronous
  snapshots, and preserved food state after wounds.
- Shader checks validate SPIR-V and SDL resource bindings, constant-buffer
  offsets, combined image samplers, and particle stride.
- Render checks exercise all seven views and verify that the central simulation
  image contains visible, unsaturated content and changes between views.
- GPU tests return **77 (skipped)** if the video/device cannot initialise.
  Inspect CTest's skipped-test summary; a skip is not a GPU validation pass.

For CPU-only development without SDL or shader tools:

```sh
cmake -S . -B build-model -DARTLIFE_BUILD_APP=OFF
cmake --build build-model --parallel
ctest --test-dir build-model --output-on-failure
```

`--debug-gpu` requests SDL's GPU debug mode. Vulkan validation layers, when
available, provide additional diagnostics.

## Original Particle Life model and implementation

This first model follows the Particle Life family: species-dependent attraction
or repulsion beyond a universal short-range repulsive core. It is not a
reimplementation of Particle Lenia.
The original Protocells/Filaments substrate is specified in
[MORPHOGENESIS.md](MORPHOGENESIS.md); current active behaviour is specified in
[ACTIVE_TISSUE.md](ACTIVE_TISSUE.md).

For minimum-image separation `d`, radius `R`, and `q = length(d)/R`, the radial
force magnitude is:

```text
q < beta:        repulsion * (q / beta - 1)
beta <= q < 1:   attraction[species_i][species_j]
                  * (1 - abs(2*q - 1 - beta) / (1 - beta))
q >= 1:         0
beta = 0.22
```

Sum directional forces; apply strength, exponential velocity damping, a speed
bound, and semi-implicit Euler integration. Positions wrap periodically. Exactly
coincident particles contribute no pair force to avoid division by zero.
The interaction matrix can be asymmetric: this is an active, dissipative model,
and physical energy/momentum conservation is not claimed. Particle count is fixed.

Each baseline GPU tick has **three separate compute passes**:

1. Clear grid heads.
2. Atomically build particle linked lists for grid cells.
3. Query the surrounding nine cells, then write to the other particle buffer.

Morphogenesis adds a perception pass between indexing and simulation. It computes
local density, signal averages, and geometry into a separate buffer, so mechanics
can read completed measurements for both particles in each pair. Particle state
is now 320 bytes, including biomass, ancestry, effort allocation, regulatory DNA,
feeding diagnostics, eight stable connections with rest lengths/angles, and
cell-local recurrent state/action caches and developmental ancestry/clocks; perception is 48 bytes per particle, including local contact conductance.
Energy-enabled models also reset/replenish a food field, accumulate integer demand,
and allocate food in three separate compute passes before development.
Ecosystem also inserts a conservative transport pass after perception and before
food allocation; it reuses the same spatial index because positions do not change.
Neural-enabled Tissue adds a separate 20 Hz inference pass using a shared
360-weight program table; work payment gates actions and memory updates.
Normal rendering reads particle state directly; hover inspection uses occasional
asynchronous readback. Resource cells are 48 bytes each. Ecosystem adds a separate
plant growth/spread pass with two field buffers, then four additional
GPU lifecycle passes to recycle deaths and compact survivors/newborns into a
capacity-limited buffer. No per-tick population download is required.

Cell dimensions are at least the interaction radius, and there is no fixed
per-cell particle capacity. Dense clustering can still cause quadratic work in
the local population. Separate passes establish dependencies; particles always
read a consistent input state. Stable IDs survive every update. The renderer reads
the current particle buffer directly, with no per-frame particle download.

Initial seeds use a specified integer generator for repeatable initial conditions.
Atomic list insertion order and floating-point accumulation can differ across GPU
runs, so trajectories are not guaranteed bit-identical. Tests compare short runs
within tolerance; long-term comparisons should use statistical measurements.

| Path | Responsibility |
| --- | --- |
| `src/model.*` | Parameters, repeatable seeding, validation, CPU reference |
| `src/energy.cpp` | Food allocation, energy reserves, paid activity |
| `src/structure.cpp` | Stable connections, elastic shape memory and directional division |
| `src/neural.cpp` | Recurrent inference, shared programs and checkpoint validation |
| `src/propagule_experiments.*` | Funded budding, descendant development and reproduction controls |
| `src/life_lab.*` / `src/life_fitness.cpp` | Developmental selection, connected fertile-offspring scoring and controls |
| `src/controller_lab.*` | GPU genetic search, diversity archive and held-out trials |
| `src/social.cpp` | Periodic family sensing and bounded pursuit/evasion signals |
| `src/ecology.cpp` | Genome traits, growth, lifecycle reference and contact diagnostics |
| `src/development.cpp` | Local effort regulation and contact conductance |
| `src/plant_experiments.*` | Controlled native plant, foraging and body-expansion experiments |
| `src/inspection.*` | Periodic connected components and hover statistics |
| `src/gpu.*` | SDL GPU resources, passes, rendering and readback |
| `src/main.cpp` | Commands, fixed-step loop and camera controls |
| `src/overlay.*` | Built-in controls and bitmap text, no external assets |
| `shaders/` | HLSL compute and graphics kernels |
| `tests/` | Model, shader ABI and rendered-image validation |

## Hardware validation

The automated suite is validated on the **NVIDIA GeForce RTX 3060 Ti**, driver
615.71.09, using native Vulkan. Startup now reports the selected GPU and driver
when built with SDL 3.4+; older SDL builds report that device details are unavailable.
Native GPU checks should run outside the command sandbox if it hides device nodes.
Do not force a software Vulkan ICD for normal development validation.

The original inspection crash was reproduced on this card: a fully funded activity
fraction rounded to `1.00000012`. Paid fractions now return exactly one for full
payment and clamp partial activity to [0,1] in both CPU and GPU implementations.
Strict state validation remains, with particle ID, field name, and precise value
in error reports. The default 8,192-particle/1,200-tick workload is a regression
test, alongside the inspector and stained rendering checks.

## Earlier validation

Built on Linux with GCC 16.2, SDL 3.4.18, glslang, and SPIR-V Tools. Actual
compute and offscreen rendering were exercised with the locally available
SwiftShader Vulkan driver. A 32,768-particle, 600-tick run produced finite bounded
state and a microscope capture. Native GPU validation is now covered above.
Native desktop hover, theme switching, reset/preset changes and resize were also
exercised. Windows/macOS behaviour remains unvalidated.

The full CTest suite contains 59 checks when Python and SPIR-V Tools are present,
including sustained activity across three seeds per active preset, a contraction
ablation, feeding interruption/recovery, multi-seed ecological interaction,
parallel births/deaths, resource budgets, and a common-ancestor mutation control.
The CPU model also passed AddressSanitizer/UndefinedBehaviorSanitizer with leak
detection disabled: LeakSanitizer cannot operate under this environment's process
tracing restrictions. An installed copy was tested separately to check shader
discovery relative to the executable.
