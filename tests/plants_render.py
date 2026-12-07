"""Check actual plant rendering and consumer-only Density on the native GPU."""
import struct
import subprocess
import sys
from pathlib import Path

exe, directory = Path(sys.argv[1]), Path(sys.argv[2])
def capture(mode, visible=True, theme="dark"):
    path=directory/f"plant-render-{mode}-{visible}-{theme}.bmp"
    command=[str(exe),"--headless","--particles","1","--ticks","0","--preset","ecosystem",
             "--no-inspection","--view",mode,"--theme",theme,"--capture",str(path)]
    if not visible: command.append("--hide-plants")
    result=subprocess.run(command,capture_output=True,text=True)
    if result.returncode==77: print(result.stderr); sys.exit(77)
    assert result.returncode==0,result.stdout+result.stderr
    raw=path.read_bytes(); offset=struct.unpack_from("<I",raw,10)[0]
    width,height=struct.unpack_from("<ii",raw,18); bits=struct.unpack_from("<H",raw,28)[0]
    pitch=((width*bits+31)//32)*4; pixels=[]
    for y in range(170,710):
        row=abs(height)-1-y if height>0 else y
        for x in range(360,1200):
            i=offset+row*pitch+x*(bits//8)
            b,g,r=raw[i:i+3]; pixels.append((r,g,b))
    return pixels

for theme in ("dark","light"):
    shown=capture("microscope",True,theme); hidden=capture("microscope",False,theme)
    changed=sum(a!=b for a,b in zip(shown,hidden))
    plant_pixels=[a for a,b in zip(shown,hidden) if a!=b]
    assert changed>1000,(theme,"plant display missing",changed)
    if theme=="dark":
        bright=sum(max(p)>100 for p in plant_pixels)
        assert bright<len(plant_pixels)*.05,("plant backdrop dominates foreground",bright,len(plant_pixels))
    print(f"PASS: {theme} muted plant granules, {changed} changed pixels")
assert capture("density",True)==capture("density",False),"plant backdrop changed Density"
assert capture("nutrients",True)==capture("nutrients",False),"hiding backdrop hid plants from diagnostic map"
print("PASS: plant backdrop toggle, invariant consumer Density and always-visible food map")
