#!/usr/bin/env python3
"""
Project VITAnum — Authentic 2x2 (64x64) NieR: Replicant Village Builder (Native Platinum DS)
Faithful 1:1 recreation of NieR: Replicant's Village inside Pokemon Platinum's 3D DS engine:
  - Seamless 2x2 Platinum Map Matrix (4 streamed 32x32 chunks, ZERO loading screens):
      * NW (0,0) [global x=96..127,  z=832..863]: Northern Plains Rampart Gate, NW River Gorge &
        Waterfall, Cliffside 3D Waterwheel, West half of Central Fountain Plaza + Ruined Brick Arches
      * NE (1,0) [global x=128..159, z=832..863]: East half of Fountain Meadow + Devola,
        Twin Hillside Staircases, NE Hill Ridge (+2Y) topped by Popola's Monumental Red-Brick Library!
      * SW (0,1) [global x=96..127,  z=864..895]: North-South Stone Arch Bridge over River ->
        North-South Stone Shopping District Promenade (Tavern, Florist, Grocer, Weapon/Item shops)
        overlooking the Wide Sparkling Lake/River Basin (I) -> Southern Plains Rampart Gate!
      * SE (1,1) [global x=128..159, z=864..895]: Nier & Yonah's House + 3-Row Lunar Tear Garden,
        Winding Pale Dirt Eastern Road -> Weathered Sandstone Eastern Gate, Lv.50 Wild Tall Grass
        Meadow (Shade Shuppet & Lunar Tear Roselia), and Secluded Lunar Tear Shrine (+1Y)!
  - True NieR: Replicant Sun-Bleached Warm Palette (native DS 4bpp pixel art, RGB555-graded):
      * Sun-washed sage/olive meadows + pale dusty sandstone footpaths + warm limestone cliffs
      * Rounded deciduous leafy oak trees (exact Game Freak 4-quad `tree2_01`)
      * Warm re-paletted native Game Freak 3D MapProps (funsui Fountain, t4_h01/t5_s02/c2_h01a
        European cottages/shops, t5_o01 Ancient Shrine, animated t1_door1 Library door)
      * Properly sculpted low-poly DS 3D geometry for NieR's signature landmarks:
        - Open multi-segment curved weathered red-brick ruined arches framing the Fountain
        - Popola's monumental terracotta red-brick Library with recessed tall blind arches,
          central arched entrance & clerestory window, and mossy flat terraced roof
        - Weathered sandstone Northern/Eastern/Southern rampart walls & archways
        - Cliffside turning 3D wooden Waterwheel beside the NW waterfall
"""
import os
import sys
import math
import struct
import random
import numpy as np
from PIL import Image

TOOLS_DIR = os.path.dirname(os.path.abspath(__file__))
if TOOLS_DIR not in sys.path:
    sys.path.insert(0, TOOLS_DIR)

import compile_custom_map_ds as ccmd
import build_replicant_village_native as brv

SRC_ASSETS = r"K:\Platinum Vita\local-data\platinum\assets"
PLAT_TEX   = r"C:\Users\Sophie\.gemini\antigravity\brain\e0076fe5-d0ee-437b-9b22-05a99382bd6a\scratch\plat_tex"

ATTR_WALK  = 0x0000
ATTR_SOLID = 0x8000
ATTR_GRASS = 0x0002
ATTR_WATER = 0x8010
BASE_Y     = 1.0   # Matches Twinleaf/Route 201 native chunk altitude


# =============================================================================
# 1. RGB555 Palette Warm-Grading (Preserves 100% Native DS Pixel Art Shading!)
# =============================================================================
def remap_rgb555_palette(pal_bytes: bytes, fn) -> bytes:
    out = bytearray(pal_bytes)
    n = len(out) // 2
    for i in range(n):
        v = struct.unpack_from("<H", out, i * 2)[0]
        r = (v & 31) / 31.0
        g = ((v >> 5) & 31) / 31.0
        b = ((v >> 10) & 31) / 31.0
        nr, ng, nb = fn(r, g, b, i)
        r5 = max(0, min(31, int(round(nr * 31.0))))
        g5 = max(0, min(31, int(round(ng * 31.0))))
        b5 = max(0, min(31, int(round(nb * 31.0))))
        struct.pack_into("<H", out, i * 2, r5 | (g5 << 5) | (b5 << 10))
    return bytes(out)


def grade_nier_grass(r, g, b, idx):
    """Shift neon Sinnoh lime-green -> sun-washed NieR Replicant warm sage/olive meadow."""
    if g > r * 1.05 and g > b * 1.05:
        # Warm sun-bleached olive meadow green (bright & airy, zero neon acid green!)
        lum = 0.299 * r + 0.587 * g + 0.114 * b
        nr = min(1.0, r * 0.72 + lum * 0.42 + 0.04)
        ng = min(1.0, g * 0.84 + lum * 0.18 + 0.01)
        nb = min(1.0, b * 0.62 + lum * 0.24)
        return nr, ng, nb
    # Dirt / sandy / rock accents inside border palettes -> warm dusty cream-tan
    return min(1.0, r * 0.96 + 0.04), min(1.0, g * 0.94 + 0.03), min(1.0, b * 0.88 + 0.02)


def grade_nier_cliff(r, g, b, idx):
    """Shift dark brown Sinnoh cliff -> sun-bleached NieR pale ochre/limestone grassy slope."""
    if g > r * 1.04 and g > b * 1.04:
        return grade_nier_grass(r, g, b, idx)
    lum = 0.299 * r + 0.587 * g + 0.114 * b
    return min(1.0, lum * 1.08 + 0.12), min(1.0, lum * 1.03 + 0.10), min(1.0, lum * 0.86 + 0.06)


def grade_nier_cobble(r, g, b, idx):
    """Shift cool grey cobble -> warm weathered cream sandstone paving."""
    if g > r * 1.08 and g > b * 1.08:
        return grade_nier_grass(r, g, b, idx)
    lum = 0.299 * r + 0.587 * g + 0.114 * b
    return min(1.0, lum * 1.05 + 0.06), min(1.0, lum * 1.01 + 0.04), min(1.0, lum * 0.88 + 0.01)


def grade_nier_oak_tree(r, g, b, idx):
    """Warm Mediterranean olive-green oak canopy + warm weathered bark."""
    if g > r * 1.03 and g > b * 1.05:
        return min(1.0, r * 0.92 + 0.05), min(1.0, g * 0.94 + 0.02), min(1.0, b * 0.80 + 0.01)
    return min(1.0, r * 1.04), min(1.0, g * 0.98), min(1.0, b * 0.88)


def grade_nier_warm_stone(r, g, b, idx):
    """Warm cream sandstone for Fountain (c1_fun1), Shrine (t5_o01), and shops."""
    lum = 0.299 * r + 0.587 * g + 0.114 * b
    # Keep water/sky blues intact if strongly blue
    if b > r * 1.25 and b > g * 1.05:
        return r, g, b
    return min(1.0, r * 0.55 + lum * 0.52 + 0.07), min(1.0, g * 0.55 + lum * 0.48 + 0.05), min(1.0, b * 0.45 + lum * 0.42 + 0.01)


def grade_nier_cottage(r, g, b, idx):
    """Warm Mediterranean cream plaster & terracotta roofs for village shops & Nier's House!"""
    # Keep warm browns/reds rich terracotta, brighten dark cool slate/blue roofs into warm terracotta/stone
    if b > r * 1.15 and b > g * 1.05:
        lum = 0.299 * r + 0.587 * g + 0.114 * b
        return min(1.0, lum * 1.20 + 0.14), min(1.0, lum * 0.78 + 0.06), min(1.0, lum * 0.58 + 0.03)
    return min(1.0, r * 1.08 + 0.05), min(1.0, g * 1.00 + 0.03), min(1.0, b * 0.88 + 0.01)


