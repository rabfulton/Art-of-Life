"""New DNA must arise from mutation, not from adding more preselected founders."""
import csv
import subprocess
import sys
from pathlib import Path

exe, directory = Path(sys.argv[1]), Path(sys.argv[2])
for mutation in (True, False):
    path = directory / f"heredity-{'mutable' if mutation else 'fixed'}.csv"
    command = [str(exe), "--headless", "--preset", "ecosystem", "--particles", "2048",
               "--uniform-founders", "--ticks", "12000", "--trace", str(path)]
    if not mutation:
        command.append("--no-mutations")
    result = subprocess.run(command, capture_output=True, text=True)
    if result.returncode == 77:
        print(result.stderr)
        sys.exit(77)
    assert result.returncode == 0, result.stdout + result.stderr
    with path.open() as stream:
        rows = [{k: float(v) for k, v in r.items()} for r in csv.DictReader(stream)]
    assert rows[0]["genotypes"] == 1
    assert rows[-1]["births"] > 0 and rows[-1]["max_generation"] > 0
    if mutation:
        assert rows[-1]["genotypes"] > 1 and rows[-1]["mutations"] > 0
    else:
        assert all(r["genotypes"] == 1 and r["mutations"] == 0 for r in rows)
    print(f"PASS: {'mutable' if mutation else 'fixed'} DNA, {rows[-1]['genotypes']:.0f} living genotypes, "
          f"{rows[-1]['births']:.0f} births")
