"""Exercise controller loading, inheritance, disabling and closed nutrient budgets."""
import csv
import math
import subprocess
import sys
from pathlib import Path

exe,directory,controller=Path(sys.argv[1]),Path(sys.argv[2]),Path(sys.argv[3])
def run(name,extra,ticks=7200):
    trace=directory/f"neural-{name}.csv"; state=directory/f"neural-{name}-state.csv"
    r=subprocess.run([str(exe),"--headless","--preset","tissue","--particles","512","--ticks",str(ticks),
        "--trace",str(trace),"--dump-state",str(state),*extra],capture_output=True,text=True)
    if r.returncode==77: print(r.stderr);sys.exit(77)
    assert r.returncode==0,r.stdout+r.stderr
    rows=list(csv.DictReader(trace.open())); cells=list(csv.DictReader(state.open()))
    assert all(math.isfinite(float(v)) for row in rows for v in row.values())
    assert all(int(row["population"])==512+int(row["births"])-int(row["deaths"]) for row in rows)
    for p in cells:
        assert 0<=int(p["neural_tick"])<6 and 0<=float(p["neural_paid"])<=.00201
        assert all(abs(float(p[f"{name}_{i}"]))<=1.00001 for name in ("memory","action","neural_role") for i in range(4))
    return rows,cells

rows,cells=run("programs",["--controller",str(controller),"--controller",str(controller)])
assert set(int(p["controller"]) for p in cells)=={0,1}
assert float(rows[-1]["neural_cells"])==float(rows[-1]["population"])
index={int(p["id"]):p for p in cells}
for p in cells:
    parent=index.get(int(p["parent_id"]))
    if parent: assert parent["controller"]==p["controller"],"somatic division changed its inherited program"
assert float(rows[-1]["births"])>0
assert max(float(row["neural_paid"]) for row in rows)>0

disabled,off=run("disabled",["--neural","--no-neural"],1200)
assert all(float(row["neural_cells"])==0 and float(row["neural_paid"])==0 for row in disabled)
assert all(float(p["neural_paid"])==0 for p in off)

closed,_=run("closed",["--neural","--no-feeding"],12000)
def nutrient(row):
    return sum(float(row[k]) for k in ("field_fuel","field_plants","detritus","biomass"))+float(row["energy"])*float(row["population"])
assert all(float(row["injected"])==0 for row in closed)
assert all(nutrient(b)<=nutrient(a)+.02 for a,b in zip(closed,closed[1:])),"neural control created nutrient equivalents"
print("PASS: shared loaded programs, faithful somatic inheritance, neural disabling and closed nutrient ledger")

# Validate a living developed culture with the deployed program, not merely
# the small isolated navigation task used during evolution.
path=directory/'neural-developed.csv'
r=subprocess.run([str(exe),'--headless','--neural','--particles','8192','--ticks','36000','--trace',str(path)],capture_output=True,text=True)
if r.returncode==77: print(r.stderr);sys.exit(77)
assert r.returncode==0,r.stdout+r.stderr
rows=list(csv.DictReader(path.open())); final=rows[-1]
assert float(final['population'])>100 and float(final['neural_cells'])==float(final['population'])
assert float(final['activity'])>.4 and float(final['neural_paid'])>.0005
late=[r for r in rows if float(r['seconds'])>=200]
assert float(final['births'])>float(late[0]['births'])
print('PASS: developed neural Tissue:',{k:final[k] for k in ['population','births','deaths','activity','neural_paid','neural_memory']})