# =============================================================================
# 2. Five Crisp DS 4bpp Native-Density Textures for NieR Signature Architecture
# =============================================================================
def make_nier_arch_textures():
    """
    Build 5 crisp 16x16 / 32x32 4bpp DS pixel-art textures matching Platinum's exact texel scale:
      - nr_brick     (32x32): Weathered NieR terracotta red-brick masonry
      - nr_archtrim  (32x32): Terracotta brick + warm cream sandstone cornice/arch trim
      - nr_mossroof  (16x16): Mossy olive-green & weathered stone flat Library/arch top
      - nr_rampart   (32x32): Warm cream sandstone village rampart wall w/ dark arched windows
      - nr_wood      (16x16): Warm rustic timber planks & spokes (Waterwheel, garden fence, doors)
    """
    rng = random.Random(1224)

    # 1. Weathered NieR terracotta red-brick masonry (32x32)
    brick = np.zeros((32, 32, 4), dtype=np.uint8)
    brick[:, :, 3] = 255
    mortar = (138, 92, 68)
    shades = [(186, 102, 72), (174, 92, 64), (196, 114, 80), (162, 84, 58), (182, 108, 76)]
    brick[:, :, :3] = mortar
    for row in range(8):
        y0 = row * 4
        x_off = (row % 2) * 4
        for col in range(4):
            x0 = (col * 8 + x_off) % 32
            c = shades[(row * 3 + col * 5 + rng.randint(0, 2)) % len(shades)]
            for dy in range(1, 4):
                for dx in range(1, 8):
                    xx = (x0 + dx) % 32
                    # Slight highlight on top brick edge, shadow on bottom edge
                    dr = 10 if dy == 1 else (-10 if dy == 3 else 0)
                    brick[y0 + dy, xx, :3] = (
                        max(0, min(255, c[0] + dr)),
                        max(0, min(255, c[1] + dr)),
                        max(0, min(255, c[2] + dr)),
                    )
    # Subtle weathered moss flecks near top edge (row 0)
    for x in (2, 3, 4, 13, 14, 24, 25, 26):
        brick[0:2, x, :3] = (128, 146, 86)

    # 2. Terracotta brick + recessed blind arch & cream stone trim for Popola's Library facade (32x32)
    lib_arch = brick.copy()
    stone_hi = (212, 186, 146)
    stone_md = (182, 156, 118)
    stone_dk = (128, 102, 76)
    recess   = (136, 74, 54)
    recess_dk = (104, 56, 42)
    # Top sandstone cornice band
    lib_arch[0:3, :, :3] = stone_hi
    lib_arch[3:4, :, :3] = stone_dk
    # Recessed tall arched niche in center (x=6..26, y=7..30)
    cx = 16.0
    for y in range(6, 30):
        for x in range(5, 27):
            if y < 14:
                dist = math.hypot(x - cx, (y - 14) * 1.15)
                if dist <= 8.2:
                    lib_arch[y, x, :3] = recess_dk if dist > 6.5 else recess
                elif dist <= 10.2:
                    lib_arch[y, x, :3] = stone_md if y % 2 == 0 else stone_hi
            else:
                if 8 <= x <= 24:
                    lib_arch[y, x, :3] = recess_dk if (x in (8, 9) or y == 29) else recess
                elif x in (6, 7, 25, 26):
                    lib_arch[y, x, :3] = stone_md
    # Stone plinth at bottom
    lib_arch[30:32, :, :3] = stone_dk

    # 3. Mossy weathered stone flat roof top (16x16)
    moss = np.zeros((16, 16, 4), dtype=np.uint8)
    moss[:, :, 3] = 255
    for y in range(16):
        for x in range(16):
            if (x + y) % 5 == 0 or (x in (0, 1, 14, 15) and y % 2 == 0):
                moss[y, x, :3] = (142, 160, 94)
            elif (x * 3 + y * 7) % 4 == 0:
                moss[y, x, :3] = (126, 146, 82)
            else:
                moss[y, x, :3] = (156, 170, 104)
    moss[0, :, :3] = (182, 156, 118)
    moss[15, :, :3] = (118, 128, 76)

    # 4. Weathered sandstone rampart wall with arched windows along top (exact Image 2 Northern/Eastern Gates!)
    ramp = np.zeros((32, 32, 4), dtype=np.uint8)
    ramp[:, :, 3] = 255
    ramp[:, :, :3] = (178, 164, 134)
    # Stone ashlar courses
    for y in range(0, 32, 4):
        ramp[y, :, :3] = (146, 132, 106)
        xoff = (y // 4 % 2) * 4
        for x in range(xoff, 32, 8):
            ramp[y:min(32, y + 4), x, :3] = (146, 132, 106)
    # Top cornice
    ramp[0:2, :, :3] = (204, 190, 158)
    ramp[2:3, :, :3] = (128, 116, 92)
    # Row of 3 small dark arched parapet windows along upper wall (y=5..12)
    for wx in (5, 15, 25):
        ramp[6:12, wx:wx + 3, :3] = (68, 60, 48)
        ramp[5, wx + 1, :3] = (68, 60, 48)
        ramp[12, wx:wx + 3, :3] = (196, 182, 148)
    # Bottom weathered moss/shadow plinth
    ramp[28:32, :, :3] = (126, 118, 92)

    # 5. Rustic dark-oak weathered timber (16x16) for Waterwheel, bridge trims, garden fencing, tilled soil
    wood = np.zeros((16, 16, 4), dtype=np.uint8)
    wood[:, :, 3] = 255
    for y in range(16):
        c = (138, 98, 64) if y % 4 != 0 else (98, 66, 42)
        wood[y, :, :3] = c
    for y in range(16):
        for x in range(16):
            if (x + y * 3) % 7 == 0:
                wood[y, x, :3] = (118, 82, 52)

    return {
        "nr_brick": brick,
        "nr_archtrim": lib_arch,
        "nr_mossroof": moss,
        "nr_rampart": ramp,
        "nr_wood": wood,
    }


def encode_ds_4bpp_texture(rgba: np.ndarray) -> tuple:
    """
    Safely encode an RGBA numpy array into crisp native Nintendo DS 4bpp (fmt=3, 16-color RGB555).
    Avoids Pillow 8bpp palette truncation edge-cases and keeps map_tex_set VRAM tight.
    """
    h, w, _ = rgba.shape
    alpha = rgba[:, :, 3]
    has_trans = bool(np.any(alpha < 128))
    max_cols = 15 if has_trans else 16

    rgb_img = Image.fromarray(rgba[:, :, :3], mode="RGB")
    q_img = rgb_img.quantize(colors=max_cols, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
    q_pal = q_img.getpalette() or []
    q_idx = np.array(q_img, dtype=np.uint8)

    pal_rgb555 = []
    if has_trans:
        pal_rgb555.append(0)  # index 0 = transparent (c0=1)
    n_pal = min(len(q_pal) // 3, max_cols)
    for i in range(n_pal):
        r, g, b = q_pal[i * 3], q_pal[i * 3 + 1], q_pal[i * 3 + 2]
        c555 = ((r >> 3) & 31) | (((g >> 3) & 31) << 5) | (((b >> 3) & 31) << 10)
        pal_rgb555.append(c555)
    while len(pal_rgb555) < 16:
        pal_rgb555.append(0)

    if has_trans:
        idx = np.where(alpha < 128, 0, np.clip(q_idx, 0, max(0, n_pal - 1)) + 1).astype(np.uint8)
        c0 = 1
    else:
        idx = np.clip(q_idx, 0, max(0, n_pal - 1)).astype(np.uint8)
        c0 = 0

    flat = idx.reshape(-1)
    packed = ((flat[1::2] & 0xF) << 4) | (flat[0::2] & 0xF)
    tex_bytes = bytes(packed.tolist())
    pal_bytes = b"".join(struct.pack("<H", c) for c in pal_rgb555)
    return w, h, 3, c0, tex_bytes, pal_bytes


def build_nier_map_tex_set(orig_btx6: bytes) -> tuple:
    """
    Create NieR: Replicant Village's custom map_tex_set[6]:
      - Starts from 100% native map_tex_set[6]
      - Warm-grades Sinnoh grass/dirt/cliff/cobble/tree palettes to NieR's sunlit Mediterranean tone
      - Appends our 5 crisp DS 4bpp NieR brick/sandstone/moss/timber textures!
    """
    t_raw, p_raw, pal_flg = brv.parse_btx0_raw(orig_btx6)

    # Warm-grade key palettes (keeps water/sea/taki crisp blue!)
    for pn in ("lgreen", "lgreenp", "hage", "nsandp", "shana", "nhana", "nectgrass"):
        if pn in p_raw:
            p_raw[pn] = {"flag": p_raw[pn]["flag"], "bytes": remap_rgb555_palette(p_raw[pn]["bytes"], grade_nier_grass)}
    for pn in ("criff", "ckado", "wcliff"):
        if pn in p_raw:
            p_raw[pn] = {"flag": p_raw[pn]["flag"], "bytes": remap_rgb555_palette(p_raw[pn]["bytes"], grade_nier_cliff)}
    for pn in ("blueglay", "blueglayp", "newstep"):
        if pn in p_raw:
            p_raw[pn] = {"flag": p_raw[pn]["flag"], "bytes": remap_rgb555_palette(p_raw[pn]["bytes"], grade_nier_cobble)}
    for pn in ("tree01", "tree2_01", "conttree", "conttree2_t", "conttree2_b"):
        if pn in p_raw:
            p_raw[pn] = {"flag": p_raw[pn]["flag"], "bytes": remap_rgb555_palette(p_raw[pn]["bytes"], grade_nier_oak_tree)}

    # Append 5 NieR architectural textures cleanly in 4bpp
    dim_to_code = {8: 0, 16: 1, 32: 2, 64: 3, 128: 4, 256: 5}
    for nm, rgba in make_nier_arch_textures().items():
        w, h, fmt, c0, tb, pb = encode_ds_4bpp_texture(rgba)
        param_hi = (dim_to_code[w] << 20) | (dim_to_code[h] << 23) | (fmt << 26) | (c0 << 29)
        extra = (w & 0x7FF) | ((h & 0x7FF) << 11) | (1 << 31)
        t_raw[nm] = {"w": w, "h": h, "fmt": fmt, "c0": c0, "param_hi": param_hi, "extra": extra, "bytes": tb}
        p_raw[nm] = {"flag": 0, "bytes": pb}

    btx_bytes = brv.build_btx0_from_raw(t_raw, p_raw, pal_flg=pal_flg)
    tex_meta = {nm: (t["w"], t["h"], t["fmt"], t["c0"]) for nm, t in t_raw.items()}
    return btx_bytes, tex_meta


def build_nier_areabm_for_village(bm_ents, ab_ents, ats_ents):
    """Build warm-graded area_build[0] + areabm_texset[0] for our 2x2 Replicant Village."""
    keep_ab0 = [3, 4, 5, 8, 22, 23, 26, 39, 40, 67, 68, 69, 70, 236]
    extra_sources = [
        (6,  [197, 205, 56, 468]),  # Solaceon cottage (Nier's House), Route 210 Tavern cabin, Hearthome/Pastoria shop, Celestic Ancient Shrine
        (11, [27]),                 # Canalave stone shopfront
    ]
    all_prop_ids = list(keep_ab0)
    for _, ids in extra_sources:
        for mid in ids:
            if mid not in all_prop_ids:
                all_prop_ids.append(mid)

    merged_tex, merged_pal = {}, {}

    def pull(ab_idx, mids):
        tr, pr, flg = brv.parse_btx0_raw(ats_ents[ab_idx])
        for mid in mids:
            ts, ps = brv.get_bmd_tex_pal_names(bm_ents[mid])
            for tn in ts:
                if tn in tr and tn not in merged_tex:
                    merged_tex[tn] = tr[tn]
            for pn in ps:
                if pn in pr and pn not in merged_pal:
                    merged_pal[pn] = pr[pn]
        return flg

    base_flg = pull(0, keep_ab0)
    for ab_idx, ids in extra_sources:
        pull(ab_idx, ids)

    t0, p0, _ = brv.parse_btx0_raw(ats_ents[0])
    for tn in list(t0.keys()):
        if any(tn.startswith(pref) for pref in ("c1_fun", "t1_door", "t2_door", "p_door", "treeeff", "h_kage", "h_mado")):
            merged_tex.setdefault(tn, t0[tn])
    for pn in list(p0.keys()):
        if any(pn.startswith(pref) for pref in ("c1_fun", "t1_door", "t2_door", "p_door", "treeeff", "h_kage", "h_mado")):
            merged_pal.setdefault(pn, p0[pn])

    # Warm-grade Fountain stone, Ancient Shrine, and Village cottages/shops to NieR's warm Mediterranean stone & terracotta!
    for pn in ("c1_fun1_pl", "t5_o01_a_pl", "t5_o01_b_pl"):
        if pn in merged_pal:
            merged_pal[pn] = {"flag": merged_pal[pn]["flag"], "bytes": remap_rgb555_palette(merged_pal[pn]["bytes"], grade_nier_warm_stone)}
    for pn in ("t4_h01_a_pl", "t4_h01_b_pl", "t5_s02_pl", "c2_h01_pl"):
        if pn in merged_pal:
            merged_pal[pn] = {"flag": merged_pal[pn]["flag"], "bytes": remap_rgb555_palette(merged_pal[pn]["bytes"], grade_nier_cottage)}

    btx_bytes = brv.build_btx0_from_raw(merged_tex, merged_pal, pal_flg=base_flg)
    ab_bytes = struct.pack("<H", len(all_prop_ids)) + struct.pack(f"<{len(all_prop_ids)}H", *all_prop_ids)
    return ab_bytes, btx_bytes, all_prop_ids


# =============================================================================
# 3. Sculpted Low-Poly DS 3D Architecture Helpers (Curved Brick Arches, Library, Ramparts, Waterwheel!)
# =============================================================================
def add_box_g(emit_fn, x0, y0, z0, x1, y1, z1, tex_top, tex_front, tex_side=None, u_sc=0.5, v_sc=0.5):
    if tex_side is None:
        tex_side = tex_front
    w, h, d = abs(x1 - x0), abs(y1 - y0), abs(z1 - z0)
    # Top
    emit_fn((x0, y1, z0), (x1, y1, z0), (x1, y1, z1), (x0, y1, z1), tex_top,
            (0, 0), (max(0.5, w * u_sc), 0), (max(0.5, w * u_sc), max(0.5, d * u_sc)), (0, max(0.5, d * u_sc)), 1.0)
    # Front (+Z)
    emit_fn((x0, y1, z1), (x1, y1, z1), (x1, y0, z1), (x0, y0, z1), tex_front,
            (0, 0), (max(0.5, w * u_sc), 0), (max(0.5, w * u_sc), max(0.5, h * v_sc)), (0, max(0.5, h * v_sc)), 0.92)
    # West (-X)
    emit_fn((x0, y1, z0), (x0, y1, z1), (x0, y0, z1), (x0, y0, z0), tex_side,
            (0, 0), (max(0.5, d * u_sc), 0), (max(0.5, d * u_sc), max(0.5, h * v_sc)), (0, max(0.5, h * v_sc)), 0.80)
    # East (+X)
    emit_fn((x1, y1, z1), (x1, y1, z0), (x1, y0, z0), (x1, y0, z1), tex_side,
            (0, 0), (max(0.5, d * u_sc), 0), (max(0.5, d * u_sc), max(0.5, h * v_sc)), (0, max(0.5, h * v_sc)), 0.88)
    # Back (-Z)
    emit_fn((x1, y1, z0), (x0, y1, z0), (x0, y0, z0), (x1, y0, z0), tex_side,
            (0, 0), (max(0.5, w * u_sc), 0), (max(0.5, w * u_sc), max(0.5, h * v_sc)), (0, max(0.5, h * v_sc)), 0.74)


def add_sculpted_brick_arch_arcade(emit_fn, x_start, y_base, z_start, n_arches, span=2.4, pier_w=0.65,
                                   thick=0.75, spring_h=1.9, crown_h=3.1, top_h=3.65, orient="EW", ruined_step=True):
    """
    Sculpts genuine OPEN curved terracotta red-brick NieR ruined arches (matching Image 2!):
      - Solid brick piers with warm stone plinths
      - 4-segment semicircular curved brick arch voussoirs spanning each open bay (you see grass & sky through!)
      - Weathered stepped/broken mossy brick top parapet!
    """
    def map_pt(u_pos, y_pos, v_pos):
        if orient == "EW":
            return (x_start + u_pos, y_base + y_pos, z_start + v_pos)
        else:
            return (x_start + v_pos, y_base + y_pos, z_start + u_pos)

    def box_local(u0, y0, v0, u1, y1, v1, t_top, t_wall):
        pA = map_pt(u0, y0, v0); pB = map_pt(u1, y1, v1)
        x0, x1 = min(pA[0], pB[0]), max(pA[0], pB[0])
        y0w, y1w = min(pA[1], pB[1]), max(pA[1], pB[1])
        z0, z1 = min(pA[2], pB[2]), max(pA[2], pB[2])
        add_box_g(emit_fn, x0, y0w, z0, x1, y1w, z1, t_top, t_wall, t_wall, 0.55, 0.55)

    pitch = span + pier_w
    # 1. Piers (n_arches + 1)
    for i in range(n_arches + 1):
        u0 = i * pitch
        u1 = u0 + pier_w
        # Slight weathered height variation on outer ruined piers
        ph = top_h - (0.35 if (ruined_step and i in (0, n_arches)) else 0.0)
        box_local(u0 - 0.06, 0.0, -0.06, u1 + 0.06, 0.35, thick + 0.06, "nr_rampart", "nr_rampart")  # stone plinth
        box_local(u0, 0.35, 0.0, u1, ph, thick, "nr_mossroof", "nr_brick")

    # 2. Curved open brick arches spanning each bay (4-segment semicircular spandrel + intrados soffit!)
    segs = 4
    rad = span * 0.5
    arch_h = crown_h - spring_h
    for i in range(n_arches):
        uc = i * pitch + pier_w + rad
        # Slightly varied broken parapet top per bay
        bay_top = top_h - (0.28 if (ruined_step and i == n_arches - 1) else 0.0)
        for s in range(segs):
            a0 = math.pi * (1.0 - s / segs)
            a1 = math.pi * (1.0 - (s + 1) / segs)
            ua0 = uc + math.cos(a0) * rad
            ya0 = spring_h + math.sin(a0) * arch_h
            ua1 = uc + math.cos(a1) * rad
            ya1 = spring_h + math.sin(a1) * arch_h
            yt0 = bay_top
            yt1 = bay_top
            # Front spandrel face (v = thick)
            emit_fn(map_pt(ua0, yt0, thick), map_pt(ua1, yt1, thick), map_pt(ua1, ya1, thick), map_pt(ua0, ya0, thick),
                    "nr_brick", (0.0, 0.0), (0.5, 0.0), (0.5, 0.5), (0.0, 0.5), 0.92)
            # Back spandrel face (v = 0)
            emit_fn(map_pt(ua1, yt1, 0.0), map_pt(ua0, yt0, 0.0), map_pt(ua0, ya0, 0.0), map_pt(ua1, ya1, 0.0),
                    "nr_brick", (0.0, 0.0), (0.5, 0.0), (0.5, 0.5), (0.0, 0.5), 0.78)
            # Curved underside soffit of the arch!
            emit_fn(map_pt(ua0, ya0, 0.0), map_pt(ua1, ya1, 0.0), map_pt(ua1, ya1, thick), map_pt(ua0, ya0, thick),
                    "nr_brick", (0.0, 0.0), (0.5, 0.0), (0.5, 0.4), (0.0, 0.4), 0.68)
            # Mossy top parapet cap!
            emit_fn(map_pt(ua0, yt0, 0.0), map_pt(ua1, yt1, 0.0), map_pt(ua1, yt1, thick), map_pt(ua0, yt0, thick),
                    "nr_mossroof", (0.0, 0.0), (0.5, 0.0), (0.5, 0.4), (0.0, 0.4), 1.0)


def add_popolas_grand_library(emit_fn, cx, y_base, cz):
    """
    Sculpts Popola's iconic monumental terracotta red-brick Library from Image 2:
      - Total footprint: 11.4W x 5.2H x 5.2D sitting on the NE +2Y ridge!
      - Left & Right colonnade wings (3 tall recessed arched bays each, nr_archtrim!)
      - Taller central monumental entrance hall with grand arched doorway & clerestory window!
      - Mossy green flat/stepped terraced roof parapet matching Image 2!
    """
    # Ground shadow skirt (`tshadow` or dark stone plinth)
    add_box_g(emit_fn, cx - 5.9, y_base, cz - 2.7, cx + 5.9, y_base + 0.35, cz + 2.7,
              "nr_rampart", "nr_rampart", "nr_rampart", 0.5, 0.5)

    # Left & Right Grand Arched Wings (x: cx-5.6..cx-2.0 and cx+2.0..cx+5.6, height 4.1)
    for wx0, wx1 in ((cx - 5.6, cx - 2.0), (cx + 2.0, cx + 5.6)):
        add_box_g(emit_fn, wx0, y_base + 0.35, cz - 2.3, wx1, y_base + 4.1, cz + 2.2,
                  "nr_mossroof", "nr_brick", "nr_brick", 0.5, 0.5)
        # 2 crisp tall arched blind-colonnade panels on the front facade of each wing!
        mid_x = 0.5 * (wx0 + wx1)
        for bx0, bx1 in ((wx0 + 0.25, mid_x - 0.12), (mid_x + 0.12, wx1 - 0.25)):
            emit_fn((bx0, y_base + 3.85, cz + 2.24), (bx1, y_base + 3.85, cz + 2.24),
                    (bx1, y_base + 0.55, cz + 2.24), (bx0, y_base + 0.55, cz + 2.24),
                    "nr_archtrim", (0.0, 0.0), (1.0, 0.0), (1.0, 1.0), (0.0, 1.0), 0.96)
        # Projecting brick corner buttress piers
        for px in (wx0, mid_x - 0.15, wx1 - 0.30):
            add_box_g(emit_fn, px, y_base + 0.35, cz + 2.15, px + 0.30, y_base + 4.25, cz + 2.48,
                      "nr_mossroof", "nr_brick", "nr_brick", 0.4, 0.5)

    # Taller Central Monumental Sanctuary / Entrance Tower (cx-2.3..cx+2.3, height 5.3!)
    add_box_g(emit_fn, cx - 2.3, y_base + 0.35, cz - 2.5, cx + 2.3, y_base + 5.3, cz + 2.45,
              "nr_mossroof", "nr_brick", "nr_brick", 0.5, 0.5)
    # Central tall arched clerestory & doorway frame on front facade
    emit_fn((cx - 1.55, y_base + 4.85, cz + 2.49), (cx + 1.55, y_base + 4.85, cz + 2.49),
            (cx + 1.55, y_base + 0.35, cz + 2.49), (cx - 1.55, y_base + 0.35, cz + 2.49),
            "nr_archtrim", (0.0, 0.0), (1.0, 0.0), (1.0, 1.0), (0.0, 1.0), 0.98)
    # Grand recessed wooden double-door entrance portal
    emit_fn((cx - 0.95, y_base + 2.10, cz + 2.53), (cx + 0.95, y_base + 2.10, cz + 2.53),
            (cx + 0.95, y_base + 0.10, cz + 2.53), (cx - 0.95, y_base + 0.10, cz + 2.53),
            "nr_wood", (0.0, 0.0), (1.5, 0.0), (1.5, 1.5), (0.0, 1.5), 0.78)
    # Flanking grand central buttresses
    for px in (cx - 2.45, cx + 1.95):
        add_box_g(emit_fn, px, y_base + 0.35, cz + 2.30, px + 0.50, y_base + 5.45, cz + 2.72,
                  "nr_mossroof", "nr_brick", "nr_brick", 0.4, 0.5)


def add_sandstone_rampart_gate(emit_fn, cx, y_base, cz, span=3.2, wall_len=3.2, height=3.3, thick=1.2, orient="EW"):
    """Weathered sandstone rampart wall + stone archway gate (Northern, Eastern & Southern Village Gates!)."""
    if orient == "EW":
        # Left wall + Right wall + Overpass arch lintel
        add_box_g(emit_fn, cx - span * 0.5 - wall_len, y_base, cz - thick * 0.5,
                  cx - span * 0.5, y_base + height, cz + thick * 0.5, "nr_mossroof", "nr_rampart", "nr_rampart", 0.5, 0.5)
        add_box_g(emit_fn, cx + span * 0.5, y_base, cz - thick * 0.5,
                  cx + span * 0.5 + wall_len, y_base + height, cz + thick * 0.5, "nr_mossroof", "nr_rampart", "nr_rampart", 0.5, 0.5)
        add_box_g(emit_fn, cx - span * 0.5 - 0.2, y_base + height - 1.1, cz - thick * 0.55,
                  cx + span * 0.5 + 0.2, y_base + height + 0.25, cz + thick * 0.55, "nr_mossroof", "nr_rampart", "nr_rampart", 0.5, 0.5)
    else:
        add_box_g(emit_fn, cx - thick * 0.5, y_base, cz - span * 0.5 - wall_len,
                  cx + thick * 0.5, y_base + height, cz - span * 0.5, "nr_mossroof", "nr_rampart", "nr_rampart", 0.5, 0.5)
        add_box_g(emit_fn, cx - thick * 0.5, y_base, cz + span * 0.5,
                  cx + thick * 0.5, y_base + height, cz + span * 0.5 + wall_len, "nr_mossroof", "nr_rampart", "nr_rampart", 0.5, 0.5)
        add_box_g(emit_fn, cx - thick * 0.55, y_base + height - 1.1, cz - span * 0.5 - 0.2,
                  cx + thick * 0.55, y_base + height + 0.25, cz + span * 0.5 + 0.2, "nr_mossroof", "nr_rampart", "nr_rampart", 0.5, 0.5)


def add_wooden_waterwheel(emit_fn, cx, y_base, cz):
    """Sculpted 8-spoke wooden waterwheel mounted on the stone millhouse bank, dipping directly into the river!"""
    # Weathered stone mill house built cleanly into the west bank (x = cx-2.6 .. cx-0.4)
    add_box_g(emit_fn, cx - 2.6, y_base, cz - 1.4, cx - 0.35, y_base + 2.45, cz + 1.4,
              "nr_mossroof", "nr_rampart", "nr_rampart", 0.5, 0.5)
    # Wooden axle beam sticking out over the river
    wy = y_base + 1.05
    rad = 1.38
    wx = cx - 0.35
    add_box_g(emit_fn, wx - 0.1, wy - 0.14, cz - 0.14, wx + 0.85, wy + 0.14, cz + 0.14,
              "nr_wood", "nr_wood", "nr_wood", 0.5, 0.5)
    # Octagonal wooden waterwheel rim + wide paddle blades + twin spoke rims facing East into the river!
    for k in range(8):
        a0 = k * (math.pi / 4.0)
        a1 = (k + 1) * (math.pi / 4.0)
        y0, z0 = wy + math.sin(a0) * rad, cz + math.cos(a0) * rad
        y1, z1 = wy + math.sin(a1) * rad, cz + math.cos(a1) * rad
        # Wide paddle blade spanning x = wx .. wx + 0.72
        emit_fn((wx, y0, z0), (wx + 0.72, y0, z0), (wx + 0.72, y1, z1), (wx, y1, z1),
                "nr_wood", (0, 0), (0.6, 0), (0.6, 1.0), (0, 1.0), 0.96 if k < 4 else 0.74)
        # Outer rim spoke faces on both inner (wx+0.12) and outer (wx+0.62) faces for crisp overhead silhouette
        for sx in (wx + 0.12, wx + 0.62):
            emit_fn((sx, wy - 0.10, cz - 0.10), (sx, wy + 0.10, cz + 0.10),
                    (sx, y0 + 0.10, z0 + 0.10), (sx, y0 - 0.10, z0 - 0.10),
                    "nr_wood", (0, 0), (1, 0), (1, 0.35), (0, 0.35), 0.88)


# =============================================================================
# 4. Full 64x64 World Builder -> Split Cleanly into 4 Seamless 32x32 Platinum Chunks!
# =============================================================================
def build_world_64x64():
    W, H = 64, 64
    ground = [["grass" for _ in range(W)] for _ in range(H)]
    elev   = [[0.0 for _ in range(W)] for _ in range(H)]
    per    = [[ATTR_WALK for _ in range(W)] for _ in range(H)]

    # --- 1. Elevations across the 64x64 Valley ---
    # NW Waterwheel Cliff Overlook (x=2..12, z=2..17): +1.5Y (leaves low riverside mill bank at x=12..14!)
    for z in range(2, 17):
        for x in range(2, 12):
            elev[z][x] = 1.5
    # NE Popola's Library Hill Ridge (x=42..63, z=2..17): +2.0Y (extends right to east border!)
    for z in range(2, 17):
        for x in range(42, 64):
            elev[z][x] = 2.0
    # Mid Library Stair Landing (x=42..53, z=17..21): +1.0Y
    for z in range(17, 21):
        for x in range(42, 54):
            elev[z][x] = 1.0
    # Eastern Hillside backing Eastern Gate & Nier's House (x=58..63, z=17..62): +1.5Y natural canyon rim!
    for z in range(17, 62):
        for x in range(58, 64):
            if not (36 <= z <= 40 and x < 59):
                elev[z][x] = 1.5
    # SE Secluded Lunar Tear Shrine Hill (x=47..58, z=48..59): +1.0Y (meets east rim cleanly!)
    for z in range(48, 60):
        for x in range(47, 58):
            elev[z][x] = 1.0
    # West Cliff backing Shopping District (x=0..10, z=32..61): +1.5Y
    for z in range(32, 62):
        for x in range(0, 11):
            elev[z][x] = 1.5

    # --- 2. EXACT Image 1 Waterway: NW Gorge -> Curves East under N-S Bridge -> Wide Southern Lake Basin (I)! ---
    # NW Waterfall & Upper River (x=15..18, z=1..24)
    for z in range(1, 25):
        cx = 15 if z < 15 else (15 + (z - 15) // 3)
        for x in range(cx, cx + 4):
            ground[z][x] = "water"
            per[z][x] = ATTR_WATER
    # River bends EAST across z=25..31 (x=18..31) passing directly UNDER the North-South Stone Bridge!
    for z in range(25, 32):
        for x in range(17, 31):
            ground[z][x] = "water"
            per[z][x] = ATTR_WATER
    # Wide Sparkling Lake / Pond Basin (I on Image 1!) east of Shopping District (x=24..34, z=32..57)
    for z in range(32, 58):
        x0 = 24 if z < 48 else 25
        x1 = 34 if z < 52 else 32
        for x in range(x0, x1):
            ground[z][x] = "water"
            per[z][x] = ATTR_WATER
    # Southern river outflow
    for z in range(58, 63):
        for x in range(26, 30):
            ground[z][x] = "water"
            per[z][x] = ATTR_WATER

    # --- 3. North-South Stone Arch Bridge (x=19..23, z=24..33) seamlessly joining Fountain Bank -> Shopping District! ---
    for z in range(24, 34):
        for x in range(19, 24):
            ground[z][x] = "bridge"
            per[z][x] = ATTR_WALK

    # --- 4. North-South Stone-Paved Shopping District Promenade (x=13..23, z=34..61) ---
    for z in range(34, 62):
        for x in range(13, 24):
            if ground[z][x] != "water":
                ground[z][x] = "cobble"

    # --- 5. Central Fountain Meadow (OPEN SUNLIT GRASS + PALE WORN DIRT PATHS — EXACT IMAGE 2!) ---
    # Northern Plains Entrance Path (x=30..34, z=4..16) -> widens softly around the Fountain!
    for z in range(4, 17):
        for x in range(30, 34):
            ground[z][x] = "dirt"
    # Soft circular pale worn-earth clearing around the Fountain (leaves 1-tile grassy bank before z=25 river!)
    for z in range(17, 24):
        for x in range(23, 36):
            dist = math.hypot((x - 29.0) * 0.85, (z - 20.5) * 1.25)
            if dist <= 5.8 and ground[z][x] == "grass":
                ground[z][x] = "dirt"
    # Path linking Fountain South-West directly onto the North-South Stone Bridge (x=20..24, z=22..24)
    for z in range(22, 24):
        for x in range(20, 25):
            if ground[z][x] == "grass":
                ground[z][x] = "dirt"
    # Path linking Fountain East -> Library Lower Stairs (x=35..47, z=20..24)
    for z in range(20, 24):
        for x in range(35, 48):
            if ground[z][x] == "grass":
                ground[z][x] = "dirt"
    # Library Forecourt Stone Patio on NE Ridge (+2Y, x=45..56, z=12..16)
    for z in range(12, 16):
        for x in range(45, 57):
            ground[z][x] = "cobble"
    # Mid Terrace Landing (+1Y, x=44..52, z=18..21)
    for z in range(18, 21):
        for x in range(44, 52):
            ground[z][x] = "dirt"

    # --- 6. SE Hillside: Nier & Yonah's House + Eastern Road -> Eastern Gate + Lunar Tear Hills! ---
    # Winding pale dirt road from Fountain SE past Nier's House -> Eastern Road Gate (x=35..58, z=24..40)
    for z in range(24, 38):
        for x in range(35, 39):
            if ground[z][x] == "grass":
                ground[z][x] = "dirt"
    for z in range(36, 41):
        for x in range(36, 58):
            if ground[z][x] == "grass":
                ground[z][x] = "dirt"
    # Footpath south from Eastern Road -> SE Lunar Tear Shrine Steps (x=42..45, z=41..55)
    for z in range(41, 56):
        for x in range(42, 46):
            if ground[z][x] == "grass":
                ground[z][x] = "dirt"
    # SE Shrine Cobble Pad (+1Y, x=50..56, z=51..56)
    for z in range(51, 57):
        for x in range(50, 57):
            ground[z][x] = "cobble"

    # --- 7. Wild Tall Grass Patches (Lv.50 Shade Shuppet & Lunar Tear Roselia) ---
    tall_grass = set()
    # Open sunny valley meadow south of Nier's House (x=35..41, z=44..55)
    for z in range(44, 56):
        for x in range(35, 42):
            if ground[z][x] == "grass" and elev[z][x] == 0.0:
                tall_grass.add((x, z))
                per[z][x] = ATTR_GRASS
    # Northern meadow east of Northern Gate (x=36..41, z=7..14)
    for z in range(7, 15):
        for x in range(36, 41):
            if ground[z][x] == "grass" and elev[z][x] == 0.0:
                tall_grass.add((x, z))
                per[z][x] = ATTR_GRASS

    # --- 8. White Lunar Tear Flowers (shana) & Meadow Flowers (nhana) ---
    shana_tiles = set()
    # Ringing SE Lunar Tear Shrine (+1Y)
    for x in range(48, 57):
        for z in (49, 50, 57, 58):
            if ground[z][x] == "grass":
                shana_tiles.add((x, z))
    for z in range(51, 57):
        for x in (48, 49, 56):
            if ground[z][x] == "grass":
                shana_tiles.add((x, z))
    # Nier & Yonah's 3-Row Lunar Tear Garden beside Nier's House (x=45..49, z=32..35)!
    for z in (32, 33, 34):
        for x in range(45, 50):
            shana_tiles.add((x, z))
    # Gentle clusters around Fountain Meadow & Library Ridge
    for pt in [(23, 18), (24, 18), (35, 18), (36, 18), (44, 13), (44, 14), (57, 13), (57, 14), (20, 10), (21, 12)]:
        shana_tiles.add(pt)

    rng = random.Random(2010)
    nhana_tiles = set()
    hage_tiles = set()  # Disabled boxy hage squares; clean uniform lgreen meadow + wildflower tufts!
    for z in range(2, 62):
        for x in range(2, 62):
            if ground[z][x] == "grass" and (x, z) not in tall_grass and (x, z) not in shana_tiles:
                if rng.random() < 0.045:
                    nhana_tiles.add((x, z))

    # --- 9. Staircase tiles (excluded from flat ground emission, built as wide 3D stone stairs!) ---
    stair_tiles = set()
    # Upper Library Stairs (x=48..50, z=16..18 -> Y=2.0 @ z=16 to Y=1.0 @ z=18)
    for z in (16, 17):
        for x in (48, 49, 50):
            stair_tiles.add((x, z))
    # Lower Library Stairs (x=44..46, z=21..23 -> Y=1.0 @ z=21 to Y=0.0 @ z=23)
    for z in (21, 22):
        for x in (44, 45, 46):
            stair_tiles.add((x, z))
    # SE Lunar Shrine Stairs (2 tiles deep: x=45..46, z=52..54 -> Y=0.0 @ x=45 to Y=1.0 @ x=47)
    for z in (52, 53, 54):
        for x in (45, 46):
            stair_tiles.add((x, z))

    # --- 10. Collect Per-Chunk Quads (4 chunks: (cx, cz) in {0,1}x{0,1}) ---
    chunk_quads = {(0, 0): [], (1, 0): [], (0, 1): [], (1, 1): []}

    def emit_world_quad(p0, p1, p2, p3, tex, uv0, uv1, uv2, uv3, shade=1.0):
        # Assign quad to the chunk containing its centroid!
        mx = 0.25 * (p0[0] + p1[0] + p2[0] + p3[0])
        mz = 0.25 * (p0[2] + p1[2] + p2[2] + p3[2])
        cx = 0 if mx < 32.0 else 1
        cz = 0 if mz < 32.0 else 1
        ox, oz = cx * 32.0, cz * 32.0
        pts = tuple(((p[0] - ox) * 16.0 - 256.0, (p[1] + BASE_Y) * 16.0, (p[2] - oz) * 16.0 - 256.0) for p in (p0, p1, p2, p3))
        chunk_quads[(cx, cz)].append((pts[0], pts[1], pts[2], pts[3], tex, uv0, uv1, uv2, uv3, shade))

    def is_dirt_like(x, z):
        if not (0 <= x < W and 0 <= z < H): return True
        return ground[z][x] in ("dirt", "cobble", "bridge")

    def is_cobble_like(x, z):
        if not (0 <= x < W and 0 <= z < H): return True
        return ground[z][x] in ("cobble", "bridge")

    def add_autotile(x, z, y, center_tex, border_tex, same_fn):
        n_s = same_fn(x, z - 1); s_s = same_fn(x, z + 1)
        w_s = same_fn(x - 1, z); e_s = same_fn(x + 1, z)
        tex = center_tex
        uv0, uv1, uv2, uv3 = (0.0, 0.0), (1.0, 0.0), (1.0, 1.0), (0.0, 1.0)
        if (not n_s) and (not w_s) and s_s and e_s:
            tex = border_tex; uv0, uv1, uv2, uv3 = (0.0, 0.0), (0.5, 0.0), (0.5, 0.5), (0.0, 0.5)
        elif (not n_s) and (not e_s) and s_s and w_s:
            tex = border_tex; uv0, uv1, uv2, uv3 = (0.5, 0.0), (0.0, 0.0), (0.0, 0.5), (0.5, 0.5)
        elif (not s_s) and (not w_s) and n_s and e_s:
            tex = border_tex; uv0, uv1, uv2, uv3 = (0.0, 0.5), (0.5, 0.5), (0.5, 0.0), (0.0, 0.0)
        elif (not s_s) and (not e_s) and n_s and w_s:
            tex = border_tex; uv0, uv1, uv2, uv3 = (0.5, 0.5), (0.0, 0.5), (0.0, 0.0), (0.5, 0.0)
        elif (not n_s) and s_s:
            tex = border_tex; uv0, uv1, uv2, uv3 = (0.5, 0.0), (1.0, 0.0), (1.0, 0.5), (0.5, 0.5)
        elif (not s_s) and n_s:
            tex = border_tex; uv0, uv1, uv2, uv3 = (0.5, 0.5), (1.0, 0.5), (1.0, 0.0), (0.5, 0.0)
        elif (not w_s) and e_s:
            tex = border_tex; uv0, uv1, uv2, uv3 = (0.5, 0.0), (0.5, 0.5), (1.0, 0.5), (1.0, 0.0)
        elif (not e_s) and w_s:
            tex = border_tex; uv0, uv1, uv2, uv3 = (0.5, 0.5), (0.5, 0.0), (1.0, 0.0), (1.0, 0.5)
        emit_world_quad((x, y, z), (x + 1, y, z), (x + 1, y, z + 1), (x, y, z + 1), tex, uv0, uv1, uv2, uv3, 1.0)

    # Emit 64x64 ground terrain
    for z in range(H):
        for x in range(W):
            if (x, z) in stair_tiles:
                continue
            g = ground[z][x]
            y = elev[z][x]
            if g == "water":
                wy = -0.42
                if z < 5 and 15 <= x <= 18:
                    yt = 1.5 - (z - 1) * 0.48
                    yb = max(wy, 1.5 - z * 0.48)
                    emit_world_quad((x, yt, z), (x + 1, yt, z), (x + 1, yb, z + 1), (x, yb, z + 1),
                                    "taki", (0, 0), (1, 0), (1, 1), (0, 1), 1.0)
                else:
                    emit_world_quad((x, wy, z), (x + 1, wy, z), (x + 1, wy, z + 1), (x, wy, z + 1),
                                    "sea", (0, 0), (1, 0), (1, 1), (0, 1), 0.98)
                # Stone quay wall along Shopping District east bank, grassy bank elsewhere!
                for dx, dz, pA, pB in (
                    (-1, 0, (x, 0.0, z), (x, 0.0, z + 1)),
                    (1, 0, (x + 1, 0.0, z + 1), (x + 1, 0.0, z)),
                    (0, -1, (x + 1, 0.0, z), (x, 0.0, z)),
                    (0, 1, (x, 0.0, z + 1), (x + 1, 0.0, z + 1)),
                ):
                    nx, nz = x + dx, z + dz
                    if 0 <= nx < W and 0 <= nz < H and ground[nz][nx] not in ("water", "bridge"):
                        ny = elev[nz][nx]
                        bank_tex = "nr_rampart" if (ground[nz][nx] == "cobble" and nz >= 33) else "criffp"
                        emit_world_quad((pA[0], ny, pA[2]), (pB[0], ny, pB[2]), (pB[0], wy, pB[2]), (pA[0], wy, pA[2]),
                                        bank_tex, (0, 0), (1, 0), (1, 0.55), (0, 0.55), 0.86)
            elif g == "bridge":
                # North-South Weathered Stone Arch Bridge over the River (exact Image 1!)
                wy = -0.42
                emit_world_quad((x, wy, z), (x + 1, wy, z), (x + 1, wy, z + 1), (x, wy, z + 1),
                                "sea", (0, 0), (1, 0), (1, 1), (0, 1), 0.90)
                by = 0.08
                emit_world_quad((x, by, z), (x + 1, by, z), (x + 1, by, z + 1), (x, by, z + 1),
                                "blueglay", (0, 0), (1, 0), (1, 1), (0, 1), 1.0)
                # Low weathered sandstone bridge parapets on West (x=19) and East (x=23) sides!
                if x == 19:
                    add_box_g(emit_world_quad, x, by, z, x + 0.32, by + 0.62, z + 1.0,
                              "nr_rampart", "nr_rampart", "nr_rampart", 0.5, 0.4)
                if x == 23:
                    add_box_g(emit_world_quad, x + 0.68, by, z, x + 1.0, by + 0.62, z + 1.0,
                              "nr_rampart", "nr_rampart", "nr_rampart", 0.5, 0.4)
            elif g == "cobble":
                add_autotile(x, z, y, "blueglay", "blueglayp", is_cobble_like)
                # Low sandstone quay railing along Shopping District east overlook (x=23, z=34..56)
                if x == 23 and 34 <= z <= 56 and (z % 2 == 0):
                    add_box_g(emit_world_quad, x + 0.72, y, z, x + 1.0, y + 0.48, z + 1.0,
                              "nr_rampart", "nr_rampart", "nr_rampart", 0.4, 0.4)
            elif g == "dirt":
                add_autotile(x, z, y, "nsand", "nsandp", is_dirt_like)
            else:
                if (x, z) in shana_tiles:
                    emit_world_quad((x, y, z), (x + 1, y, z), (x + 1, y, z + 1), (x, y, z + 1),
                                    "shana", (0, 0), (1, 0), (1, 1), (0, 1), 1.0)
                elif (x, z) in nhana_tiles:
                    emit_world_quad((x, y, z), (x + 1, y, z), (x + 1, y, z + 1), (x, y, z + 1),
                                    "nhana", (0, 0), (1, 0), (1, 1), (0, 1), 1.0)
                elif (x, z) in hage_tiles:
                    emit_world_quad((x, y, z), (x + 1, y, z), (x + 1, y, z + 1), (x, y, z + 1),
                                    "hage", (0, 0), (0.5, 0), (0.5, 0.5), (0, 0.5), 1.0)
                else:
                    emit_world_quad((x, y, z), (x + 1, y, z), (x + 1, y, z + 1), (x, y, z + 1),
                                    "lgreen", (0, 0), (1, 0), (1, 1), (0, 1), 1.0)
                if (x, z) in tall_grass:
                    emit_world_quad((x, y + 0.04, z), (x + 1, y + 0.04, z), (x + 1, y + 0.04, z + 1), (x, y + 0.04, z + 1),
                                    "nectgr", (0, 0), (1, 0), (1, 1), (0, 1), 0.98)

    # --- 11. Sloped Sun-Washed Limestone/Grassy Cliffs (`criffp`) with Clean Mitered Corners ---
    def lower_at(tx, tz, y_ref):
        if not (0 <= tx < W and 0 <= tz < H):
            return False
        return (y_ref - elev[tz][tx] > 0.25) and ((tx, tz) not in stair_tiles)

    for z in range(H):
        for x in range(W):
            if (x, z) in stair_tiles:
                continue
            y = elev[z][x]
            if y <= 0.01:
                continue
            has_s = lower_at(x, z + 1, y)
            has_n = lower_at(x, z - 1, y)
            has_w = lower_at(x - 1, z, y)
            has_e = lower_at(x + 1, z, y)
            # Mitered bottom offsets so convex corners meet watertight with ZERO triangular cracks!
            fx_w = -0.34 if has_w else 0.0
            fx_e = +0.34 if has_e else 0.0
            fz_s = +0.24 if has_s else 0.0
            fz_n = -0.24 if has_n else 0.0

            for dx, dz, active in ((0, 1, has_s), (0, -1, has_n), (-1, 0, has_w), (1, 0, has_e)):
                if not active:
                    continue
                nx, nz = x + dx, z + dz
                ny = elev[nz][nx]
                v_rep = max(1.0, round(y - ny))
                if dz == 1:
                    emit_world_quad((x, y, z + 1), (x + 1, y, z + 1),
                                    (x + 1 + fx_e, ny, z + 1 + fz_s), (x + fx_w, ny, z + 1 + fz_s),
                                    "criffp", (0, 0), (1, 0), (1, v_rep), (0, v_rep), 0.94)
                elif dz == -1:
                    emit_world_quad((x + 1, y, z), (x, y, z),
                                    (x + fx_w, ny, z + fz_n), (x + 1 + fx_e, ny, z + fz_n),
                                    "criffp", (0, 0), (1, 0), (1, v_rep), (0, v_rep), 0.80)
                elif dx == -1:
                    emit_world_quad((x, y, z), (x, y, z + 1),
                                    (x + fx_w, ny, z + 1 + fz_s), (x + fx_w, ny, z + fz_n),
                                    "criffp", (0, 0), (1, 0), (1, v_rep), (0, v_rep), 0.86)
                elif dx == 1:
                    emit_world_quad((x + 1, y, z + 1), (x + 1, y, z),
                                    (x + 1 + fx_e, ny, z + fz_n), (x + 1 + fx_e, ny, z + 1 + fz_s),
                                    "criffp", (0, 0), (1, 0), (1, v_rep), (0, v_rep), 0.90)
                # Mark cliff rim solid unless opening onto stairs
                if not (48 <= x <= 50 and z == 15) and not (44 <= x <= 46 and z == 20) and not (x == 47 and 52 <= z <= 54):
                    per[z][x] = ATTR_SOLID

    # --- 12. Wide Curb-Framed Stone Staircases (`newstep`) ---
    def add_stairs_ns(x0, x1, z_top, z_bot, y_top, y_bot):
        d = z_bot - z_top
        emit_world_quad((x0, y_top, z_top), (x1, y_top, z_top), (x1, y_bot, z_bot), (x0, y_bot, z_bot),
                        "newstep", (0, 0), (1.0, 0), (1.0, float(d)), (0, float(d)), 0.98)
        emit_world_quad((x0, y_top, z_top), (x0, y_bot, z_bot), (x0, y_bot, z_bot), (x0, y_bot, z_top),
                        "criffp", (0, 0), (1, 0), (1, 1), (0, 1), 0.84)
        emit_world_quad((x1, y_bot, z_bot), (x1, y_top, z_top), (x1, y_bot, z_top), (x1, y_bot, z_bot),
                        "criffp", (0, 0), (1, 0), (1, 1), (0, 1), 0.88)
        for z in range(z_top, z_bot):
            for x in range(x0, x1):
                per[z][x] = ATTR_WALK

    def add_stairs_ew(x_lo, x_hi, z0, z1, y_lo, y_hi):
        w = x_hi - x_lo
        emit_world_quad((x_lo, y_lo, z0), (x_hi, y_hi, z0), (x_hi, y_hi, z1), (x_lo, y_lo, z1),
                        "newstep", (0, float(w)), (0, 0), (1.0, 0), (1.0, float(w)), 0.98)
        emit_world_quad((x_lo, y_lo, z1), (x_hi, y_hi, z1), (x_hi, y_lo, z1), (x_lo, y_lo, z1),
                        "criffp", (0, 0), (1, 0), (1, 1), (0, 1), 0.88)
        emit_world_quad((x_hi, y_hi, z0), (x_lo, y_lo, z0), (x_lo, y_lo, z0), (x_hi, y_lo, z0),
                        "criffp", (0, 0), (1, 0), (1, 1), (0, 1), 0.78)
        for z in range(z0, z1):
            for x in range(x_lo, x_hi):
                per[z][x] = ATTR_WALK

    add_stairs_ns(48, 51, 16, 18, 2.0, 1.0)   # Upper Library Stairs (3 tiles wide!)
    add_stairs_ns(44, 47, 21, 23, 1.0, 0.0)   # Lower Library Stairs (3 tiles wide!)
    add_stairs_ew(45, 47, 52, 55, 0.0, 1.0)   # SE Lunar Tear Shrine Steps (2 tiles deep!)

    # --- 13. SCULPTED NIE-R SIGNATURE 3D ARCHITECTURE (Curved Brick Arches, Popola's Library, Ramparts, Waterwheel!) ---
    # A. ICONIC OPEN CURVED RED-BRICK RUINED ARCHES tightly framing the Fountain in open grass (EXACT IMAGE 2!)
    #    1) West 2-arch tall brick ruin (N-S, facing east toward Fountain!) at x=23.6, z=16.4..21.8
    add_sculpted_brick_arch_arcade(emit_world_quad, 23.6, 0.0, 16.4, n_arches=2, span=2.0, pier_w=0.58,
                                   thick=0.74, spring_h=1.7, crown_h=2.85, top_h=3.35, orient="NS", ruined_step=True)
    #    2) North 3-arch weathered brick arcade directly behind Fountain (E-W!) at x=25.4..32.6, z=16.0
    add_sculpted_brick_arch_arcade(emit_world_quad, 25.4, 0.0, 16.0, n_arches=3, span=1.9, pier_w=0.54,
                                   thick=0.70, spring_h=1.55, crown_h=2.45, top_h=2.95, orient="EW", ruined_step=True)

    # B. POPOLA'S MONUMENTAL TERRACOTTA RED-BRICK LIBRARY ON NE RIDGE (+2Y, cx=50.5, cz=8.5 — EXACT IMAGE 2!)
    add_popolas_grand_library(emit_world_quad, cx=50.5, y_base=2.0, cz=8.5)

    # C. WEATHERED SANDSTONE RAMPART WALLS & ARCHWAY GATES (Northern, Eastern & Southern Village Gates!)
    add_sandstone_rampart_gate(emit_world_quad, cx=32.0, y_base=0.0, cz=3.2, span=3.6, wall_len=4.8, height=3.4, thick=1.2, orient="EW")   # Northern Plains Gate
    add_sandstone_rampart_gate(emit_world_quad, cx=54.8, y_base=0.0, cz=38.5, span=3.6, wall_len=3.4, height=3.2, thick=1.2, orient="NS")  # Eastern Road Gate
    add_sandstone_rampart_gate(emit_world_quad, cx=18.5, y_base=0.0, cz=59.0, span=3.8, wall_len=4.2, height=3.2, thick=1.2, orient="EW")  # Southern Plains Gate

    # D. NW RIVERSIDE WOODEN WATERWHEEL dipping directly into the river below the Waterfall (x=15.0, y=0.0, z=8.5)!
    add_wooden_waterwheel(emit_world_quad, cx=15.0, y_base=0.0, cz=8.5)

    # E. Low wooden garden fence framing Nier & Yonah's Lunar Tear Garden (x=45..50, z=32..35)!
    add_box_g(emit_world_quad, 44.8, 0.0, 31.8, 50.2, 0.42, 32.0, "nr_wood", "nr_wood", "nr_wood", 1.0, 0.5)
    add_box_g(emit_world_quad, 50.0, 0.0, 31.8, 50.2, 0.42, 35.2, "nr_wood", "nr_wood", "nr_wood", 1.0, 0.5)

    # --- 14. ROUNDED DECIDUOUS LEAFY OAK TREES (`tree2_01`, exact Game Freak 4-quad template!) ---
    def add_oak_tree(tx, tz, scale=1.0):
        ix, iz = int(round(tx)), int(round(tz))
        by = elev[min(H - 1, max(0, iz))][min(W - 1, max(0, ix))]
        cx, cz = tx + 0.5, tz + 0.5
        s = scale
        # Exact Twinleaf 4-quad rounded oak tree (`tree2_01`)
        emit_world_quad((cx - 1.00 * s, by + 0.06, cz + 0.94 * s), (cx + 1.00 * s, by + 0.06, cz + 0.94 * s),
                        (cx + 1.00 * s, by + 0.06, cz - 0.94 * s), (cx - 1.00 * s, by + 0.06, cz - 0.94 * s),
                        "tree2_01", (0.531, 0.438), (1.000, 0.438), (1.000, 0.000), (0.531, 0.000), 1.0)
        emit_world_quad((cx - 1.25 * s, by + 0.45 * s, cz + 0.62 * s), (cx + 1.25 * s, by + 0.45 * s, cz + 0.62 * s),
                        (cx + 1.25 * s, by + 1.67 * s, cz - 1.12 * s), (cx - 1.25 * s, by + 1.67 * s, cz - 1.12 * s),
                        "tree2_01", (0.344, 1.000), (1.000, 1.000), (1.000, 0.438), (0.344, 0.438), 1.0)
        emit_world_quad((cx - 1.03 * s, by + 1.15 * s, cz + 0.46 * s), (cx + 1.03 * s, by + 1.15 * s, cz + 0.46 * s),
                        (cx + 1.03 * s, by + 2.23 * s, cz - 1.08 * s), (cx - 1.03 * s, by + 2.23 * s, cz - 1.08 * s),
                        "tree2_01", (0.000, 0.469), (0.531, 0.469), (0.531, 0.000), (0.000, 0.000), 1.0)
        emit_world_quad((cx - 0.69 * s, by + 1.86 * s, cz + 0.13 * s), (cx + 0.69 * s, by + 1.86 * s, cz + 0.13 * s),
                        (cx + 0.69 * s, by + 2.64 * s, cz - 1.00 * s), (cx - 0.69 * s, by + 2.64 * s, cz - 1.00 * s),
                        "tree2_01", (0.000, 1.000), (0.344, 1.000), (0.344, 0.656), (0.000, 0.656), 1.0)
        for dz in (0, 1):
            for dx in (0, 1):
                px, pz = ix + dx, iz + dz
                if 0 <= px < W and 0 <= pz < H and ground[pz][px] not in ("dirt", "cobble", "bridge"):
                    per[pz][px] = ATTR_SOLID

    oak_spots = [
        # NW cliffs & river valley
        (4, 4, 1.05), (8, 5, 1.0), (5, 11, 1.0), (8, 13, 1.05), (4, 19, 1.0), (8, 22, 1.05), (11, 26, 1.0),
        # Northern Plains framing
        (21, 5, 1.05), (24, 7, 1.0), (39, 5, 1.05), (41, 8, 1.0),
        # Iconic Mediterranean oak clusters beside Popola's Library & twin stairs (EXACT IMAGE 2!)
        (43, 6, 1.05), (43, 10, 1.0), (58, 6, 1.08), (58, 10, 1.05), (58, 14, 1.02), (61, 8, 1.10), (61, 12, 1.08), (61, 16, 1.05),
        (53, 18, 1.12), (55, 20, 1.08), (51, 22, 1.05), (42, 18, 0.98),
        # Dense eastern wooded hillside border hiding chunk seam x=64 across entire east edge!
        (58, 22, 1.08), (61, 24, 1.10), (58, 28, 1.06), (61, 30, 1.10), (58, 33, 1.08), (61, 35, 1.10),
        (59, 41, 1.10), (61, 44, 1.08), (58, 46, 1.06), (61, 50, 1.10), (59, 55, 1.08), (61, 59, 1.08),
        # Around Nier's House & Eastern Road rolling hills
        (52, 27, 1.05), (51, 33, 1.04), (48, 43, 1.08), (53, 43, 1.05),
        # SE Lunar Tear Shrine hills & southern meadow
        (50, 60, 1.0), (42, 58, 1.05), (36, 58, 1.0),
        # West cliff overlooking Shopping District
        (4, 35, 1.05), (5, 42, 1.0), (4, 49, 1.05), (6, 55, 1.0),
    ]
    for tx, tz, sc in oak_spots:
        add_oak_tree(tx, tz, sc)

    # --- 15. REAL WARM-GRADED NATIVE GAME FREAK 3D MAP PROPS (Distributed across the 4 chunks!) ---
    world_props = [
        # Central Fountain Meadow (NW chunk x=28.0, z=20.0 -> animated 3D stone Fountain in warm sandstone!)
        {"id": 3,   "x": 28.0,  "y": 0.0,  "z": 20.0},   # Animated 3D Tiered Stone Fountain (funsui)

        # Popola's Library Animated Wooden Door (NE chunk, dead-centered inside sculpted Library arch!)
        {"id": 67,  "x": 51.02, "y": 2.08, "z": 11.1},   # Animated wooden door (t1_door1)

        # West Shopping District Stone Promenade (SW chunk — 4 solid European shops + animated wooden doors!)
        {"id": 205, "x": 14.3,  "y": 0.0,  "z": 36.6},   # Village Tavern (r210h02 rustic timber cabin!)
        {"id": 67,  "x": 14.31, "y": 0.04, "z": 37.48},  # Tavern Door
        {"id": 56,  "x": 14.3,  "y": 0.0,  "z": 42.4},   # Florist & Grocer Shop (c4_h01 warm plaster cottage!)
        {"id": 67,  "x": 14.42, "y": 0.06, "z": 43.17},  # Florist Door
        {"id": 27,  "x": 14.3,  "y": 0.0,  "z": 48.0},   # Item & Material Shop (c2_h01a warm stone shopfront!)
        {"id": 67,  "x": 14.44, "y": 0.08, "z": 48.78},  # Item Shop Door
        {"id": 197, "x": 14.3,  "y": 0.0,  "z": 53.6},   # Weapon / Blacksmith Shop (t4_h01 warm cottage!)
        {"id": 67,  "x": 14.41, "y": 0.08, "z": 54.22},  # Blacksmith Door

        # Nier & Yonah's House on the Eastern Hillside (SE chunk — exact cyan marker on Image 1!)
        {"id": 197, "x": 41.5,  "y": 0.0,  "z": 32.8},   # Nier & Yonah's Cottage (t4_h01 warm palette!)
        {"id": 67,  "x": 41.61, "y": 0.08, "z": 33.42},  # Nier's House Wooden Door

        # Secluded SE Lunar Tear Shrine (+1Y, SE chunk!)
        {"id": 468, "x": 53.5,  "y": 1.0,  "z": 53.2},   # Ancient Celestic Carved Stone Shrine (t5_o01 warm sandstone!)
    ]

    # Mark solid collision footprints for sculpted landmarks & MapProps!
    solid_boxes = [
        (26, 18, 30, 22),   # Fountain
        (23, 16, 25, 22),   # West Brick Arch Ruin
        (25, 15, 33, 17),   # North Brick Arch Ruin
        (45, 5,  56, 12),   # Popola's Monumental Brick Library (door at x=50, z=11 walkable!)
        (26, 2,  30, 5),    # Northern Rampart Left
        (34, 2,  38, 5),    # Northern Rampart Right
        (54, 34, 56, 37),   # Eastern Rampart North
        (54, 40, 56, 44),   # Eastern Rampart South
        (12, 58, 17, 61),   # Southern Rampart West
        (20, 58, 25, 61),   # Southern Rampart East
        (12, 35, 17, 39),   # Tavern
        (12, 41, 17, 45),   # Florist/Grocer
        (12, 46, 17, 50),   # Item Shop
        (12, 52, 17, 56),   # Blacksmith
        (39, 31, 44, 35),   # Nier's House
        (52, 52, 55, 55),   # Lunar Tear Shrine
    ]
    for x0, z0, x1, z1 in solid_boxes:
        for z in range(max(0, z0), min(H, z1)):
            for x in range(max(0, x0), min(W, x1)):
                per[z][x] = ATTR_SOLID
    # Keep doorways & Devola spot walkable
    per[11][50] = ATTR_WALK
    per[12][50] = ATTR_WALK
    per[21][30] = ATTR_WALK
    per[21][31] = ATTR_WALK

    # Split props, .per, and BDHC cleanly per 32x32 chunk!
    chunk_props = {(0, 0): [], (1, 0): [], (0, 1): [], (1, 1): []}
    for pr in world_props:
        cx = 0 if pr["x"] < 32.0 else 1
        cz = 0 if pr["z"] < 32.0 else 1
        cp = dict(pr)
        cp["x"] = pr["x"] - cx * 32.0
        cp["z"] = pr["z"] - cz * 32.0
        cp["y"] = pr.get("y", 0.0) + BASE_Y
        chunk_props[(cx, cz)].append(cp)

    chunk_per = {}
    for cz in (0, 1):
        for cx in (0, 1):
            pb = bytearray()
            for lz in range(32):
                for lx in range(32):
                    pb.extend(struct.pack("<H", per[cz * 32 + lz][cx * 32 + lx]))
            chunk_per[(cx, cz)] = bytes(pb)

    # Exact per-chunk BDHC elevation plates (shifted by BASE_Y = 1.0)!
    chunk_bdhc = {
        (0, 0): ccmd.build_bdhc([
            ccmd.flat_plate(0, 0, 32, 32, BASE_Y + 0.0),
        ]),
        (1, 0): ccmd.build_bdhc([
            ccmd.flat_plate(0, 0, 10, 32, BASE_Y + 0.0),
            ccmd.flat_plate(10, 23, 32, 32, BASE_Y + 0.0),
            ccmd.flat_plate(10, 2, 30, 17, BASE_Y + 2.0),           # NE Library Hill Ridge (+2Y)
            ccmd.slope_z_plate(16, 16, 19, 18, BASE_Y + 2.0, BASE_Y + 1.0),  # Upper Library Stairs
            ccmd.flat_plate(10, 17, 22, 21, BASE_Y + 1.0),          # Mid Library Landing (+1Y)
            ccmd.slope_z_plate(12, 21, 15, 23, BASE_Y + 1.0, BASE_Y + 0.0),  # Lower Library Stairs
        ]),
        (0, 1): ccmd.build_bdhc([
            ccmd.flat_plate(0, 0, 32, 32, BASE_Y + 0.0),
        ]),
        (1, 1): ccmd.build_bdhc([
            ccmd.flat_plate(0, 0, 32, 16, BASE_Y + 0.0),
            ccmd.flat_plate(0, 16, 13, 32, BASE_Y + 0.0),
            ccmd.flat_plate(15, 16, 29, 28, BASE_Y + 1.0),          # SE Lunar Tear Shrine (+1Y)
            ccmd.slope_x_plate(13, 20, 15, 23, BASE_Y + 0.0, BASE_Y + 1.0),  # SE Shrine Steps (2 tiles deep)
        ]),
    }

    return chunk_quads, chunk_per, chunk_props, chunk_bdhc


def patch_map_matrix_2x2(mm0_bytes: bytes, slot_map: dict) -> bytes:
    """
    Patch matrix[0] cells (3,26),(4,26),(3,27),(4,27) to point seamlessly to our 4 Replicant Village chunks,
    all sharing header 411 and altitude 0 (zero load screens, seamless 64x64 streaming)!
    """
    buf = bytearray(mm0_bytes)
    w, h, has_hdr, has_alt = struct.unpack_from("<BBBB", buf, 0)
    name_len = buf[4]
    off_hdr = 5 + name_len
    n = w * h
    off_alt = off_hdr + (n * 2 if has_hdr else 0)
    off_map = off_alt + (n if has_alt else 0)

    for (mx, my), ld_id in slot_map.items():
        idx = my * w + mx
        if has_hdr:
            struct.pack_into("<H", buf, off_hdr + idx * 2, 411)
        if has_alt:
            buf[off_alt + idx] = 0
        struct.pack_into("<H", buf, off_map + idx * 2, ld_id)
    return bytes(buf)


def compile_and_inject_2x2(target_assets_dir):
    assert os.path.abspath(target_assets_dir).lower() != os.path.abspath(SRC_ASSETS).lower()
    assert "vitanum-fast-workers" in os.path.abspath(target_assets_dir).lower()

    # 1. Build warm NieR-palette map_tex_set[6] (+ 5 crisp DS 4bpp NieR brick/stone/moss/wood textures!)
    mts_ents, mts_fntb = ccmd.read_narc(os.path.join(SRC_ASSETS, r"fielddata\areadata\area_map_tex\map_tex_set.narc"))
    btx6_nier, tex_meta = build_nier_map_tex_set(mts_ents[6])
    mts_ents[6] = btx6_nier
    ccmd.write_narc(os.path.join(target_assets_dir, r"fielddata\areadata\area_map_tex\map_tex_set.narc"), mts_ents, mts_fntb)
    print(f"1) Wrote warm NieR map_tex_set[6] ({len(btx6_nier)}B)")

    # 2. Build warm-graded area_build[0] + areabm_texset[0]
    bm_ents, _ = ccmd.read_narc(os.path.join(SRC_ASSETS, r"fielddata\build_model\build_model.narc"))
    ab_ents, ab_fntb = ccmd.read_narc(os.path.join(SRC_ASSETS, r"fielddata\areadata\area_build_model\area_build.narc"))
    ats_ents, ats_fntb = ccmd.read_narc(os.path.join(SRC_ASSETS, r"fielddata\areadata\area_build_model\areabm_texset.narc"))
    new_ab0, new_ats0, prop_ids = build_nier_areabm_for_village(bm_ents, ab_ents, ats_ents)
    ab_ents[0] = new_ab0
    ats_ents[0] = new_ats0
    ccmd.write_narc(os.path.join(target_assets_dir, r"fielddata\areadata\area_build_model\area_build.narc"), ab_ents, ab_fntb)
    ccmd.write_narc(os.path.join(target_assets_dir, r"fielddata\areadata\area_build_model\areabm_texset.narc"), ats_ents, ats_fntb)
    print(f"2) Wrote warm NieR areabm_texset[0] ({len(new_ats0)}B, {len(prop_ids)} native props)")

    # 3. Build 64x64 world -> 4 seamless 32x32 chunks!
    tex_to_pal = {
        "lgreen": "lgreen", "lgreenp": "lgreenp", "hage": "hage",
        "nsand": "nsandp", "nsandp": "nsandp",
        "blueglay": "blueglay", "blueglayp": "blueglayp",
        "criff": "criff", "criffp": "criff", "ckado": "ckado",
        "newstep": "newstep", "bridge": "bridge", "nbridge": "bridge",
        "sea": "sea", "lake": "lake", "taki": "taki", "hamabe": "hamabe", "puddlep": "puddlep",
        "tree01": "tree01", "tree2_01": "tree2_01", "tshadow": "tshadow",
        "nectgr": "nectgrass", "shana": "shana", "nhana": "nhana", "imped": "imped",
        "nr_brick": "nr_brick", "nr_archtrim": "nr_archtrim", "nr_mossroof": "nr_mossroof",
        "nr_rampart": "nr_rampart", "nr_wood": "nr_wood",
    }

    chunk_quads, chunk_per, chunk_props, chunk_bdhc = build_world_64x64()
    ld_ents, ld_fntb = ccmd.read_narc(os.path.join(SRC_ASSETS, r"fielddata\land_data\land_data.narc"))

    # Assign 4 dedicated land_data slots for our 2x2 matrix at cells (3..4, 26..27)
    se_slot = len(ld_ents)
    ld_ents.append(b"")  # Fresh appended slot for SE chunk!
    chunk_to_slot = {
        (0, 0): 5,        # NW (cell 3, 26)
        (1, 0): 6,        # NE (cell 4, 26)
        (0, 1): 0,        # SW (cell 3, 27)
        (1, 1): se_slot,  # SE (cell 4, 27)
    }

    for (cx, cz), ld_id in chunk_to_slot.items():
        bmd = brv.build_native_bmd0(chunk_quads[(cx, cz)], tex_meta, tex_to_pal, model_name=f"rvil_{cx}_{cz}")
        pb  = chunk_per[(cx, cz)]
        prb = brv.pack_map_props(chunk_props[(cx, cz)])
        bd  = chunk_bdhc[(cx, cz)]
        hdr = struct.pack("<4I", len(pb), len(prb), len(bmd), len(bd))
        ld_ents[ld_id] = hdr + pb + prb + bmd + bd
        print(f"   Chunk ({cx},{cz}) -> land_data[{ld_id:3d}]: quads={len(chunk_quads[(cx,cz)]):4d} BMD0={len(bmd):5d}B props={len(chunk_props[(cx,cz)])} BDHC={len(bd)}B")

    ccmd.write_narc(os.path.join(target_assets_dir, r"fielddata\land_data\land_data.narc"), ld_ents, ld_fntb)

    # 4. Patch map_matrix[0] so cells (3..4, 26..27) form a seamless 2x2 Replicant Village!
    mm_ents, mm_fntb = ccmd.read_narc(os.path.join(SRC_ASSETS, r"fielddata\mapmatrix\map_matrix.narc"))
    mm_ents[0] = patch_map_matrix_2x2(mm_ents[0], {
        (3, 26): chunk_to_slot[(0, 0)],
        (4, 26): chunk_to_slot[(1, 0)],
        (3, 27): chunk_to_slot[(0, 1)],
        (4, 27): chunk_to_slot[(1, 1)],
    })
    ccmd.write_narc(os.path.join(target_assets_dir, r"fielddata\mapmatrix\map_matrix.narc"), mm_ents, mm_fntb)
    print("3) Patched map_matrix[0] 2x2 block (3..4, 26..27) seamlessly!")

    # 5. Patch mmodel[5] -> Devola & zone_event[390] -> Devola singing beside the Fountain!
    #    Origin of 2x2 block is cell (3, 26) -> global X = 3*32 + wx = 96 + wx, global Z = 26*32 + wz = 832 + wz!
    mmod_ents, mmod_fntb = ccmd.read_narc(os.path.join(SRC_ASSETS, r"data\mmodel\mmodel.narc"))
    mmod_ents[5] = ccmd.patch_mmodel_btx0_inplace(mmod_ents[5], r"K:\Platinum Vita\assets\custom\devola_popola\devola_overworld_sheet_32x32.png")
    ccmd.write_narc(os.path.join(target_assets_dir, r"data\mmodel\mmodel.narc"), mmod_ents, mmod_fntb)

    ze_ents, ze_fntb = ccmd.read_narc(os.path.join(SRC_ASSETS, r"fielddata\eventdata\zone_event.narc"))
    ze_ents[390] = ccmd.build_zone_event(
        objects=[
            {"id": 0, "gfx": 6, "x": 96 + 30, "z": 832 + 21, "y_tiles": BASE_Y, "dir": 1},  # Devola beside the Fountain!
        ],
        warps=[
            (96 + 50, 832 + 11, 412, 0),  # Popola's Library door warp!
        ],
    )
    ccmd.write_narc(os.path.join(target_assets_dir, r"fielddata\eventdata\zone_event.narc"), ze_ents, ze_fntb)
    print("4) SUCCESS: 2x2 (64x64) NieR: Replicant Village compiled and injected cleanly!")


if __name__ == "__main__":
    target = sys.argv[1] if len(sys.argv) > 1 else r"K:\Platinum Vita\local-data\vitanum-fast-workers\custom_preview\pref\ux0\data\VITAnum\assets"
    compile_and_inject_2x2(target)
