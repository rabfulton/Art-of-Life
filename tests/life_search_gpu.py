"""Check the developmental genetic search, portable checkpoints and ablation records."""
import csv
import math
from pathlib import Path
import subprocess
import sys
exe,directory=Path(sys.argv[1]),Path(sys.argv[2]);prefix=directory/'life-search-smoke'
r=subprocess.run([str(exe),'--evolve-life',str(prefix),'--generations','2','--population','4','--life-seconds','60','--seed','7'],capture_output=True,text=True,timeout=240)
if r.returncode==77:print(r.stderr);sys.exit(77)
assert r.returncode==0,r.stdout+r.stderr
trace=list(csv.DictReader(Path(str(prefix)+'-life-evolution.csv').open()))
assert len(trace)==2 and float(trace[1]['fitness'])>=float(trace[0]['fitness'])
assert all(math.isfinite(float(v)) for row in trace for v in row.values())
weights=Path(str(prefix)+'-best.aln').read_text().split()
assert weights[:6]==['ARTLIFE_CONTROLLER','1','12','4','12','12'] and len(weights[6:])==360
assert all(math.isfinite(float(v)) and abs(float(v))<=4 for v in weights[6:])
rows=list(csv.DictReader(Path(str(prefix)+'-life-validation.csv').open()))
assert len(rows)==27 and len({r['condition'] for r in rows})==9
assert all(math.isfinite(float(v)) for r in rows for k,v in r.items() if k!='condition')
assert all(int(r['successful'])==0 and int(r['buds'])==0 for r in rows if r['condition'] in ('no-budding','no-actuation'))
assert all(float(r['fitness'])==-1 for r in rows if int(r['saturated']))
print('PASS: developmental selection, elite retention, all-head bounded mutation, portable programs and matched held-out controls')
