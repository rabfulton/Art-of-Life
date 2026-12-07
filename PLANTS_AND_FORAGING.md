# Growing food, grazing and visible consumer growth

This records the 0.6 checkpoint and its measurements. Current plant growth/spread
defaults are 0.08/0.02, with faster consumer motion and cyclic social pursuit; see
[PURSUIT_AND_REGROWTH.md](PURSUIT_AND_REGROWTH.md) for version 0.7.

The differentiation checkpoint is on `main` at `ce52e8c`. This milestone replaces
Ecosystem's directly replenished food with a growing plant layer and connects
grazing, resource storage, consumer biomass and physical size.

Version 0.6 implements the plant, grazing, foraging and size changes. Snapshots go
directly to `main`. Living-prey digestion remains a separate trophic interaction;
mechanical overlap is not reported as eating another organism.

## Plant biomass and minerals

The 64 by 40 periodic resource grid now stores separate mineral nutrients `N`,
living edible plant biomass `P`, and detritus. Nutrient capacity remains 2 per cell;
plant capacity is 8. A seeded, periodic patch pattern gives food varied initial
coverage independently of consumer placement. The arrangement repeats for the
same `--seed`.

After recycling/mineralization and external mineral input, a separate field pass
reads a completed old field and writes a second field buffer:

```text
Pspread = P + spread_rate * dt * (Pleft + Pright + Pup + Pdown - 4*P)
growth = min(N, 8-Pspread,
             plant_growth_rate * habitat_fertility * Pspread * (1-Pspread/8) * dt)
P = Pspread + growth
N -= growth
```

The default rates are 0.12 for spreading and 0.8 for growth per simulated second.
Spreading is conservative and uses a bounded positive stencil. Local multiplication
consumes existing minerals one-for-one, and slows near capacity. An entirely
extinct plant field stays extinct; neighboring surviving plants can colonize an
empty or grazed cell. Fixed-population presets retain their direct food field.

Grazing removes **plants**, not minerals. Demand is still fixed-point, with one
allocation fraction shared by consumers in a cell. There is no double spending
of the same plant resource. The field tracks actual external mineral input,
cumulative plant production and cumulative grazing separately from current
stocks. Recycling returns dead consumer material to detritus and then minerals.

G toggles external mineral input. Plants can continue using minerals already in
the soil and recycled material. `--no-feeding` therefore closes the external
resource input rather than immediately stopping all plant growth. Habitat light
and fertility are implicit fixed conditions; this is not a full photosynthesis
chemistry model. Units remain abstract resource equivalents.

## Foraging and physical growth

Ecosystem patches sample local edible concentration and food 48 world units away
in four directions. The differences provide a directional food signal even when
the immediate cell is empty. Hunger strengthens bounded angular steering, with
a default chemotaxis strength of 2.5. This can reverse an exactly opposite
heading; simply normalizing the previous vector sum could get stuck in that case.
All propulsion and active turning still require paid activity. `--no-chemotaxis`
provides the steering control.

After maintenance and work, consumers can grow above a retained reserve of 0.10,
previously 0.30. The default maximum growth rate rises from 0.075 to 0.12 biomass
units per second. Growth still spends reserves one-for-one, has no free material
source, and stops when the budget is insufficient. Reproduction continues to
split existing biomass and reserves and pay the division cost.

The short-range mechanical contact parameter now scales with patch biomass:

```text
beta = 0.22 * sqrt((biomass_i + biomass_j)/2)
```

This complements the existing mass-weighted pressure and rendered radius
proportional to square root of biomass. Fed material therefore changes physical
spacing as it gains mass, rather than only changing a colour or particle count.
The maximum interaction radius and spatial index remain unchanged.

## Viewing and measuring

P, or the **Plants** button, toggles the plant backdrop. Green granules are stable,
irregularly placed visual samples of the biomass field; their area scales with
food concentration. They are not independently simulated plant particles. A small
neighborhood of samples avoids a visible drawing lattice and supports periodic
seams. Dark and transmitted-stain themes both show them.

Q always shows plants and remains, including when the backdrop is hidden. Density
remains a consumer-only view with its existing transfer function. Other display
modes retain their meanings.

Hover now reports sampled food, actual intake and growth per simulated second,
plus connected-body biomass, radius, intake and growth. Radius is a mass-weighted
radius of gyration in world units, rather than the outer contour radius. Geometric
components can split or merge; their identities are not persistent organisms.
Very large components spanning half a world period have ambiguous unwrapping.

State CSVs add intake, growth, sampled food and alignment to the sensed food
gradient. Time series add plant stocks/production, grazing, consumer intake/growth,
growing-patch count, food alignment and mean body radius. Intake/growth/transport
diagnostics belong to the pre-division patch; newborns start those counters at
zero so a birth does not duplicate the tick's recorded work.

The native capture below shows a one-minute Ecosystem run with 6,703 living
patches; the default capacity is 32,768.

![Growing plants and consumer bodies in the microscope view](docs/images/plant-ecosystem.png)

