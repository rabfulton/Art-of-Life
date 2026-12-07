"""Check resource starvation and its causal effect in the actual GPU model."""
import csv
from pathlib import Path
import statistics
import subprocess
import sys

exe, directory = Path(sys.argv[1]), Path(sys.argv[2])


def run(name, extra):
    path = directory / f"energy-{name}.csv"
    result = subprocess.run([str(exe), "--headless", "--preset", "protocells", "--particles", "512", "--ticks", "600",
                             "--initial-energy", "0", "--dump-state", str(path), *extra], capture_output=True, text=True)
    if result.returncode == 77:
        print(result.stderr)
        sys.exit(77)
    assert result.returncode == 0, result.stdout + result.stderr
    with path.open() as stream:
        rows = [{k: float(v) for k, v in r.items()} for r in csv.DictReader(stream)]
    assert len(rows) == 512 and len({r["id"] for r in rows}) == 512
    assert all(0 <= r["energy"] <= 1 and 0 <= r["activity"] <= 1 for r in rows)
    return rows


starved = run("starved", ["--no-feeding"])
fed = run("fed", [])
control = run("control", ["--no-feeding", "--no-energy"])
starved_work = statistics.mean(r["activity"] for r in starved)
fed_work = statistics.mean(r["activity"] for r in fed)
assert starved_work < .15, starved_work
assert fed_work > starved_work + .05, (fed_work, starved_work)
assert all(r["activity"] == 1 and r["energy"] == 0 for r in control), "energy ablation did not disable the budget"
chemical_difference = statistics.mean(abs(a["activator"]-b["activator"])+abs(a["inhibitor"]-b["inhibitor"])
                                      for a,b in zip(control,starved))
assert chemical_difference > .03, chemical_difference
print(f"PASS: paid activity {starved_work:.3f} without feeding, {fed_work:.3f} fed; energy ablation restores activity")
