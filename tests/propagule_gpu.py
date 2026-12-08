"""Check inherited developmental lineages, reproduction controls and resource accounting."""
import collections
import csv
import math
import subprocess
import sys
from pathlib import Path

exe, directory = Path(sys.argv[1]), Path(sys.argv[2])
def run(name, extra=(), ticks=28800, seed=42):
    trace=directory/f"propagules-{name}.csv"; state=directory/f"propagules-{name}-state.csv"
    result=subprocess.run([str(exe),"--headless","--propagules","--particles","512","--capacity","8192",
        "--seed",str(seed),"--ticks",str(ticks),"--trace",str(trace),"--dump-state",str(state),*extra],
        capture_output=True,text=True,timeout=150)
    if result.returncode==77: print(result.stderr); sys.exit(77)
    assert result.returncode==0,result.stdout+result.stderr
    rows=list(csv.DictReader(trace.open())); cells=list(csv.DictReader(state.open()))
    index={int(c["id"]):c for c in cells}; groups=collections.defaultdict(list)
    assert len(index)==len(cells)
    for row in rows:
        assert all(math.isfinite(float(v)) for v in row.values())
        assert int(row["population"])==512+int(row["births"])-int(row["deaths"])
        assert int(row["population"])<=8192
        assert int(row["fertile_cells"])<=64+int(row["propagules"])
        assert int(row["mutations"])<=int(row["propagules"]),"somatic growth mutated developmental DNA"
    for c in cells:
        organism=int(c["organism_id"]); groups[organism].append(c)
        assert organism<=int(c["id"])
        if int(c["organism_generation"]): assert int(c["organism_parent"])<organism
        for slot in range(8):
            q=index.get(int(c[f"bond_{slot}"]))
            if q: assert q["organism_id"]==c["organism_id"],"structural attachment crossed a developmental lineage"
        parent=index.get(int(c["parent_id"]))
        if parent: assert parent["controller"]==c["controller"],"reproduction changed its controller program"
    for group in groups.values():
        assert sum(int(c["germline"]) for c in group)<=1,"somatic division duplicated the germline"
        assert len({(c["genome"],c["regulatory_genome"],c["controller"],c["organism_parent"],c["organism_generation"]) for c in group})==1
    final=rows[-1]
    assert int(final["organism_lineages"])==len(groups)
    assert int(final["largest_organism"])==max(map(len,groups.values()),default=0)
    return rows,cells

for seed in (17,42,91):
    rows,cells=run(str(seed),seed=seed)
    final=rows[-1]
    assert int(final["propagules"])>0 and int(final["developed_offspring"])>0
    assert int(final["max_organism_generation"])>=2
    print("seed",seed,{k:final[k] for k in ("population","propagules","organism_lineages","fertile_cells","max_organism_generation","developed_offspring")},flush=True)

rows,cells=run("disabled",["--no-budding"],12000)
assert all(int(r["propagules"])==0 and int(r["mutations"])==0 for r in rows)
assert all(int(c["organism_generation"])==0 for c in cells)
rows,_=run("no-growth",["--no-growth"],7200)
assert all(int(r["births"])==0 and int(r["propagules"])==0 for r in rows)
rows,_=run("closed",["--no-feeding"],12000)
def nutrient(row):
    return sum(float(row[k]) for k in ("field_fuel","field_plants","detritus","biomass"))+float(row["energy"])*float(row["population"])
assert all(float(r["injected"])==0 for r in rows)
assert all(nutrient(b)<=nutrient(a)+.03 for a,b in zip(rows,rows[1:])),"budding created nutrient equivalents"
print("PASS: multiseed developmental inheritance, descendant development/reproduction, no-budding/no-growth controls and closed nutrient ledger")
