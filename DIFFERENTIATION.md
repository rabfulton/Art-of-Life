# Functional differentiation milestone

This records the 0.5 checkpoint and its measurements. Version 0.6 adds growing
plants and physical foraging/growth changes; see
[PLANTS_AND_FORAGING.md](PLANTS_AND_FORAGING.md) for the current food model.

The pre-milestone version is preserved on GitHub at commit
`ae88cf409473f31d599d62b03020255bf8101e36`.

This milestone adds three continuous, competing investments to Ecosystem patches:
feeding, movement, and structural support. They sum to one. A second inherited
32-bit genome controls feeding/movement biases and responses to boundary exposure
and chemical activity. Local chemistry, food and reserves drive gradual changes
in investment; there are no prescribed organism centres or anatomical templates.

Energy moves down reserve gradients only between nearby patches of the same
founder family. Symmetric pair conductances and degree normalization bound each
update and conserve energy. Transport runs before nutrient allocation so uptake
cannot spend an obsolete reserve/headroom estimate. Disconnected material has no
shared energy pool. Structural investment affects conductance and adhesion;
feeding affects uptake and has an operating cost; movement affects propulsion
and its paid energy bill. Growth and daughter patches remain resource funded.

Implementation and acceptance:

- Maintain matching all-pairs CPU, spatial CPU, and GPU models, including periodic
  contacts, crowded neighborhoods, extinction, allocation and inheritance.
- Mutate one of eight gene bytes on division; preserve both genomes and the
  developed state in daughters. Retain mutation-disabled and uniform-founder
  controls.
- Add a Roles display and inspection statistics for allocations and net energy
  exchange. Keep Density's rendering unchanged.
- Compare several seeds against sharing-disabled and differentiation-disabled
  controls. Demonstrate within-body functional variation and a causal resource
  sharing benefit in a controlled feeding experiment; do not equate colourful
  patches with evolved multicellular fitness.
- Validate on the real RTX 3060 Ti and profile a developed desktop world with
  hover enabled. Record limits and evidence here after validation.

This is a foundation for multicellular cooperation. Predation, explicit bonds,
organism-level reproduction and claims of evolved anatomical advantage remain
later work.

## Model

`feeding + movement + support = 1`. The first two investments are stored; support
is their remainder. The four regulatory bytes decode to coefficients `bF`, `bM`,
`gB`, `gC` in [0,1]. All founders initially share the same regulatory program
(approximately 0.5, 0.5, 0.75, 0.75) and neutral one-third allocations; spatial
variation develops from local state. Their existing mechanical genomes differ.

With membrane exposure `m`, reserve `e`, activator `a`, inhibitor `i`, and sampled
food concentration `f`, the unnormalized targets are:

```text
F = max(0.08, 0.65 + 1.2*(bF-0.5) + 2.4*gB*(m-0.5) + 0.45*(1-e) + 0.2*f)
M = max(0.08, 0.55 + 1.2*(bM-0.5) + 2.4*gC*(a-i) + 0.35*e)
S = 0.35 + 0.75*(1-m) + 0.3*i
```

Normalize these to sum to one, then approach them at
`dt * role_response * paid_activity`, bounded by one. The previous investment
pays for and drives the current tick; the updated investment applies next tick.
This is a small inherited linear regulator, not an arbitrary neural network or
an evolved developmental language.

- Feeding multiplies uptake by `(0.2 + 2.6*feeding)*(0.25 + 0.75*m)`, replacing
  the original exposure multiplier. Highly exposed feeding tissue gathers more.
- Movement multiplies propulsion and its requested motility cost by
  `0.15 + 2.55*movement`.
- Positive ecological adhesion is multiplied by
  `0.65 + 0.525*(support_i + support_j)`.
- Operating the specialized tissue adds
  `maintenance_rate * 0.4 * biomass * (feeding + 0.5*support)` to requested
  work per simulated second. Exhausted tissue cannot obtain unpaid propulsion.

Growth still consumes reserves one-for-one. Specialization provides no free
biomass, reserve capacity or daughter subsidy. Division normally copies both
genomes and the current investment state; a mutation changes one selected byte
of either genome by +/-12, clamped to [0,255]. Ancestry and the parent remain
unchanged. Trace genotype counts include both genomes.

## Local transport

For physical separation `r < 0.35 * interaction_radius`, and equal founder labels:

```text
w_ij = (1 - r/contact_radius)^2 * (0.3 + 0.7*sqrt(support_i*support_j))
D_i  = sum_j w_ij
flux_ij = sharing_rate * w_ij / max(1, D_i, D_j) * (energy_j-energy_i)
energy_i += dt * sum_j flux_ij
```

Without differentiation, the structural factor is one. The default sharing rate
is 12 per simulated second; the validated range is 0–30 with dt=1/120. Each
update is a convex combination of old reserves, so it stays in [0,1]. Equal and
opposite pair terms conserve total stored energy to floating-point roundoff.
There are no floating-point atomics or overflow clipping. Perception computes
degrees, a separate transport pass updates reserves, and only then does food
allocation calculate demand. Existing position indices remain valid through
transport. The CPU spatial and all-pairs paths use the same ordering.

