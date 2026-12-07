"""Run a small native evolutionary search and validate its saved programs/archive."""
import csv
import math
import subprocess
import sys
from pathlib import Path

exe,directory=Path(sys.argv[1]),Path(sys.argv[2]); prefix=directory/"evolution-smoke"
r=subprocess.run([str(exe),"--evolve",str(prefix),"--generations","2","--population","4","--seed","7"],capture_output=True,text=True)
if r.returncode==77: print(r.stderr);sys.exit(77)
assert r.returncode==0,r.stdout+r.stderr
rows=list(csv.DictReader(Path(str(prefix)+"-evolution.csv").open()))
assert len(rows)==2 and all(math.isfinite(float(v)) for row in rows for v in row.values())
assert float(rows[-1]["best_fitness"])>=float(rows[0]["best_fitness"])-.001
archive=list(csv.DictReader(Path(str(prefix)+"-archive.csv").open()))
assert 0<len(archive)<=16 and len({row["bin"] for row in archive})==len(archive)
for path in directory.glob("evolution-smoke-*.aln"):
    data=path.read_text().split(); assert data[:6]==["ARTLIFE_CONTROLLER","1","12","4","12","12"]
    assert len(data[6:])==360 and all(math.isfinite(float(v)) and abs(float(v))<=4 for v in data[6:])
assert len(list(csv.DictReader(Path(str(prefix)+"-validation.csv").open())))==4
print("PASS: native selection/mutation search, elite retention, bounded portable checkpoints and diversity archive")
