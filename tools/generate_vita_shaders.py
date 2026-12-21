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


def ds_sampling_fragment(text: str) -> str:
    """Opt-in fixed-grid lookup for the scanline prototype.

    DS texture coordinates have four fractional bits. The eight-float-epsilon
    allowance resolves accumulated interpolation error at exact integer ties;
    it is below one fixed-coordinate unit throughout the signed-16-bit domain.
    This does not implement DS integer perspective-factor interpolation.
    """
    if 'uniform int dsSampleGrid;' in text:return text
    declaration='uniform sampler2D myTexture;'
    if text.count(declaration)!=1:raise ValueError('Review the G3 texture sampler')
    text=text.replace(declaration,declaration+'\nuniform int dsSampleGrid;\nuniform vec2 dsTextureSize;')
    sample=re.search(r'vec4 texel = (texture2D|texture)\(myTexture, fragTexCoord\);',text)
    if not sample:raise ValueError('Review the G3 texture lookup')
    replacement='''vec2 sampleUV = fragTexCoord;
        if (dsSampleGrid != 0) {
            vec2 fixedUV = fragTexCoord * dsTextureSize * 16.0;
            vec2 errorAllowance = max(abs(fixedUV), vec2(1.0)) * 0.00000095367431640625;
            vec2 fixedSample = floor(fixedUV + errorAllowance);
            fixedSample -= 65536.0 * floor((fixedSample + vec2(32768.0)) / 65536.0);
            vec2 texelIndex = floor(fixedSample / 16.0);
            sampleUV = (texelIndex + vec2(0.5)) / dsTextureSize;
        }
        vec4 texel = '''+sample[1]+'''(myTexture, sampleUV);'''
    return text[:sample.start()]+replacement+text[sample.end():]


def ds_metadata_fragment(text: str) -> str:
    """Auxiliary visibility output, using original texture alpha and depth path."""
    if 'uniform int dsMetadataPass;' in text:return text
    declaration='uniform int useWBuffer;'
    marker='    if(shadedColor.a <= 0.0) discard;'
    if text.count(declaration)!=1 or text.count(marker)!=1:
        raise ValueError('Review the G3 metadata shader boundary')
    text=text.replace(declaration,declaration+'\nuniform int dsMetadataPass;')
    injected='''
    if(dsMetadataPass != 0) {
        if(dsMetadataPass == 2) {
            // Optional translucent depth writes do not replace opaque IDs.
            if(shadedColor.a >= 0.99999) discard;
            gl_FragColor = vec4(0.0);
        } else {
            if(shadedColor.a < 0.99999) discard;
            float code = floor(fragInColor.r * 255.0 + 0.5);
            float rowEdge = mod(floor(code / 64.0), 2.0);
            float leftEnd = floor(fragInColor.g * 512.0 + 0.5);
            float rightFirst = floor(fragInColor.b * 512.0 + 0.5);
            float pixelX = floor(gl_FragCoord.x);
            float edge = (rowEdge > 0.5 || pixelX < leftEnd || pixelX >= rightFirst) ? 1.0 : 0.0;
            gl_FragColor = vec4(mod(code, 64.0) / 255.0, edge, floor(code / 128.0), 1.0);
        }
        return;
    }
'''
    if 'out vec4 color;' in text:injected=injected.replace('gl_FragColor','color')
    return text.replace(marker,marker+injected)


def opacity_class_fragment(text: str) -> str:
    """Classify geometry opacity before fog; zero preserves the game program."""
    declaration='uniform int useWBuffer;';marker='    if(shadedColor.a <= 0.0) discard;'
    if text.count(declaration)!=1 or text.count(marker)!=1:raise ValueError('Review opacity classification boundary')
    return text.replace(declaration,declaration+'\nuniform int dsOpacityClass;').replace(marker,marker+'''
    if(dsOpacityClass == 1) { if(shadedColor.a < 0.99999) discard; }
    if(dsOpacityClass == 2) { if(shadedColor.a >= 0.99999) discard; }
''')


