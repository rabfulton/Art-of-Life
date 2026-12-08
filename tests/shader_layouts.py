"""Check compiled SPIR-V against SDL's resource ABI without requiring a GPU.

In particular, HLSL Texture2D/SamplerState must become one combined sampled image
for SDL's Vulkan backend. spirv-val alone permits incompatible separate resources.
"""

from pathlib import Path
import struct
import sys


def reflect(path):
    raw = path.read_bytes()
    words = struct.unpack(f"<{len(raw) // 4}I", raw)
    assert words[0] == 0x07230203, f"{path}: invalid SPIR-V magic"
    decorations, types, variables, members = {}, {}, {}, {}
    cursor = 5
    while cursor < len(words):
        size, op = words[cursor] >> 16, words[cursor] & 0xFFFF
        assert size > 0 and cursor + size <= len(words), "invalid instruction"
        args = words[cursor + 1:cursor + size]
        if op == 71:  # OpDecorate
            decorations.setdefault(args[0], {})[args[1]] = args[2:]
        elif op == 72:  # OpMemberDecorate
            members[(args[0], args[1], args[2])] = args[3:]
        elif 19 <= op <= 33:  # OpType*
            types[args[0]] = (op, args[1:])
        elif op == 59:  # OpVariable
            variables[args[1]] = (args[0], args[2])
        cursor += size
    bindings = {}
    for var, (pointer_id, storage) in variables.items():
        deco = decorations.get(var, {})
        if 33 not in deco:  # Binding
            continue
        key = (deco[34][0], deco[33][0])  # DescriptorSet, Binding
        assert key not in bindings, f"{path.name}: overlapping binding {key}"
        pointer_op, pointer = types[pointer_id]
        assert pointer_op == 32
        pointee = pointer[1]
        kind, _ = types[pointee]
        if storage == 0 and kind == 27:  # UniformConstant, OpTypeSampledImage
            category = "sampler"
        elif storage == 2 and kind == 30:  # Uniform, OpTypeStruct
            category = "storage" if 3 in decorations.get(pointee, {}) else "uniform"
        else:
            raise AssertionError(f"{path.name}: unexpected resource kind {kind}/{storage}")
        bindings[key] = category
        if category == "uniform":
            offsets = sorted((member, value[0]) for (ty, member, dec), value in members.items()
                             if ty == pointee and dec == 35)
            expected = [0, 16, 32, 48, 112, 128, 144, 160, 176, 192, 208, 224, 240, 256, 272, 288] if path.name.endswith("comp.spv") else [0, 16, 32] if path.name=="composite.frag.spv" else [0, 16]
            assert [offset for _, offset in offsets] == expected, f"{path.name}: uniform row offsets {offsets}"
    return bindings, decorations


EXPECTED = {
    "clear.comp": {(1, 0): "storage", (1,1): "storage", (1,2): "storage", (2, 0): "uniform"},
    "index.comp": {(0, 0): "storage", (1, 0): "storage", (1, 1): "storage", (1,2): "storage", (1,3): "storage", (2, 0): "uniform"},
    "perceive.comp": {(0, 0): "storage", (0, 1): "storage", (0, 2): "storage", (0,3): "storage", (1, 0): "storage", (2, 0): "uniform"},
    "neural.comp": {(0,0): "storage", (0,1): "storage", (0,2): "storage", (0,3): "storage", (1,0): "storage", (2,0): "uniform"},
    "transport.comp": {(0,0): "storage", (0,1): "storage", (0,2): "storage", (0,3): "storage", (1,0): "storage", (2,0): "uniform"},
    "resources.comp": {(1, 0): "storage", (2, 0): "uniform"},
    "plants.comp": {(0,0): "storage", (1,0): "storage", (2,0): "uniform"},
    "demand.comp": {(0, 0): "storage", (1, 0): "storage", (2, 0): "uniform"},
    "allocate.comp": {(1, 0): "storage", (2,0): "uniform"},
    "simulate.comp": {(0,6): "storage", (0,5): "storage", (0, 0): "storage", (0, 1): "storage", (0, 2): "storage", (0, 3): "storage", (0, 4): "storage", (1, 0): "storage", (2, 0): "uniform"},
    "ecology_reset.comp": {(1,0): "storage", (1,1): "storage", (2,0): "uniform"},
    "ecology_classify.comp": {(1,0): "storage", (1,1): "storage", (1,2): "storage", (2,0): "uniform"},
    "ecology_scatter.comp": {(0,0): "storage", (1,0): "storage", (1,1): "storage", (2,0): "uniform"},
    "ecology_finish.comp": {(1,0): "storage", (2,0): "uniform"},
    "particles.vert": {(0, 0): "storage", (1, 0): "uniform"},
    "density.frag": {},
    "fullscreen.vert": {},
    "composite.frag": {(2, 0): "sampler", (2,1): "storage", (3, 0): "uniform"},
    "overlay.vert": {},
    "overlay.frag": {(2, 0): "sampler"},
}

root = Path(sys.argv[1])
for name, expected in EXPECTED.items():
    actual, decorations = reflect(root / f"{name}.spv")
    assert actual == expected, f"{name}: expected {expected}, got {actual}"
    if name in ("clear.comp", "index.comp", "simulate.comp"):
        assert any(deco.get(6)==(8,) for deco in decorations.values()), f"{name}: stable-ID entry stride must be 8"
    if name in ("clear.comp", "index.comp", "perceive.comp"):
        assert any(deco.get(6)==(16,) for deco in decorations.values()), f"{name}: social cell stride must be 16"
    if name in ("index.comp", "perceive.comp", "neural.comp", "transport.comp", "simulate.comp", "particles.vert"):
        strides = {deco[6][0] for deco in decorations.values() if 6 in deco}
        assert 320 in strides, f"{name}: particle stride must match sizeof(Particle) == 320"
        if name in ("perceive.comp", "transport.comp", "simulate.comp"):
            assert 48 in strides, f"{name}: perception stride must be 48"
    if name=="neural.comp":
        assert any(deco.get(6)==(1440,) for deco in decorations.values()), "controller program stride must be 1440"
    if name in ("resources.comp", "plants.comp", "demand.comp", "allocate.comp", "simulate.comp"):
        assert any(deco.get(6)==(48,) for deco in decorations.values()), f"{name}: resource cell stride must be 48"
print("PASS: SDL descriptor sets, combined samplers, constant-buffer offsets, particle strides")
