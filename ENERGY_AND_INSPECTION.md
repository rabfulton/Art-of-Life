# Energy, stained-slide rendering, and inspection

This describes the original energy/inspection milestone. The current default
Ecosystem adds growth, inheritance, mortality and recycling; see
[ECOSYSTEM.md](ECOSYSTEM.md). Version 0.5 adds heritable differentiation and local
sharing; see [DIFFERENTIATION.md](DIFFERENTIATION.md).
Particle/resource strides are now 112/48 bytes; see
[PLANTS_AND_FORAGING.md](PLANTS_AND_FORAGING.md).
the 64/16-byte layout below is historical. Protocells/Filaments retain fixed
material populations, while Ecosystem uses resource-funded population changes.

Version 0.3 adds a finite food field, a spendable energy reserve per material patch,
translucent transmitted-light rendering, and hover statistics for patches and
currently connected bodies.

## Controls

```sh
./build/bin/artlife
./build/bin/artlife --preset filaments --particles 2048
./build/bin/artlife --view energy
```

- Hover over material to inspect a patch and the connected body containing it.
- Scroll to zoom; drag to pan. Higher zoom resolves individual material patches.
- V cycles microscope, particles, density, regulation, and energy views.
- G toggles external feeding while simulation continues.
- T switches black/light backgrounds; black is the current default.
- D wounds material under the cursor; R restores initial material and food.

## Rendering

Microscope mode now defaults to black with a sharp antialiased contour and a
faint interior. T selects the pale stained slide. A definite density contour
replaces the old blurred halo; the light slide retains translucent stain
absorption. See [PERFORMANCE_AND_RENDERING.md](PERFORMANCE_AND_RENDERING.md) for
the current renderer and measured appearance/performance checks.

The palette is inspired by stained microscopy, not a simulation of a particular
histological stain or optical instrument. Colour follows the existing material
states; apparent internal features are not separately simulated nuclei or
organelles. Other views retain dark backgrounds for analysis.

The current Protocells/Filaments activation, contraction, food sensing, and
long-run measurements are described in [ACTIVE_TISSUE.md](ACTIVE_TISSUE.md).

## Energy model

Each patch carries a reserve in **[0,1]** and a paid activity fraction in **[0,1]**.
These occupy the previously reserved final two floats, so particle stride remains
64 bytes. Energy is enabled by default in Protocells and Filaments. The original
Particle Life presets retain their baseline dynamics without metabolic costs.

Food occupies a 64 by 40 grid over the periodic world. Each cell has capacity 2,
starts full, and receives a bounded external input. A fixed smooth spatial pattern
sets local replenishment between 15% and 100% of the global feed rate. The default
feed rate is now 4 energy units per cell per simulated second in the active
presets, before that multiplier; `--feed-rate` overrides it.
The field is shared by all particles, independent of species or initial seed.

Every fixed simulation tick:

1. Replenish food, capped by cell capacity, and clear demand counters.
2. Accumulate patch uptake requests in their containing cells.
3. Allocate the available food proportionally to those requests and subtract it
   from the food field.
4. Credit patch reserves, pay maintenance, then pay active-work costs.
5. Use the fraction of work actually paid for to limit active development.

Patch uptake requests are bounded by remaining reserve capacity and
`uptake_rate * dt * (0.6 + 0.4 * boundary_character)`. Requests are quantized down
to units of 1/65536 for portable integer atomics. At the supported particle count
and maximum uptake rate, their sum fits a 32-bit unsigned counter. Allocation is
order-independent for equal requests, within floating-point rounding.

Default maintenance is 0.06 units per patch per simulated second. Requested work
combines regulatory activity, a baseline developmental cost, normalized speed,
configured motility, and `contraction * activator^2`. Available energy pays
maintenance first, then work:

```text
credited_energy = old_reserve + allocated_uptake
maintenance_paid = min(credited_energy, maintenance_requested)
work_paid = min(remaining_energy, work_requested)
new_reserve = remaining_energy - work_paid
activity = maintenance_fraction_paid * work_fraction_paid
```

