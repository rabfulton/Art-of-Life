"""Check emergent state and mechanism ablations using actual GPU readback."""
import csv
import math
from pathlib import Path
import subprocess
import sys

exe, output = Path(sys.argv[1]), Path(sys.argv[2])


def run(name, preset="protocells", ticks=600, extra=()):
    path = output / f"morph-{name}.csv"
    result = subprocess.run([str(exe), "--headless", "--particles", "512", "--seed", "42",
                             "--preset", preset, "--ticks", str(ticks), "--dump-state", str(path),
                             *extra], capture_output=True, text=True)
    if result.returncode == 77:
        print(result.stderr)
        sys.exit(77)
    assert result.returncode == 0, result.stdout + result.stderr
    with path.open() as stream:
        return [{key: float(value) for key, value in row.items()} for row in csv.DictReader(stream)]


def aspect(particles):
    # Diagnostic grouping by seed IDs only; the simulation has no such grouping.
    ratios = []
    for group in (0, 1):
        rows = [p for p in particles if int(p["id"]) // 256 == group]
        cx = sum(p["x"] for p in rows) / len(rows)
        cy = sum(p["y"] for p in rows) / len(rows)
        xx = sum((p["x"]-cx)**2 for p in rows) / len(rows)
        yy = sum((p["y"]-cy)**2 for p in rows) / len(rows)
        xy = sum((p["x"]-cx)*(p["y"]-cy) for p in rows) / len(rows)
        delta = math.hypot(xx-yy, 2*xy)
        ratios.append(math.sqrt((xx+yy+delta) / max(xx+yy-delta, 1e-6)))
    return sum(ratios) / len(ratios)


initial = run("initial", ticks=0)
grown = run("developed")
frozen = run("no-signals", extra=("--no-signals",))
assert len(grown) == len(initial) == 512
assert {p["id"] for p in grown} == {p["id"] for p in initial}
assert all(p["membrane"] == .5 and p["species"] == 0 for p in initial)
boundary = sum(p["membrane"] > .7 for p in grown)
interior = sum(p["membrane"] < .3 for p in grown)
assert boundary > 40 and interior > 40, (boundary, interior)
assert all(abs(p["activator"]-q["activator"]) < 1e-7 and abs(p["inhibitor"]-q["inhibitor"]) < 1e-7
           for p, q in zip(initial, frozen)), "signal ablation did not freeze chemistry"
motion_difference = sum(math.hypot(p["x"]-q["x"], p["y"]-q["y"]) for p, q in zip(grown, frozen)) / len(grown)
assert motion_difference > .05, "signals did not influence body mechanics"
filaments = run("filaments", preset="filaments", ticks=1200)
isotropic = run("no-polarity", preset="filaments", ticks=1200, extra=("--no-polarity",))
elongated, control = aspect(filaments), aspect(isotropic)
assert elongated > 2 and elongated > control * 1.5, (elongated, control)
wounded = run("wounded", ticks=600, extra=("--wound",))
assert 0 < len(wounded) < 512
assert {p["id"] for p in wounded} < {p["id"] for p in initial}
print(f"PASS: {boundary} boundary / {interior} interior; chemical mechanical effect {motion_difference:.3f} units; "
      f"aspect ratio {elongated:.2f} vs {control:.2f}; wound survivors {len(wounded)}")
