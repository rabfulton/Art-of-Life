# Morphogenesis sandbox

The original substrate and its historical measurements are documented below.
The current Protocells/Filaments presets add activation/recovery cycles, paid
contractile stress, nutrient sensing, and motility. See
[ACTIVE_TISSUE.md](ACTIVE_TISSUE.md) for the current equations, settings, controls,
and long-run checks; older numerical results below describe the original model.

Version 0.2 introduces a material-based model alongside the three original
Particle Life presets. It is a foundation for development and future evolution,
not yet a model of genetics or autonomous replication. Version 0.3 adds an abstract
energy budget and hover inspection; see [ENERGY_AND_INSPECTION.md](ENERGY_AND_INSPECTION.md).

## Try it

```sh
./build/bin/artlife --preset protocells
./build/bin/artlife --preset filaments --particles 2048
./build/bin/artlife --preset protocells --view regulation
```

The default is now **8,192 material patches in the Protocells preset**. Keys 4 and
5 select Protocells and Filaments. Keys 1–3 preserve the original models. V cycles
through all five views, including Regulation and Energy. R restores the original count and
initial state, including after wounding.

The same shared local programme runs in both new presets. Filaments increases
directional mechanics and polarity alignment. Starting from compact seeds, these
rules can produce elongated and sometimes branched structures. Protocells favours
compact aggregates with boundary/interior differentiation.

## Representation and initial conditions

A particle is an abstract patch of biological material, not an entire organism
or a molecule. Each has position, velocity, immutable species/ID, activator,
inhibitor, boundary character, measured density, and a unit polarity vector.

Morphogenesis seeds contain up to 256 patches each. Their positions begin in a
compact disc with jittered seed centres; polarity is random and boundary character
is **0.5 everywhere**. All patches have the same species and local coefficients.
There is no preassigned shell, internal organ, target silhouette, centre-seeking
force, body identifier, or coordinate input to the developmental rule. The compact
initial inoculum supplies material; self-assembly from a uniformly dispersed soup
has not been demonstrated.

The kernels never use seed grouping or stable IDs to decide material behaviour.
IDs support inspection, reference comparisons, and tracking survivors after cuts.

## Local perception

Within interaction radius R = 18, let r = distance/R and w = (1-r)^2. Patches sense:

- Density: 1 + sum(w), including a self contribution.
- Activator mean with the shorter kernel max(0, 1-r/0.45)^2.
- Inhibitor mean with the full-radius kernel w.
- Average neighbour polarity, weighted by w.
- An outward vector: -sum(w * direction_to_neighbour).

Every signal mean includes the particle's own state. Coincident particles
contribute signal/density but no directional force or outward vector. All
measurements use minimum-image distance in the periodic world.

Boundary exposure is the magnitude of that outward vector divided by the neighbour
weight, with a denominator floor of 1. This measures asymmetry in the immediate
neighbourhood rather than distance to a global centre. An exposed patch relaxes
toward high boundary character; surrounded patches relax toward low character.
The response has memory and also works around a newly excised region.

## Regulatory rule

The initial hand-designed programme is a bounded two-variable excitable reaction
coupled to local signal exchange. For activator a, inhibitor i, and exposure e:

```text
reaction = 6*a*(1-a)*(a-0.2) - 0.8*i + 0.08 + 0.08*e
da/dt = diffusion * (short_range_mean_a - a) + response * reaction
di/dt = 3*diffusion * (long_range_mean_i - i) + 0.25*response*(a_new - i)

boundary_target = smoothstep(0.12, 0.38, e)
dm/dt = response * (boundary_target - m)
```

Values are clamped to [0,1] after their fixed-step updates. Inhibitor relaxation
uses the updated activator of the same particle. Neighbour information always
comes from a consistent previous state. These are abstract material-carried
signals; their normalized exchange does not claim conservation of chemical mass
or simulate an extracellular diffusion grid.

The programme can react to perturbations and maintain nonzero regulatory state;
sustained oscillations, complex chemical patterns, and biological fidelity are
not established by the current tests. It is intentionally small enough to inspect
and later replace with a richer evolvable rule.

