"""Verify black/slide backgrounds, defined contours, and translucent interiors."""
import struct
import subprocess
import sys
from pathlib import Path

exe, directory = Path(sys.argv[1]), Path(sys.argv[2])


def capture(theme):
    path = directory / f"appearance-{theme}.bmp"
    result = subprocess.run([str(exe), "--headless", "--preset", "protocells", "--particles", "256", "--ticks", "600",
                             "--no-active", "--zoom", "4", "--inspect-id", "0", "--theme", theme,
                             "--capture", str(path)], capture_output=True, text=True)
    if result.returncode == 77:
        print(result.stderr)
        sys.exit(77)
    assert result.returncode == 0, result.stdout + result.stderr
    data = path.read_bytes()
    offset = struct.unpack_from("<I", data, 10)[0]
    width, height = struct.unpack_from("<ii", data, 18)
    bits = struct.unpack_from("<H", data, 28)[0]
    pitch = ((width * bits + 31) // 32) * 4

    def pixel(x, y):
        row = abs(height)-1-y if height > 0 else y
        address = offset + row*pitch + x*(bits//8)
        return tuple(data[address:address+3])

    return pixel


for theme in ("dark", "light"):
    pixel = capture(theme)
    bg = pixel(310, 430)
    if theme == "dark":
        assert bg == (0, 0, 0), f"background is not black: {bg}"
    else:
        assert min(bg) > 220, f"slide background is not illuminated: {bg}"

    # Sample above the inspector card and reticle, through the upper body.
    contrast = [max(abs(a-b) for a,b in zip(pixel(x, 435),bg)) for x in range(320, 856)]
    peak = max(contrast)
    assert peak > 50, f"{theme}: no defined contour"
    edge = contrast.index(peak)
    onset = next(i for i,v in enumerate(contrast) if v > 4)
    assert edge-onset <= 4, f"{theme}: blurred contour spans {edge-onset} pixels"
    interior = max(abs(a-b) for a,b in zip(pixel(856,435),bg))
    assert interior < peak*.55, f"{theme}: interior is too opaque ({interior} vs rim {peak})"
    print(f"PASS: {theme}, contour rise {edge-onset} pixels, interior contrast {interior}, rim {peak}")
