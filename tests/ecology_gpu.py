"""Exercise open-world growth, heritable variation, interaction and food budgets.

Long-run assertions are statistical across founder placements, not exact paths.
"""
import csv
import math
import subprocess
import sys
from pathlib import Path

exe, directory = Path(sys.argv[1]), Path(sys.argv[2])


def run(name, seed=42, ticks=24000, extra=()):
    trace = directory / f"ecosystem-{name}.csv"
    state = directory / f"ecosystem-{name}-state.csv"
    result = subprocess.run([str(exe), "--headless", "--preset", "ecosystem", "--particles", "2048",
                             "--seed", str(seed), "--ticks", str(ticks), "--trace", str(trace),
                             "--dump-state", str(state), *extra], capture_output=True, text=True)
    if result.returncode == 77:
        print(result.stderr)
        sys.exit(77)
    assert result.returncode == 0, result.stdout + result.stderr
    with trace.open() as stream:
        rows = [{k: float(v) for k, v in r.items()} for r in csv.DictReader(stream)]
    with state.open() as stream:
        particles = list(csv.DictReader(stream))
    ids = [int(p["id"]) for p in particles]
    assert len(ids) == len(set(ids)) == int(rows[-1]["population"])
    assert all(0 < float(p["biomass"]) <= 2.001 and 0 <= float(p["energy"]) <= 1 for p in particles)
    assert all(0 <= float(p["feeding_effort"]) <= 1 and 0 <= float(p["movement_effort"]) <= 1 and
               abs(float(p["feeding_effort"])+float(p["movement_effort"])+float(p["support_effort"])-1)<2e-6
               for p in particles), "functional investment exceeded the shared effort budget"
    for p in particles:
        if int(p["generation"]):
            assert int(p["parent_id"]) < int(p["id"]), "ancestry lost parent-before-child ordering"
    assert all(math.isfinite(x) for r in rows for x in r.values())
    assert all(r["population"] == sum(r[f"lineage_{i}"] for i in range(1, 5)) for r in rows)
    assert all(r["population"] == 2048 + r["births"]-r["deaths"] for r in rows)
    assert all(r["population"] <= 8192 for r in rows)
    return rows


baseline = {}
for seed in (17, 42, 91):
    rows = run(f"seed-{seed}", seed)
    final = rows[-1]
    late = [r for r in rows if r["seconds"] >= 140]
    print(f"seed {seed}: population {final['population']:.0f}, births {final['births']:.0f}, "
          f"deaths {final['deaths']:.0f}, genotypes {final['genotypes']:.0f}, "
          f"generation {final['max_generation']:.0f}, peak contacts {max(r['cross_family_contacts'] for r in rows):.0f}", flush=True)
    assert final["births"] > 30 and final["deaths"] > 30
    assert final["births"]-late[0]["births"] > 1, "births stopped after startup"
    assert final["deaths"]-late[0]["deaths"] > 1, "turnover stopped after startup"
    assert final["mutations"] > 0 and final["genotypes"] >= 8 and final["max_generation"] >= 2
    assert sum(final[f"lineage_{i}"] > 0 for i in range(1, 5)) >= 3, "founder diversity collapsed"
    assert max(r["cross_family_contacts"] for r in rows) > 0, "families never interacted locally"
    assert sum(r["within_body_variation"] for r in late)/len(late) > .025, "local roles failed to vary within connected bodies"
    assert sum(r["edge_feeding"]-r["core_feeding"] for r in late)/len(late) > .08, "feeding failed to specialize towards exposed tissue"
    assert max(r["mean_abs_flux"] for r in late) > .0001, "connected tissue did not exchange reserves"
    assert final["regulatory_genotypes"] > 1, "regulatory inheritance produced no living variation"
    print(f"  within-body variation {final['within_body_variation']:.3f}, "
          f"edge/core feeding {final['edge_feeding']:.3f}/{final['core_feeding']:.3f}, "
          f"regulatory genotypes {final['regulatory_genotypes']:.0f}", flush=True)
    baseline[seed] = rows

frozen = run("no-mutations", ticks=12000, extra=("--no-mutations",))
assert frozen[-1]["mutations"] == 0 and frozen[-1]["genotypes"] <= 4
assert frozen[-1]["births"] > 0, "mutation ablation disabled reproduction"
no_growth = run("no-growth", ticks=12000, extra=("--no-growth",))
assert no_growth[-1]["births"] == 0 and no_growth[-1]["biomass"] <= no_growth[0]["biomass"]+.01
closed = run("closed", ticks=12000, extra=("--no-feeding",))
def resource(r):
    return r["field_fuel"]+r["field_plants"]+r["detritus"]+r["biomass"]+r["energy"]*r["population"]
assert all(r["injected"] == 0 for r in closed)
assert all(resource(b) <= resource(a)+.01 for a, b in zip(closed, closed[1:])), "closed ecosystem created nutrient equivalents"
assert closed[-1]["births"] < baseline[42][100]["births"], "food input did not affect reproduction"
assert max(r["detritus"] for r in closed) > 0, "mortality did not recycle material"
no_roles = run("no-differentiation", ticks=12000, extra=("--no-differentiation",))
assert all(abs(r["feeding_effort"]-1/3)<1e-6 and abs(r["movement_effort"]-1/3)<1e-6 and
           r["within_body_variation"] < .002 for r in no_roles), "neutral-effort control developed specialization"
no_sharing = run("no-sharing", ticks=12000, extra=("--no-sharing",))
assert all(r["mean_abs_flux"] == 0 for r in no_sharing), "sharing-disabled control exchanged reserves"
print("PASS: multi-seed coexistence, functional differentiation and local exchange, continued births/deaths, ancestry, mutation/growth/development ablations, closed nutrient budget")
