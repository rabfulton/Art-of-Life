# Funded propagules and developmental lineages (0.10)

This document records the 0.10 baseline. Version 0.11 removes the shared chemical
motor throttle and adds developmental selection and a mixed controller library;
see [LOCAL_CONTROL_AND_SELECTION.md](LOCAL_CONTROL_AND_SELECTION.md).

Tissue can now release a detached, single-cell offspring that inherits its neural
program and mechanical/regulatory DNA. The offspring develops by the existing
local growth and connection rules. A lineage can therefore pass through a small
reproductive bottleneck, build tissue and reproduce again.

This is an optional mode. Ecosystem (6), ordinary Tissue (7) and the navigation
search remain useful comparisons. Founder anatomy and the germline rule are
constructed; this milestone does not establish evolved body plans or faithful
copying of an adult shape.

## Explore

```sh
./build/bin/artlife --propagules --particles 512 --capacity 8192
./build/bin/artlife --propagules --particles 512 --founder-size 1 --capacity 8192
./build/bin/artlife --propagules --particles 512 --no-budding --capacity 8192
./build/bin/artlife --propagules --particles 512 --no-neural --capacity 8192
./build/bin/artlife --self-test-propagules --capture build/lifecycle
```

`--propagules` selects Tissue and its neural controller, starting with eight-cell
founders instead of the ordinary 128-cell constructed trees. `--particles` still
means total initial cells, and `--capacity` remains a hard allocation limit.
`--founder-size 1..128` sets the initial cohort size. A single-cell founder avoids
prescribing an initial adult tree; later shape follows the existing local growth
rule, not an evolved developmental grammar.

**O** / **Budding** enables/disables new propagules in Tissue. Enabling it in a
legacy world activates the lineage lifecycle; disabling budding retains its
faithful somatic inheritance and lineage-limited reserve sharing. Existing buds
continue living and growing. R reseeds with the current settings; selecting an
environment restores its startup configuration. Enabling the mode mid-run retains
earlier somatic mutations; reseed for a fresh, genetically uniform founder cohort.
U still controls neural activity
and B controls structural forces. The default maturation/cooldown period is 45
simulated seconds; `--bud-period 5..300` permits controlled experiments.

The sidebar reports total cell births/deaths and buds separately. Hover shows
whether a cell is germline or somatic, its reproductive wait or developmental age,
and its developmental lineage ID, parent lineage and generation. The lower half
of the card still describes the actual connected component. Developmental
ancestry and physical connectedness can differ after a fracture.

## Reproduction and its budget

Each founder cohort has one germline cell. Somatic division retains the mother's
germline state and produces a somatic daughter, so it never duplicates a
reproductive cell. If that cell dies, its remaining somatic lineage is sterile;
there is no automatic replacement or body-wide reproductive coordinator.

A bud requires all of:

- Enabled budding and a positive growth rate.
- Germline age and time since the previous bud at least the configured period.
- Local biomass at least 1.8, reserves at least 0.85, paid activity at least 0.8.
- A free particle slot and available stable identity.

Reproduction has priority over ordinary somatic division when eligible, including
at a three-connection germline cell. It splits maternal biomass equally and pays
**0.12 reserve units** before splitting the remaining reserves equally. Ordinary
somatic division still costs 0.04. Rejected capacity requests leave maternal
biomass/reserves untouched. Both births use the existing GPU ticket allocation;
no per-tick population download or CPU birth placement is added.

The daughter is placed locally, eight world units from the mother along the
existing local growth direction. Equal and opposite four-unit displacements
preserve the equal-mass pair centre, including at periodic seams. Both inherit
the existing velocity. No new structural connection joins them; maternal
connections remain, and physical interactions can subsequently deform or break
them. Placement is a discrete division primitive, rather than a simulated
membrane pinch-off. The reserve fee accounts for it abstractly.

The offspring starts with a fresh developmental lineage ID, its maternal lineage
as parent, and one higher lineage generation. Its own germline age/cooldown,
chemical state, effort allocation, tension, structural links and neural memory/
action cache reset to juvenile defaults. It inherits the neural program index
faithfully; the shared weight table remains immutable. A new program executes on
the next tick and must fund its work normally.

Somatic daughters inherit the current developed state and the same lineage,
program and DNA. In lifecycle mode, the existing bounded gene mutation occurs
**only at propagule birth**, in either the mechanical or regulatory genome.
The configured mutation probability still applies. Neural weights do not mutate
inside the habitat; their evolutionary search remains a separate laboratory.
The loaded program library is shared across maternal and offspring tissue.

Reserve sharing in lifecycle mode is limited to cells of the same developmental
lineage and founder family. An adjacent offspring cannot receive free maternal
reserves after the initial split. Environmental food allocation, plant recovery,
maintenance, work and recycling keep their existing budgets. There is no new
food source. Disabling mineral input can stop further reproduction after local
stores are depleted.