Unfunded active reactions, boundary-state adaptation, polarity updates, and
motility are suppressed. New contractile stress requires paid activity; existing
stress releases gradually without funding. Directional forces use the previous
tick's paid activity
of both particles, keeping pair interactions synchronous. Passive repulsion,
pressure, cohesion, damping, and signal exchange remain. Starved material can
still deform; it does not disappear or automatically become a new organism.

This is an abstract metabolic budget. It does not equate stored energy with
physical kinetic energy or account for every physical dissipation channel.
There is no food-to-material growth, energy sharing between patches, biochemical
metabolism, explicit death, or reproduction yet. Food currently reaches interior
material directly because impermeable compartments have not been implemented.

External feeding is an explicit source. Maintenance and work are explicit sinks.
Wounding removes the excised material and its reserves, while preserving the food
field and surviving particle state. Reset replenishes both material and food.

## Inspection semantics

Hover cards show:

- Patch ID/species, position, speed, local density, energy, paid activity, and
  activator/inhibitor/boundary state, plus contractile tension.
- Connected-body patch count, boundary-patch count, total/mean stored energy,
  mean paid activity, mean speed, and mean activator/inhibitor.
- The sample's age in simulated seconds.

A body is a connected component of the **current positions**, linking patches
within `0.35 * interaction_radius`, using minimum-image periodic distance. The
label is the smallest surviving patch ID in that component. It can change as
bodies fragment or merge; it is not an inherited organism ID or a lineage label.
Initial seed grouping is not used for hover classification.

Inspection downloads GPU state asynchronously, at most five requests per wall
second while hovering over the canvas, reusing the transfer allocation. It polls
a fence instead of waiting in the hover path. A background CPU worker computes
connected components and a reusable spatial index for picking. Only completed
snapshots are published. Obsolete work is cancelled after resets/wounds/preset
changes, and old generations are discarded.
At high simulation speed or under load, inspect the displayed sample age.

## Reproducible experiments

```sh
# A stained microscope capture with an actual patch/body inspection card.
./build/bin/artlife --headless --particles 1024 --ticks 600 --zoom 4 --inspect-id 0 --capture slide.bmp

# Begin without reserves; let the finite food field run down.
./build/bin/artlife --headless --particles 512 --ticks 600 --initial-energy 0 --no-feeding --dump-state starved.csv

# Compare continued external feeding.
./build/bin/artlife --headless --particles 512 --ticks 600 --initial-energy 0 --dump-state fed.csv

# Isolate the budget's effect while retaining developmental rules.
./build/bin/artlife --headless --particles 512 --ticks 600 --initial-energy 0 --no-feeding --no-energy --dump-state control.csv
```

CSV exports include `energy` and `activity`. Headless summaries report stored
energy, mean reserve/activity, and remaining total field fuel. Unused food far
from organisms can remain abundant while a local population starves.
`--inspect-id` chooses a surviving stable patch ID for a headless capture, centres
the camera on it, and reports its connected body size.

## Validation

The complete suite now has 29 checks when Python and SPIR-V Tools are available:

- CPU checks balance field allocation, external input, reserve credit, and paid
  costs; test fair competition and starvation; and check periodic connected
  components, fragmentation, nearest-patch selection, and stale-cache removal.
- GPU reference cases compare particle state and food-field readback against the
  CPU model, including oversubscribed cells and unfunded work.
- GPU experiments compare feeding, starvation, and an energy-disabled control.
- Asynchronous readback checks verify sample ticks/counts and reject snapshots
  from previous generations. Wounding is checked not to refill the food field.
- Render checks exercise all five views, including visible stain absorption on a
  bright background and a headless inspection-card capture.

All 29 checks now pass on the native NVIDIA GeForce RTX 3060 Ti / 615.71.09 driver.
An additional activity-bound regression covers the hardware rounding overshoot
that caused inspection to fail. Full payment now gives exactly one; partial paid
activity is clamped. Validation errors identify the patch, field, and exact value.
Software Vulkan remains an optional separate check. Native desktop hover, theme
switching, generation changes and resizing have also been exercised. See the
performance notes for measured frame times and the limits of those measurements.