## Coupling state to mechanics

The original short-range core repulsion and longer-range attraction remain.
Their magnitude is modulated by activator and boundary character. Additional
terms provide:

1. **Crowding pressure:** excess measured density relative to target density
   produces a pairwise repulsive correction.
2. **Directional mechanics:** relative polarity changes the balance of lateral
   attraction and longitudinal repulsion, allowing elongated bodies.
3. **Polarity relaxation:** directors align with nearby directors, with an
   exposure-dependent outward bias at boundaries. All directors are normalized.

Motion still uses damped, speed-bounded integration at 120 ticks per simulated
second. Motility was zero in the original presets described here; it is enabled
in the current active presets. Neither body-wide movement nor a target shape is scripted.

Adhesion here is a short-range force, not an explicit persistent bond graph.
Pressure and boundary character do not yet create impermeable compartments.
Material budgets, permeability, reversible bonds, growth, and inheritance remain
separate additions.

## Inspect and perturb

The original microscope palette showed continuous material state with green
boundaries and blue interiors. Version 0.3 uses translucent violet/pink stain
absorption on a pale background; the same material states govern absorption.
The **Regulation** view directly maps activator to red, boundary character to green,
and inhibitor to blue, averaged through the particle reconstruction.

Press **D over the canvas** to remove patches within a radius of 12 simulation
units at the cursor. This deliberately downloads and uploads state once, preserving
all surviving IDs and regulatory state. Normal simulation/rendering still retains
state on the GPU. At least one patch must remain.

The model may reorganize after damage, but it cannot replace lost material. This
is a mechanical wound response, not demonstrated resource-funded regeneration.

Headless experiments support reproducible perturbation and mechanism ablations:

```sh
./build/bin/artlife --headless --preset protocells --particles 512 --ticks 600 --dump-state body.csv
./build/bin/artlife --headless --preset protocells --particles 512 --ticks 600 --no-signals --dump-state frozen.csv
./build/bin/artlife --headless --preset filaments --particles 512 --ticks 1200 --no-polarity --dump-state isotropic.csv
./build/bin/artlife --headless --preset protocells --particles 512 --ticks 600 --wound --capture wounded.bmp
```

`--no-signals` freezes activator/inhibitor while leaving exposure-based material
differentiation active. `--no-polarity` disables directional forces and director
updates. These options persist across interactive resets/preset changes.
`--wound` removes patches in a radius-10 disc around the first surviving patch
halfway through a headless run. `--dump-state` exports actual GPU state as CSV.

## Validation

The CPU all-pairs reference and spatial implementation both model perception and
development. GPU reference tests compare all state components, including crowded
and coincident particles, periodic seams, odd dispatch sizes, multi-tick updates,
ablation modes, and reset.

Property tests additionally check translation/rotation covariance, state-to-force
coupling, differentiation from uniform boundary character, chemical freezing,
wound survivor identities, and fixed particle count after wounding.

On the version 0.2 Linux/SwiftShader reference run, seed 42 with 512 patches produced:

| Measurement | Observed result |
| --- | --- |
| Boundary character > 0.7 after 600 ticks | 171 patches |
| Boundary character < 0.3 after 600 ticks | 271 patches |
| Mean displacement difference with signalling disabled | 1.088 simulation units |
| Mean seeded-body aspect ratio, Filaments, 1200 ticks | 4.23 |
| Same experiment with polarity disabled | 1.01 |
| Survivors after a halfway wound, 600 ticks total | 464 of 512 |

Aspect ratios group particles by their initial seed IDs for measurement only;
they are not a connected-component organism classifier. These tests demonstrate
mechanisms for these controlled seeds, not general open-ended evolution or
statistical robustness across arbitrary environments. Cross-GPU trajectories can
diverge because floating-point summation and atomic list order differ.

## Next foundations

Maintenance now has a finite-resource energy budget. Next add resource-funded
growth, material transport across
boundaries, and a mutable developmental genome. Then evaluate development,
damage response, and reproduction across varied seeds and conditions. Preserve
the hand-designed rules as a measurable baseline for richer regulatory networks.