def pack_fog_uniforms(text: str) -> str:
    # Replace the 32-entry uniform arrays and 5-iteration binary search with a
    # 1-tap hardware GL_LINEAR 256x1 LUT texture (fogLutTex on GL_TEXTURE2) and
    # a single vec4 fogRange(firstZ, invSpan, 0, 0). On Vita's SGX543MP4+,
    # dynamic indexing into vec4[8] uniform arrays compiles to massive select
    # chains that tank foggy areas like Eterna Forest to ~5 FPS.
    decl_b = "uniform float fogDepthBoundary[32];"
    decl_d = "uniform float fogDensity[32];"
    if text.count(decl_b) != 1 or text.count(decl_d) != 1:
        raise ValueError("Review the G3 fog table declarations")
    text = text.replace(decl_b, "uniform sampler2D fogLutTex;")
    text = text.replace(decl_d, "uniform vec4 fogRange;")
    # Vertex coords were multiplied by clip W. The interpolated W cancels
    # perspective without relying on the Vita translator's fragment W.
    start = text.index("        float fog_maxdist")
    stop = text.index("        gl_FragColor = mix(shadedColor, fogColor, fogFactor);", start)
    return text[:start] + """        float depthNdc = coords.z / coords.w;
        float fogU = clamp((depthNdc - fogRange.x) * fogRange.y, 0.0, 1.0);
        float fogFactor = texture2D(fogLutTex, vec2(fogU * 0.99609375 + 0.001953125, 0.5)).r;
""" + text[stop:]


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
        text=pack_fog_uniforms(text)
        text=ds_sampling_fragment(text)
        text=ds_metadata_fragment(text)
        text=opacity_class_fragment(text)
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


def fixed_z_fragment(text: str) -> str:
    """The ordinary Z path uses raster depth; W-buffer draws keep their shader."""
    text, count = re.subn(
        r"    gl_FragDepth = useWBuffer != 0\n.*?: gl_FragCoord.z;\n", "", text, flags=re.S)
    if count != 1 or "gl_FragDepth" in text:
        raise ValueError("Review the original G3 explicit depth output")
    return text


def opaque_layer_vertex(text: str) -> str:
    """Carry clip W directly for the auxiliary path, before fragment reciprocals."""
    declaration='smooth out float opaqueClipW;' if '#version 330' in text or '#version 410' in text else 'varying float opaqueClipW;'
    if text.count('void main()')!=1:raise ValueError('Review opaque-layer vertex entry')
    text=text.replace('void main()',declaration+'\nvoid main()')
    if text.count('fragTexCoord =')!=1:raise ValueError('Review opaque-layer vertex varyings')
    return text.replace('    fragTexCoord =','    opaqueClipW = position.w;\n    fragTexCoord =')


def opaque_layer_fragment(text: str, w_mask=False) -> str:
    """Separate auxiliary program: retain nearest/next strictly deeper opaque RGB.

    It does not modify the normal game program. Geometry opacity is tested
    before fog, using the same original modulation/decal and sampling rules.
    The comparison uses the currently validated native 24-bit depth grid.
    """
    # This is a separate program; it never writes the parallel metadata map.
    branch='    if(dsMetadataPass != 0) {'
    if branch in text:
        begin=text.index(branch);end=text.index('{',begin)+1;depth=1
        while depth:
            depth+=(text[end]=='{')-(text[end]=='}');end+=1
        text=text[:begin]+text[end:]
    marker='    if(shadedColor.a <= 0.0) discard;'
    if text.count(marker)!=1:raise ValueError('Review opaque layer shading boundary')
    declaration='uniform int useWBuffer;'
    if text.count(declaration)!=1:raise ValueError('Review opaque layer uniforms')
    text=text.replace(declaration,declaration+'\nuniform int peelBehind;\nuniform sampler2D frontOpaqueDepth;')
    # A perspective varying of vertex W evaluates to 1/(interpolated 1/W).
    # It avoids another approximate fragment reciprocal, and gives the mask
    # and depth-output programs the same depth expression. Ordinary game
    # programs retain the original reciprocal implementation unchanged.
    # The sampled auxiliary grid is depth*2^24 (also used below for Z).
    # Clip W is in /4096 units, so this power-of-two conversion maps its
    # fixed-point value directly onto that grid without a rounded reciprocal
    # of 2^24-1. This is not an assertion of complete DS depth fidelity.
    w_depth='clamp(opaqueClipW * 0.000244140625, 0.0, 1.0)'
    if w_mask or 'gl_FragDepth' in text:
        varying='smooth in float opaqueClipW;' if '#version 330' in text or '#version 410' in text else 'varying float opaqueClipW;'
        text=text.replace('void main()',varying+'\nvoid main()')
    if 'gl_FragDepth' in text:
        original='clamp(4096.0 / (16777215.0 * gl_FragCoord.w), 0.0, 1.0)'
        if text.count(original)!=1:raise ValueError('Review opaque W depth expression')
        text=text.replace(original,w_depth)
    injected='''
    if(shadedColor.a < 0.99999) discard;
    if(peelBehind != 0) {
        float sampleDepth = @CURRENT_DEPTH@;
        float frontDepth = texture2D(frontOpaqueDepth, gl_FragCoord.xy / vec2(256.0,384.0)).r;
        float currentZ = min(16777215.0, floor(clamp(sampleDepth,0.0,1.0)*16777216.0));
        float frontZ = min(16777215.0, floor(clamp(frontDepth,0.0,1.0)*16777216.0));
        if(currentZ <= frontZ) discard;
    }
'''
    # Reuse the exact W output rather than evaluating its reciprocal twice.
    # The separate fixed-Z program never declares a fragment-depth output.
    current=w_depth if w_mask else ('gl_FragDepth' if 'gl_FragDepth' in text else 'gl_FragCoord.z')
    injected=injected.replace('@CURRENT_DEPTH@',current)
    if '#version 330' in text or '#version 410' in text:
        injected=injected.replace('texture2D(', 'texture(')
    return text.replace(marker,marker+injected)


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