```sh
./build/bin/artlife
./build/bin/artlife --view nutrients
./build/bin/artlife --hide-plants
./build/bin/artlife --no-plant-growth
./build/bin/artlife --no-plant-spread
./build/bin/artlife --no-chemotaxis
./build/bin/artlife --no-growth
./build/bin/artlife --plant-growth 0.8 --plant-spread 0.12 --growth-reserve 0.1
./build/bin/artlife --headless --particles 2048 --ticks 24000 --trace garden.csv --dump-state consumers.csv
./build/bin/artlife --self-test-plants --capture build/fed-body.bmp
```

The final command also writes `build/fed-body-control.bmp` at the same camera and
magnification. The controlled experiment disables signals, movement and operating
costs to isolate food conversion and mechanical expansion; it is deliberately
more favorable than the default competitive ecosystem.

## Evidence and limits

Native Vulkan validation uses the RTX 3060 Ti, driver 615.71.09. All 43 regression
checks passed across the multi-seed ecosystem script and the remaining CTest
group. The new shader, resource layout and plant-render checks also passed after
the final granule refinement. AddressSanitizer/UndefinedBehaviorSanitizer passed
the plant, development, ecology and inspection property checks (leak detection is
disabled under the traced command sandbox).

Tests cover repeatable patchy seeding; nutrient-funded plant growth; conservative
spreading and periodic contacts; extinction; grazing and regrowth; short and
32-tick CPU/GPU comparisons; reserve/headroom budgets; and functional controls.
The worst reported plant reference component error was approximately 0.0000064.
Plant backdrop tests cover both themes, identical Density with the backdrop on
and off, and a food map that remains visible when the backdrop is disabled.

In the controlled food-seeking test, a patch initially facing away from a nearby
food band consumed 0.531 resource units over ten simulated seconds. Its matched
steering-disabled control consumed zero. The final X positions were about 330
and 136 respectively, from the same initial X of 240.

After settling the same 64-patch body and resetting reserves to 0.12, a food-rich
30-second growth experiment produced:

| Quantity | Growth disabled | Growth enabled |
| --- | ---: | ---: |
| Living patches | 64 | 256 |
| Total biomass | 38.4 | 491.5 |
| Radius of gyration | 5.65 | 27.04 |

The growing body remained fully connected and reached its 256-slot experimental
capacity. Actual intake, remaining reserves, biomass gain and paid division costs
balanced within tolerance. This demonstrates food-funded physical expansion, not
just a larger drawing radius.

![Native matched growth experiment at the same magnification](docs/images/fed-growth-comparison.png)

Three independent 2,048-patch worlds at 200 simulated seconds gave:

| Seed | Living patches | Total biomass | Births / deaths | Regulatory genotypes |
| --- | ---: | ---: | ---: | ---: |
| 17 | 8,192 | 9,134.8 | 8,494 / 2,350 | 38 |
| 42 | 8,079 | 9,283.0 | 8,621 / 2,590 | 39 |
| 91 | 8,110 | 8,940.6 | 8,901 / 2,839 | 34 |

Initial biomass was 1,843.2 in each run; their experimental capacity was 8,192.
All retained at least three founder families, sustained late births and deaths,
local interactions, functional variation and reserve exchange. Mutation/growth/
sharing/differentiation and uniform-DNA controls passed. With external input
disabled, minerals + plants + detritus + consumer biomass + stored reserves never
increased beyond the per-sample tolerance.

These are stochastic trajectories, not replicated demonstrations of evolved
fitness. World biomass can increase while the average component gets smaller
through fragmentation and division. The separate controlled experiment is what
establishes the physical size response to feeding. Plants remain a field without
plant genomes or individually tracked plant bodies. Consumers still do not
digest living prey.

Native desktop checks passed for H and its checkbox, fresh inspection after
re-enabling, reset/preset preference persistence, all seven views, the P button
and shortcut, invariant Density and food-map rendering, and the expanded card
and field guide at 960 by 680. Both microscope themes were captured and checked.

## Developed-world desktop performance

RelWithDebInfo, native Vulkan on the RTX 3060 Ti (615.71.09), 1440 by 900, hover
enabled with the pointer inside the canvas and the plant backdrop enabled.
Initial population is 8,192, capacity 32,768; each independent run prepares
36,000 ticks (five simulated minutes) before measuring 600 desktop frames.

| View | Population after preparation | Mean frame | Mean FPS | 95th-percentile frame |
| --- | ---: | ---: | ---: | ---: |
| Microscope, final irregular granules | 9,647 | 8.39 ms | 119.2 | 32.66 ms |
| Nutrients | 9,436 | 8.37 ms | 119.5 | 31.09 ms |

Actual advancement averaged approximately one simulation tick per frame.
Main-thread inspection handling averaged 0.037–0.050 ms; body classification runs
on a worker. CPU wall time inside the GPU frame call averaged 7.22 ms, including
presentation waits and driver submission. These are CPU measurements, not GPU
timestamps. The roughly 31–33 ms tail remains a frame-pacing limitation despite
average throughput near the desktop's 120 Hz rate. Raw output is in
`build/profile-plants-developed-{microscope,nutrients}.log`.

The packed layouts are now 112 bytes per particle, 48 per perception record and
48 per resource cell. Simulation uniforms occupy 256 bytes. CPU assertions and
compiled SPIR-V reflection validate the offsets, strides and resource bindings.
There is no per-tick particle download in the interactive simulation.