## Measurements and controls

State CSVs append `organism_id`, `organism_parent`, `organism_generation`,
`germline`, `organism_age` and `bud_clock`. These identify developmental lineages,
not a claim that every lineage remains a single connected organism.

Time-series CSVs append total `propagules`, living `organism_lineages`,
`fertile_cells`, `max_organism_generation`, `largest_organism` (living cells sharing
an ID), and `developed_offspring` (non-founder IDs with at least four living
cells). The last quantity measures multicellular development, not shape quality
or adaptive superiority. Dead or sterile lineages can lose cells, and counts do
not imply each bud succeeded.

The GPU experiment compares paid/disabled/underfunded/cooling/starved/capacity
and periodic-seam cases with the CPU model, then exercises simultaneous buds and
a multigeneration growth arena. The fertile arena explicitly supplies minerals
to support plant recovery. Its no-budding control still grows somatic tissue.
Normal-habitat tests use three seeds, examine gene/program consistency and one
germline per lineage, compare no-budding/no-growth controls, and check a closed
nutrient ledger. CPU tests additionally check developmental resets, mutation
boundaries and lineage-limited transport.

## Observed normal-habitat run

One native RTX 3060 Ti validation run used 512 initial cells in eight-cell
cohorts, capacity 8,192, the included neural program and 240 simulated seconds:

| Seed | Living cells | Buds released | Living lineages | Highest offspring generation | Offspring lineages with >=4 cells |
| --- | ---: | ---: | ---: | ---: | ---: |
| 17 | 6,378 | 314 | 372 | 5 | 75 |
| 42 | 6,578 | 342 | 402 | 4 | 77 |
| 91 | 6,495 | 342 | 402 | 4 | 84 |

The [recorded measurements](docs/experiments/lifecycle.csv) include births,
deaths, mutations, fertile cells and paid activity. The three runs retained
365–393 fertile cells and accumulated 27–40 reproductive gene mutations. Tissue
within each lineage retained a single inherited DNA/program combination. Exact
GPU trajectories can vary with floating-point neighbour accumulation order.

![Population, funded buds and descendant development](docs/images/developmental-lifecycles.png)

This demonstrates repeated funded reproduction and multicellular development in
these habitats. It does not measure adaptive benefit over a matched alternative,
select for a complex body plan, or establish arbitrary-habitat robustness.
The constructed germline policy is part of the model, not an evolved discovery.

## Implementation

Particle state is now **320 bytes**, adding 32 bytes for developmental ancestry
and clocks. Shared neural programs remain 1,440 bytes and perception/proposals/
resource cells remain 48 bytes. Simulation uniforms are 304 bytes. Ecology
statistics remain 64 bytes; a previously reserved counter records propagules.
Shader reflection checks the new stride and uniform row. No new compute dispatch
is needed: existing classification and birth passes handle the lifecycle.

Small bitmap labels now align to pixel boundaries, preventing dropped rows in
one-pixel-scale button text. Resource-map legend swatches match the muted sage,
slate and umber palette.

The next evolutionary experiment should select inherited programs for successful
multicellular offspring across varied habitats, compare against no-budding and
sensing controls, and test whether acquired body structure improves reproductive
success. Enlarging the network alone would not answer that question.

## Native validation

All **56 CTest checks passed**, run in batches on the NVIDIA GeForce RTX 3060 Ti
(driver 615.71.09). The suite includes the existing environments and navigation
search, CPU/GPU lifecycle comparisons, three normal habitat seeds and closed
resource accounting. All eleven CPU model tests also passed AddressSanitizer/
UndefinedBehaviorSanitizer with leak detection disabled for the tracing environment.

Native interaction at 960 by 680 verified O and the Budding button, retained
settings after R, U/B controls, stepping, preset changes, the mouseover preference,
ancestry/role hover information and the expanded Info guide. Small bitmap button
labels were visually checked after alignment to whole pixels.

Optimized RelWithDebInfo desktop profiles used 600 frames, a 1440 by 900 window,
microscope view and mouseover enabled. Developed worlds received 36,000 warmup
ticks (five simulated minutes); both started with 8,192 cells and 32,768 slots.

| World | Living cells after warmup | Mean frame | Approx. FPS | 95th percentile |
| --- | ---: | ---: | ---: | ---: |
| Lifecycle Tissue, initial | 8,192 | 8.39 ms | 119 | 32.11 ms |
| Lifecycle Tissue, developed | 5,980 | 8.36 ms | 120 | 31.99 ms |
| Default Ecosystem, developed | 2,314 | 8.34 ms | 120 | 31.63 ms |

These are desktop wall-clock frame timings. Recording/submission/presentation
measurements are CPU-side, not GPU timestamp queries. The roughly 32 ms tail
still permits uneven frames; mean FPS does not establish uniform presentation.
This is one machine and workload, not a portability or population-scale guarantee.
