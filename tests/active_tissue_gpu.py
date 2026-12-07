"""Measure sustained GPU dynamics, causal ablations, and feeding recovery.

These are statistical properties across seeds, not exact long-run trajectories.
Seed geometry is a diagnostic grouping, not a simulation organism identity.
"""
import csv
import statistics
import subprocess
import sys
from pathlib import Path

exe, directory = Path(sys.argv[1]), Path(sys.argv[2])


def run(preset, seed=42, name="active", extra=(), ticks=7200):
    path = directory / f"tissue-{preset}-{seed}-{name}.csv"
    result = subprocess.run([str(exe), "--headless", "--preset", preset, "--particles", "512",
                             "--seed", str(seed), "--ticks", str(ticks), "--trace", str(path),
                             *extra], capture_output=True, text=True)
    if result.returncode == 77:
        print(result.stderr)
        sys.exit(77)
    assert result.returncode == 0, result.stdout + result.stderr
    with path.open() as stream:
        rows = [{k: float(v) for k, v in row.items()} for row in csv.DictReader(stream)]
    assert len(rows) == ticks//120+1
    assert rows[-1]["tick"] == ticks
    assert all(0 <= r["energy"] <= 1 and 0 <= r["activity"] <= 1 for r in rows)
    return rows


def mean(rows, key):
    return statistics.mean(r[key] for r in rows)


def span(rows, key):
    return max(r[key] for r in rows)-min(r[key] for r in rows)


baseline = {}
for preset in ("protocells", "filaments"):
    for seed in (17, 42, 91):
        rows = run(preset, seed)
        late = [r for r in rows if r["seconds"] >= 30]
        print(f"{preset}/{seed}: late activity {mean(late,'activity'):.3f}, "
              f"activation span {span(late,'activator'):.3f}, radius span {span(late,'seed_radius'):.3f}, "
              f"deformation {mean(late,'seed_deformation_speed'):.3f}, "
              f"aspect {mean(late,'seed_aspect'):.2f}", flush=True)
        assert mean(late, "activity") > .15, "default body starved into inactivity"
        assert span(late, "activator") > .1, "chemistry settled after startup"
        assert span(late, "seed_radius") > .3, "body size stopped changing"
        assert mean(late, "seed_deformation_speed") > .1, "motion was only rigid translation"
        assert min(r["largest_body"] for r in late) >= 128, "no substantial connected body survived"
        if preset == "filaments":
            # Global covariance can be round for bent/looped filaments. In that
            # case require a substantially larger spatial extent than matched
            # polarity-disabled material, in addition to the connected-body and
            # sustained dynamics checks above. A compact ball cannot pass this
            # alternative merely by moving or rotating.
            if max(r["seed_aspect"] for r in late) <= 2:
                control = [r for r in run(preset, seed, name="isotropic-control", extra=("--no-polarity",)) if r["seconds"] >= 30]
                ratio = mean(late, "seed_radius")/mean(control, "seed_radius")
                print(f"{preset}/{seed}: round covariance, extent vs isotropic control {ratio:.2f}x", flush=True)
                assert ratio > 1.5, "filament lost both elongation and extended structure"
        if seed == 42:
            baseline[preset] = late

no_contraction = [r for r in run("protocells", name="no-contraction", extra=("--no-contraction",)) if r["seconds"] >= 30]
print(f"Protocell deformation: active {mean(baseline['protocells'],'seed_deformation_speed'):.3f}, "
      f"without contraction {mean(no_contraction,'seed_deformation_speed'):.3f}", flush=True)
assert mean(baseline["protocells"], "seed_deformation_speed") > mean(no_contraction, "seed_deformation_speed")*1.25

for preset in ("protocells", "filaments"):
    rows = run(preset, name="feeding-cycle", extra=("--feeding-cycle",), ticks=14400)
    depleted = [r for r in rows if 65 <= r["seconds"] < 80]
    recovered = [r for r in rows if r["seconds"] >= 105]
    print(f"{preset}: activity depleted {mean(depleted,'activity'):.3f}, "
          f"refed {mean(recovered,'activity'):.3f}", flush=True)
    assert mean(depleted, "activity") < .05, "work continued without fuel"
    assert mean(recovered, "activity") > mean(depleted, "activity")+.15, "feeding failed to restore activity"
    assert mean(recovered, "seed_deformation_speed") > mean(depleted, "seed_deformation_speed")+.3

print("PASS: sustained chemical and shape dynamics across three seeds, substantial bodies, "
      "contraction effect, starvation and recovery on the GPU")
