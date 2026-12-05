#!/usr/bin/env python3
"""Adapt the original shader interfaces to VitaGL's legacy GLSL translator."""

import argparse
import hashlib
from pathlib import Path
import re


ROOT = Path(__file__).resolve().parents[1]
SHADERS = {
    "G3VertexShader": "g3_vertex", "G3FragmentShader": "g3_fragment",
    "G2VertexShader": "g2_vertex", "G2FragmentShader": "g2_fragment",
}


def adapt(text: str, name: str) -> str:
    match = re.fullmatch(r'\s*R""\((.*)\)""\s*', text, re.S)
    if not match:
        raise ValueError(f"Unexpected original shader wrapper: {name}")
    text = match[1].replace("#version 410 core", "#version 130")
    text = re.sub(r"layout\s*\(location\s*=\s*\d+\)\s*in\b", "attribute", text)
    text = re.sub(r"\b(?:smooth|noperspective)\s+(?:in|out)\b", "varying", text)
    if name.endswith("fragment"):
        if text.count("out vec4 color;") != 1:
            raise ValueError(f"Review the original fragment output: {name}")
        text = text.replace("out vec4 color;", "")
        text = re.sub(r"\bcolor\b", "gl_FragColor", text)
        text = re.sub(r"\btexture\(", "texture2D(", text)
    if name == "g3_vertex":
        original = "coords = vec4(position.x, position.y, position.z, 1.0);"
        if text.count(original) != 1:
            raise ValueError("Review the original affine coordinate output")
        text = text.replace(original, original + "\n    coords *= position.w;")
    if name == "g3_fragment":
        # A regular varying interpolates (value/W) / (1/W). Multiplying the
        # vertex value by W and fragment value by gl_FragCoord.w recovers the
        # original noperspective screen/depth coordinates exactly.
        text = re.sub(r"\bcoords\.", "affineCoords.", text)
        text = text.replace("void main()\n{", "void main()\n{\n    vec4 affineCoords = coords * gl_FragCoord.w;")
    if name == "g2_fragment":
        # Metadata channels carry nonnegative byte values. Explicit rounding
        # avoids a fractional result surviving a native round instruction and
        # then truncating during the integer conversion used for bit masks.
        text = text.replace("round(", "Vitanum_round(")
        text = text.replace("void main()", "float Vitanum_round(float value) { return floor(value + 0.5); }\nvoid main()")
        # Vita's texture samplers require constant indices. Keep the original
        # priority and effect math; select each sampler through a fixed branch.
        # VitaGL assigns only the first sampler in glUniform1iv. Separate
        # uniforms let each original layer retain its own texture unit.
        text = re.sub(r"uniform sampler2D (bg|obj)Texture\[[45]\];", lambda m:
            "\n".join(f"uniform sampler2D {m[1]}Texture{i};" for i in range(4)), text)
        helpers = ""
        for kind in ("bg", "obj"):
            helpers += f"vec4 Vitanum_{kind}Sample(int index, vec2 uv) {{\n"
            for index in range(4):
                helpers += f"    if(index == {index}) return texture2D({kind}Texture{index}, uv);\n"
            helpers += "    return vec4(0.0);\n}\n"
        text = text.replace("void main()", helpers + "\nvoid main()")
        text = text.replace("texture2D(bgTexture[bg], uv)", "Vitanum_bgSample(bg, uv)")
        text = text.replace("texture2D(objTexture[i], fragTexCoord)", "Vitanum_objSample(i, fragTexCoord)")
        for kind in ("bgOrder", "bgPriorities"):
            declaration = f"uniform int {kind}[4];"
            if text.count(declaration) != 1:
                raise ValueError(f"Review the original composition uniform {kind}")
            scalar = "\n".join(f"uniform int {kind}{i};" for i in range(4))
            select = f"int Vitanum_{kind}(int index) {{\n"
            for index in range(3):
                select += f"    if(index == {index}) return {kind}{index};\n"
            select += f"    return {kind}3;\n}}\n"
            text = text.replace(declaration, scalar)
            text = text.replace("void main()", select + "\nvoid main()")
            text = re.sub(rf"{kind}\[([^\]]+)\]", rf"Vitanum_{kind}(\1)", text)
        fields = [
            (r"\(\(dispcnt >> 15\) & 1\)", "Vitanum_bits(dispcnt, 15, 1)"),
            (r"\(\(winout >> \(inside \? 8 : 0\)\) & 63\)", "Vitanum_bits(winout, inside ? 8 : 0, 6)"),
            (r"\(windowMask & 32\)", "Vitanum_bits(windowMask, 5, 1)"),
            (r"\(windowMask & 16\)", "Vitanum_bits(windowMask, 4, 1)"),
            (r"\(windowMask & \(1 << bg\)\)", "Vitanum_bits(windowMask, bg, 1)"),
            (r"\(bldcnt >> 6\) & 3", "Vitanum_bits(bldcnt, 6, 2)"),
            (r"\(bldcnt & \(1 << frontLayer\)\)", "Vitanum_bits(bldcnt, frontLayer, 1)"),
            (r"\(bldcnt & \(1 << \(8 \+ backLayer\)\)\)", "Vitanum_bits(bldcnt, 8 + backLayer, 1)"),
            (r"\(bldalpha >> 8\) & 31", "Vitanum_bits(bldalpha, 8, 5)"),
            (r"bldalpha & 31", "Vitanum_bits(bldalpha, 0, 5)"),
            (r"bldy & 31", "Vitanum_bits(bldy, 0, 5)"),
        ]
        for pattern, replacement in fields:
            text, count = re.subn(pattern, replacement, text)
            if count != 1:
                raise ValueError(f"Review the original composition bit field: {pattern}")
        text = text.replace("void main()", "int Vitanum_bits(int value, int shift, int width) { return int(mod(floor(float(value) / exp2(float(shift))), exp2(float(width)))); }\nvoid main()")
    if re.search(r"\b(layout|smooth|noperspective)\b", re.sub(r"//[^\n]*", "", text)):
        raise ValueError(f"Unadapted desktop interface in {name}")
    return text


