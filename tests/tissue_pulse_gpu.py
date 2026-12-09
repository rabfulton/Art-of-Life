"""Resolve the old chemical motor cycle above Nyquist and check the causal control."""
import csv
import statistics
import subprocess
import sys
from pathlib import Path
exe,directory=Path(sys.argv[1]),Path(sys.argv[2])
def measure(name,extra):
    trace=directory/f"pulse-regression-{name}.csv"
    r=subprocess.run([str(exe),"--headless","--preset","tissue","--particles","1024","--ticks","6000",
        "--no-growth","--trace-every","6","--trace",str(trace),*extra],capture_output=True,text=True,timeout=90)
    if r.returncode==77: print(r.stderr);sys.exit(77)
    assert r.returncode==0,r.stdout+r.stderr
    rows=list(csv.DictReader(trace.open()))
    assert len(rows)==1001 and max(abs(float(b['seconds'])-float(a['seconds'])-.05) for a,b in zip(rows,rows[1:]))<1e-4
    rows=[r for r in rows if float(r['seconds'])>=10]
    speed=[float(r['mean_speed']) for r in rows];cv=statistics.pstdev(speed)/statistics.mean(speed)
    activation=[float(r['activator']) for r in rows]
    print(name,"speed CV",cv,"activation range",min(activation),max(activation),flush=True)
    return cv,activation
normal,a=measure("default",[])
legacy,old=measure("legacy",["--oscillatory-tissue"])
quiet,_=measure("legacy-no-signals",["--oscillatory-tissue","--no-signals"])
neural,_=measure("neural",["--neural"])
assert normal<.2 and neural<.2 and quiet<.2
assert legacy>.4 and legacy>3*normal and legacy>3*quiet
assert max(old)-min(old)>.9 and max(a)-min(a)<.1
print("PASS: resolved legacy activation cycle, signaling ablation and steady paid Tissue/neural propulsion")