def presentation_shader(native=False) -> str:
    text=(ROOT/'runtime/shaders/presentation_vita.glsl').read_text()
    if not native:return text
    text=text.replace('#version 130','').replace('varying vec2 fragTexCoord;','')
    text=re.sub(r'\bvec([234])\b',r'float\1',text).replace('texture2D(', 'tex2D(')
    text=text.replace('void main()','float4 main(float2 fragTexCoord : TEXCOORD0) : COLOR0')
    if text.count('gl_FragColor = result;')!=1:raise ValueError('Review presentation output')
    return text.replace('gl_FragColor = result;','return result;')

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
                native = native.replace("gl_FragColor = float4(rgb, outAlpha);", "return float4(rgb, outAlpha);")
                native = native.replace("gl_FragColor = float4(rgb, 1);", "return float4(rgb, 1);")
                native = native.replace("mod(", "Vitanum_mod(")
                native = "float Vitanum_mod(float x, float y) { return x - y * floor(x / y); }\n" + native
            cg_file = args.output.parent / f"{name}.cg"
            cg_file.parent.mkdir(parents=True, exist_ok=True)
            if not cg_file.is_file() or cg_file.read_text() != native:
                cg_file.write_text(native)
        content += f'const char *{variable} = R"vit({native})vit";\n'
        if name == "g3_vertex":
            content += f'const char *G3OpaqueLayerVertexShader = R"vit({opaque_layer_vertex(text)})vit";\n'
        if name == "g3_fragment":
            content += f'const char *G3ZFragmentShader = R"vit({fixed_z_fragment(text)})vit";\n'
            content += f'const char *G3OpaqueLayerFragmentShader = R"vit({opaque_layer_fragment(text)})vit";\n'
            content += f'const char *G3OpaqueLayerZFragmentShader = R"vit({opaque_layer_fragment(fixed_z_fragment(text))})vit";\n'
            content += f'const char *G3OpaqueLayerMaskFragmentShader = R"vit({opaque_layer_fragment(fixed_z_fragment(text),w_mask=True)})vit";\n'
        standalone = args.output.parent / f"{name}.{'vert' if name.endswith('vertex') else 'frag'}"
        standalone.parent.mkdir(parents=True, exist_ok=True)
        if not standalone.is_file() or standalone.read_text() != text:
            standalone.write_text(text)
    for name,file in (("G3PostVertexShader","g3_post_vertex.cg"),("G3EdgesFragmentShader","g3_edges.cg"),("G3ResolveFragmentShader","g3_resolve.cg")):
        shader=(ROOT/'runtime/shaders'/file).read_text()
        content+=f'const char *{name} = R"vit({shader})vit";\n'
    content+=f'const char *PresentationFragmentShader = R"vit({presentation_shader(native=True)})vit";\n'
    content += "}\n"
    if not args.output.is_file() or args.output.read_text() != content:
        args.output.write_text(content)
    print("Adapted all four original shader interfaces, affine varyings, and fixed sampler indices for VitaGL.")


if __name__ == "__main__":
    main()