# The straight-line compositor reproduces this exact original. Review it and
# rerun tools/check_vita_compositor.py whenever the original changes.
ORIGINAL_G2_FRAGMENT_SHA256 = "9179ca7e3e60b51c488f22496cf3fbab9b5b78bb9a33ee7d1eab63a1330d8546"
COMPOSITOR = ROOT / "runtime/shaders/g2_compositor_vita.glsl"


def vita_compositor() -> str:
    original = ROOT / "engine/subprojects/libntr/libraries/sim/src/shaders/g2_fragment.glsl"
    if hashlib.sha256(original.read_bytes()).hexdigest() != ORIGINAL_G2_FRAGMENT_SHA256:
        raise ValueError("The original G2 compositor changed; review runtime/shaders/g2_compositor_vita.glsl")
    text = COMPOSITOR.read_text().replace("\r\n", "\n")
    steps = ""
    for k in range(4):
        steps += f"""    // Priority step {k} (back to front): an OBJ above this BG, then the BG.
    bg = bgOrder{k};
    insertObj = !objDrawn && objPriority > Vitanum_select(bg, bgPriorities0, bgPriorities1, bgPriorities2, bgPriorities3);
    take = insertObj && obj.a > 0.0;
    back = take ? front : back;
    backLayer = take ? frontLayer : backLayer;
    front = take ? obj : front;
    frontLayer = take ? 4.0 : frontLayer;
    objDrawn = objDrawn || insertObj;
    pixel = Vitanum_selectColor(bg, s0, s1, s2, s3);
    take = Vitanum_bit(windowMask, Vitanum_pow2(bg)) > 0.5 && pixel.a > 0.0;
    back = take ? front : back;
    backLayer = take ? frontLayer : backLayer;
    front = take ? pixel : front;
    frontLayer = take ? bg : frontLayer;
"""
    if text.count("@UNROLLED_PRIORITY_STEPS@\n") != 1:
        raise ValueError("Review the compositor priority-step placeholder")
    return text.replace("@UNROLLED_PRIORITY_STEPS@\n", steps)

def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    source = ROOT / "engine/subprojects/libntr/libraries/sim/src/shaders"
    content = '#include <simulator/sim_shaders.hpp>\nnamespace SIM {\n'
    for variable, name in SHADERS.items():
        text = adapt((source / f"{name}.glsl").read_text(), name)
        native = text
        if name == "g2_fragment":
            # The adapted original stays available as the reference program;
            # the native build uses the equivalent straight-line compositor.
            native = vita_compositor()
            compositor_file = args.output.parent / "g2_compositor_vita.frag"
            if not compositor_file.is_file() or compositor_file.read_text() != native:
                compositor_file.write_text(native)
        if name.startswith("g2_"):
            native = native.replace("#version 130", "")
            native = re.sub(r"attribute vec[23] (position|texCoord);", "", native)
            native = re.sub(r"varying vec2 fragTexCoord;", "", native)
            native = re.sub(r"\bvec([234])\b", r"float\1", native)
            native = native.replace("texture2D(", "tex2D(")
            native = re.sub(r"\.t\b", ".y", native)
            if name.endswith("vertex"):
                native = native.replace("void main()", "void main(float3 position : POSITION, float2 texCoord : TEXCOORD0, out float4 nativePosition : POSITION, out float2 fragTexCoord : TEXCOORD0)")
                native = native.replace("gl_Position", "nativePosition")
            else:
                native = native.replace("void main()", "float4 main(float2 fragTexCoord : TEXCOORD0) : COLOR0")
                native = native.replace("gl_FragColor = float4(rgb, 1);", "return float4(rgb, 1);")
                native = native.replace("mod(", "Vitanum_mod(")
                native = "float Vitanum_mod(float x, float y) { return x - y * floor(x / y); }\n" + native
            cg_file = args.output.parent / f"{name}.cg"
            cg_file.parent.mkdir(parents=True, exist_ok=True)
            if not cg_file.is_file() or cg_file.read_text() != native:
                cg_file.write_text(native)
        content += f'const char *{variable} = R"vit({native})vit";\n'
        standalone = args.output.parent / f"{name}.{'vert' if name.endswith('vertex') else 'frag'}"
        standalone.parent.mkdir(parents=True, exist_ok=True)
        if not standalone.is_file() or standalone.read_text() != text:
            standalone.write_text(text)
    content += "}\n"
    if not args.output.is_file() or args.output.read_text() != content:
        args.output.write_text(content)
    print("Adapted all four original shader interfaces, affine varyings, and fixed sampler indices for VitaGL.")


if __name__ == "__main__":
    main()
