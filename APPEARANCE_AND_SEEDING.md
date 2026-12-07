# Material views, irregular inocula, and optional mouseover information

Density remains the visual reference. Its transfer function and material kernel
are unchanged; a native before/after capture matched all 599,400 pixels in the
reference simulation region. The following changes affect display and initial
conditions, not the simulation's interaction, growth, or inheritance equations.

## Display modes

- **Microscope:** density-dependent optical thickness, warm core colour, and
  lighting reconstructed from world-space density gradients reveal internal
  structure. The isocontour still has a narrow antialiased boundary; black is
  exactly black outside material, and interiors remain translucent. Light-slide
  mode uses coloured absorption on the pale background.
- **Particles:** compact antialiased bead profiles with directional shading
  replace Gaussian point halos. The smaller drawing radius helps distinguish
  individual patches. This does not change physical particle size or biomass.
- **Density:** the existing blue-to-gold rendering is preserved.
- **Regulation:** the same material shading uses amber activation, violet
  inhibition and teal boundary character. The colour key is shown on the canvas.
  These are mixtures of material-carried state; hover still reports exact values.
- **Energy:** a magenta-to-amber-to-teal reserve scale replaces flat red/green.
  Internal occupancy structure and shaded contours remain visible. A labelled
  reserve ramp identifies the endpoints.
- **Nutrients:** bilinear sampling at periodic cell centres removes nearest-cell
  colour steps. Green food and amber remains sit behind shaded material, with an
  explicit legend. Interpolation is visual; discrete conservative uptake is
  unchanged.

Surface lighting uses derivatives converted to world units so that changing zoom
does not change the assumed light direction. Most views still sample the material
texture once per fragment; nutrient mode additionally reads four nearby food
cells. There is no added bloom, animated noise, or invented biological structure.

## Irregular Ecosystem seeding

Ecosystem no longer reuses the regular grid of equal 256-patch discs. It creates
randomly positioned inocula with varied patch counts, aspect ratios, orientation,
lobed outlines, local spacing, initial chemical phases and patch-level jitter.
Periodic clearance checks limit extreme overlaps, with bounded best-candidate
fallback at crowded population sizes.

Each founder family's total initial population stays balanced; total particle
count, biomass and reserves are preserved. The specified integer generator makes
the entire arrangement repeatable for a given `--seed`. R restores that arrangement;
choose a different `--seed N` to explore another world. Protocells/Filaments retain
their existing controlled inocula. Historical ecological measurements made with
the older starting layout are illustrative, not exact predictions for the new
initial conditions.

## Mouseover checkbox

The **Mouseover Info [H]** checkbox sits below Reset World and above the environment
list, including at the minimum 960 by 680 window size. Click the row or press H.
The setting persists across resets and environment switches. `--no-inspection`
starts with the checkbox off and can be overridden during the session.

Disabling it removes the card/reticle, cancels pending CPU body classification,
invalidates outstanding inspection downloads, and stops requesting new particle
snapshots. Completed discarded downloads are retired without mapping/copying
their contents. Re-enabling requests a fresh sample. The independent small
population-counter download continues to update the Ecosystem sidebar.

## Checks

The appearance tests retain exact black backgrounds, narrow contour transitions,
and lower interior contrast than the boundary in both microscope themes. Seed
checks cover repeatability, changed layouts for changed seeds, varied connected
inoculum sizes, valid state and balanced founder budgets. The ecological suite
also exercises long-run coexistence, reproduction, mutation controls and resource
budgets after the initial-condition change. GPU checks use the real NVIDIA card.

Native desktop checks exercised both H and the checkbox, fresh inspection after
re-enabling, persistence across R and environment switches, and the checkbox and
field guide at 960 by 680. The six-view comparison below uses one paused Ecosystem
at 60 simulated seconds, 8,802 living patches, and 2x zoom; the simulation did not
advance between views.

![Six views of the same developed ecosystem](docs/images/rendering-baseline.png)

All 37 regression checks passed across the full run and a targeted rerun. One
long-run filament check initially rejected a bent shape because its global
covariance was nearly round. The check now also accepts extended, connected
material whose radius exceeds a matched polarity-disabled control by 1.5x;
chemical activity, deformation and connected-body checks still apply. The native
rerun passed all three seeds. Simulation equations were unchanged.

### Developed-world desktop profile

These historical measurements predate the differentiation milestone; current
measurements are in [DIFFERENTIATION.md](DIFFERENTIATION.md).
RelWithDebInfo, Vulkan, NVIDIA RTX 3060 Ti (driver 615.71.09), 1440 by 900,
hover enabled with the pointer in the canvas, 600 measured frames after
`--warmup 36000` (five simulated minutes):

| View | Population after warmup | Mean frame | Mean FPS | 95th-percentile frame |
| --- | ---: | ---: | ---: | ---: |
| Microscope | 10,427 | 8.35 ms | 119.7 | 31.18 ms |
| Nutrients | 9,677 | 8.39 ms | 119.1 | 31.19 ms |

These are separate evolving runs, so their populations differ. Average simulation
advancement was approximately one tick per frame. Hover handling on the main
thread averaged 0.035–0.036 ms; asynchronous classification also uses a worker.
CPU time in the GPU frame call averaged 7.18–7.25 ms, including presentation wait
of 3.88–3.98 ms. These are wall-clock CPU measurements, not GPU timestamp results.
The averages reach the desktop's roughly 120 Hz presentation rate, but the 31 ms
tail shows frame pacing still has room to improve.