Only local contacts exchange resources; a connected chain needs multiple ticks
to carry energy along its length. Founder labels currently restrict cooperation,
including in the uniform-DNA control. Recognition itself is not evolved. Patches
still occupy permeable material, so this is contact transport, not a membrane or
vascular model.

## Inspecting the result

Press **L** or select **Roles**. Teal indicates feeding investment, amber movement,
and violet structural support, with mixtures where investments overlap. Other
views retain their meanings. The Density transfer function is unchanged.

Hover reports patch and connected-body mean investment. Signed **Flow** is the
patch's last net reserve transfer per simulated second: positive receives,
negative donates. It excludes uptake, growth and maintenance. A patch can have
zero net flow while passing resources through to another neighbour.

State CSVs include all three investments, net flow and the regulatory genome.
Traces add mean investments, within-body variation, edge/core feeding, mean
absolute net flow and regulatory genotype count. Within-body variation is the
patch-weighted mean of `sqrt(variance(feeding) + variance(movement))` for geometric
connected components. It measures specialization, not reproductive fitness.

Native desktop captures at 60 simulated seconds, 7,765 living patches and 2x zoom:

![Continuous feeding, movement and support investment](docs/images/differentiation-roles.png)

![Patch and connected-body effort with signed local energy exchange](docs/images/differentiation-inspection.png)

```sh
./build/bin/artlife --view roles
./build/bin/artlife --no-sharing
./build/bin/artlife --no-differentiation
./build/bin/artlife --headless --particles 2048 --ticks 24000 --trace development.csv --dump-state development-state.csv
```

## Validation

The native Vulkan suite passed all 39 checks on the RTX 3060 Ti, driver 615.71.09.
New CPU checks cover convex bounds, periodic contacts, foreign/disconnected
exclusion, chain propagation, conservative dense neighborhoods, spatial/all-pairs
agreement, uptake headroom, regulatory response, effort bounds, and increased
propulsion with its corresponding cost. Division checks cover regulatory DNA and
effort inheritance and one-byte mutation across the eight genes.

GPU reference experiments cover those transport corner cases and 32 ticks of
combined regulation and mechanics. A stationary feeding patch kept attached
motor tissue at reserve 0.979 with fully paid activity; the identical setup with
sharing disabled had zero paid activity in the motor patch after 20 seconds.
The CPU experiment also removes the motor patch's local food supply entirely.

Three independent 2,048-patch worlds at 200 simulated seconds gave:

| Seed | Living patches | Births / deaths | Within-body variation | Edge / core feeding | Regulatory genotypes |
| --- | ---: | ---: | ---: | ---: | ---: |
| 17 | 1,333 | 257 / 972 | 0.123 | 0.607 / 0.358 | 7 |
| 42 | 2,924 | 1,558 / 682 | 0.138 | 0.553 / 0.324 | 12 |
| 91 | 1,732 | 583 / 899 | 0.141 | 0.561 / 0.288 | 10 |

All retained at least three founder families, sustained late births/deaths and
contact interactions, and exchanged reserves. The sharing-disabled control had
zero flux; differentiation-disabled worlds kept one-third allocations. Mutation,
growth, uniform-founder and closed-resource controls also passed. The closed
resource ledger never gained nutrient equivalents beyond its tolerance.

These are individual stochastic trajectories. They demonstrate spatial functional
variation and a controlled sharing benefit, not selection for superior organism
anatomy across repeated evolutionary trials. Reproduction remains patch division;
connected components are measurements rather than persistent organism identities.

AddressSanitizer and UndefinedBehaviorSanitizer also passed the development and
ecology property tests. Leak detection was disabled because the command sandbox
uses tracing, which LeakSanitizer cannot run under.

Native input checks passed for L, all seven display modes, the mouseover checkbox,
fresh inspection after re-enabling, persistence across resets/presets, and the
expanded hover card and field guide at the minimum 960 by 680 window size.

### Developed-world desktop performance

RelWithDebInfo, native Vulkan on the RTX 3060 Ti, 1440 by 900, initial population
8,192 with 32,768-slot capacity, hover enabled with the pointer in the canvas.
Each run prepared five simulated minutes (`--warmup 36000`) before measuring
600 desktop frames; no other simulation was running during measurement.

| View | Population after preparation | Mean frame | Mean FPS | 95th-percentile frame |
| --- | ---: | ---: | ---: | ---: |
| Microscope | 6,540 | 8.41 ms | 118.9 | 31.46 ms |
| Nutrients | 5,712 | 8.37 ms | 119.5 | 31.74 ms |

These are independent trajectories, with approximately one simulation tick per
frame. Main-thread inspection handling averaged 0.030–0.034 ms, with body
classification on a worker. CPU wall time in the GPU frame call averaged
7.22–7.28 ms, including presentation waits of 3.53–3.60 ms and submission calls
of 3.58–3.61 ms. These are CPU measurements, not GPU timestamps. Average throughput
remains near the desktop's 120 Hz rate, while the roughly 31 ms tail still needs
frame-pacing work. Raw profiles are in `build/profile-development-*.log`.
