"""Exercise actual offscreen GPU rendering; inspect uncompressed BMP pixels.

Use a sparse world so a broken reconstruction cannot hide behind dense coverage.
Ignore UI pixels when checking the simulation, and test each display mode.
"""
from pathlib import Path
import struct
import subprocess
import sys

exe, output_dir = Path(sys.argv[1]), Path(sys.argv[2])
signatures = []
for mode in ("microscope", "particles", "density", "regulation", "energy", "roles"):
    path = output_dir / f"smoke-{mode}.bmp"
    result = subprocess.run([str(exe), "--headless", "--particles", "1024", "--ticks", "8",
                             "--preset", "membranes",
                             "--view", mode, "--capture", str(path)], capture_output=True, text=True)
    if result.returncode == 77:
        print(result.stderr)
        sys.exit(77)
    assert result.returncode == 0, result.stdout + result.stderr
    data = path.read_bytes()
    assert data[:2] == b"BM", "capture is not a BMP"
    offset = struct.unpack_from("<I", data, 10)[0]
    width, height = struct.unpack_from("<ii", data, 18)
    bits = struct.unpack_from("<H", data, 28)[0]
    assert width == 1440 and abs(height) == 900 and bits in (24, 32), "unexpected capture layout"
    pitch = ((width * bits + 31) // 32) * 4
    pixels = []
    # Central canvas, away from controls and scale bar.
    for y in range(170, 710):
        row = abs(height) - 1 - y if height > 0 else y
        for x in range(360, 1200):
            address = offset + row * pitch + x * (bits // 8)
            pixels.append(tuple(data[address:address+3]))
    bright = sum(min(p) < 210 and max(p)-min(p)>14 for p in pixels) if mode=="microscope" else sum(max(p)>35 for p in pixels)
    assert bright > 1000, f"{mode}: simulation image appears blank ({bright} visible pixels)"
    assert bright < len(pixels) * 0.8, f"{mode}: simulation image appears saturated"
    signatures.append(hash(bytes(channel for p in pixels for channel in p)))
    print(f"PASS: {mode}, {bright} visible canvas pixels")
assert len(set(signatures)) == 6, "view modes produced identical simulation images"
