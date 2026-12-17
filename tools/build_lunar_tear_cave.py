#!/usr/bin/env python3
"""
Project VITAnum — Lunar Tear Cave (Native Platinum DS, Glitch-Free Polish)
A serene, atmospheric underground cavern overflowing with glowing white Lunar Tear flowers:
  - Preserves Game Freak's 100% byte-exact sculpted 3D Verity Cavern walls, curved grotto
    corners, cave entrance tunnel, daylight mouth, and pure-black cavern void directly from
    land_data[543] (MAP_HEADER_VERITY_CAVERN)!
  - Floor geometry strictly matches Game Freak's exact interior footprint (inside[z][x]) —
    ZERO wall Z-fighting and ZERO moss protruding outside curved cave walls!
  - Dedicated 16x16 pool shoreline textures (lt_pool_n, lt_pool_nw) — ZERO UV quadrant bleed
    dots, ZERO sliced player reflections (0x001D only on open mirror water tiles)!
  - True 1:1 native DS 16x16 pixel-art density for all white Lunar Tear flowers & 3D upright
    flower tufts — bold, crisp, hand-pixelled 5-petal snow-white blossoms with ZERO 1px aliasing!
  - Soft radial A5I3 ceiling moonlight shaft pouring down onto Devola and the central sanctuary.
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
FLOOR_Y = 16.0   # Exact Y coordinate of Verity Cavern's floor (1.0 tile)
POOL_Y  = -16.0  # Exact Y coordinate of Verity Cavern's reflective puddle plane!

KEEP_SHELL_MATS = [
    "dun_ent_lm22",
    "dun_dhole2_lm8",
    "dun_light_lm4",
    "dun_floor2_lm24",  # Crucial! Upper rock ledge cap (Y=32..48) sealing all stepped cave wall corners!
    "dun_wall_n_lm30",
    "dun_wall_e_lm27",
    "dun_wall_w_lm27",
    "dun_wall_s_lm27",
    "dun_wall_c_lm23",
    "lm2",
]


# =============================================================================
# 1. Color Grading & Safe 4bpp DS Texture Encoder
# =============================================================================
def remap_rgb555_palette(pal_bytes: bytes, fn) -> bytes:
    out = bytearray(len(pal_bytes))
    for i in range(0, len(pal_bytes), 2):
        c = struct.unpack_from("<H", pal_bytes, i)[0]
        r = (c & 31) * 255 // 31
        g = ((c >> 5) & 31) * 255 // 31
        b = ((c >> 10) & 31) * 255 // 31
        nr, ng, nb = fn(r, g, b)
        nc = ((max(0, min(255, int(nr))) >> 3) & 31) | \
             (((max(0, min(255, int(ng))) >> 3) & 31) << 5) | \
             (((max(0, min(255, int(nb))) >> 3) & 31) << 10)
        struct.pack_into("<H", out, i, nc)
    return bytes(out)


def grade_moonlit_cave_stone(r, g, b):
    """Cool serene moonlit slate-stone so snow-white Lunar Tear blossoms shine cleanly."""
    if r >= 245 and g >= 245 and b >= 245:
        return (212, 224, 236)  # Soften harsh clipped white on dun_dhole2 entrance arch
    lum = 0.299 * r + 0.587 * g + 0.114 * b
    nr = lum * 0.72 + r * 0.14 - 4
    ng = lum * 0.78 + g * 0.14 - 1
    nb = lum * 0.88 + b * 0.16 + 7
    return (max(0, min(255, nr)), max(0, min(255, ng)), max(0, min(255, nb)))


def grade_moonlit_puddle(r, g, b):
    """Serene pale moonlit subterranean spring water."""
    if b > r + 15:
        return (min(255, r * 0.82 + 22), min(255, g * 0.90 + 18), min(255, b * 0.96 + 14))
    return grade_moonlit_cave_stone(r, g, b)


def encode_ds_4bpp_texture(rgba: np.ndarray) -> tuple:
    """Safely encode an RGBA numpy array into crisp native DS 4bpp (fmt=3, 16-color RGB555)."""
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
        pal_rgb555.append(0)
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


# =============================================================================
# 2. Clean 1:1 Native DS Pixel-Art Textures (Zero Speckle Aliasing, Zero UV Bleed!)
# =============================================================================
def draw_crisp_lunar_tear(img: np.ndarray, cx: int, cy: int, size: int = 1, glow: bool = False, wrap: bool = True):
    """Draw a bold, clean native DS pixel-art 5-petal snow-white Lunar Tear blossom."""
    h, w, _ = img.shape
    c_hi   = (255, 255, 255, 255)
    c_mid  = (236, 246, 255, 255) if not glow else (250, 254, 255, 255)
    c_shd  = (182, 206, 226, 255) if not glow else (204, 224, 244, 255)
    c_core = (244, 234, 178, 255)
    c_leaf = (72, 112, 82, 255)
    c_ldk  = (40, 66, 50, 255)

    def put(dx, dy, col):
        px, py = cx + dx, cy + dy
        if wrap:
            px, py = px % w, py % h
        if 0 <= px < w and 0 <= py < h:
            img[py, px] = col

    if size == 0:
        # Clean 3x3 small white bud
        put(0, -1, c_hi); put(-1, 0, c_mid); put(1, 0, c_mid); put(0, 1, c_shd)
        put(0, 0, c_core)
    elif size == 1:
        # Crisp 5x5 star-petal Lunar Tear flower (native DS tile scale!)
        for dx, dy in ((-2, 1), (2, 1), (-1, 2), (1, 2)):
            put(dx, dy, c_ldk)
        for dx, dy in ((-2, 0), (2, 0), (0, 2)):
            put(dx, dy, c_leaf)
        for dx, dy in ((0, -2), (-2, -1), (2, -1)):
            put(dx, dy, c_mid)
        for dx, dy in ((0, -1), (-1, -1), (1, -1), (-1, 0), (1, 0)):
            put(dx, dy, c_hi)
        for dx, dy in ((-1, 1), (1, 1), (0, 1)):
            put(dx, dy, c_shd)
        put(0, 0, c_core)
    else:
        # Radiant 7x7 hero Lunar Tear blossom
        for dx, dy in ((-3, 1), (3, 1), (-2, 2), (2, 2), (0, 3)):
            put(dx, dy, c_ldk)
        for dx, dy in ((-2, 1), (2, 1), (-1, 2), (1, 2)):
            put(dx, dy, c_leaf)
        for dx, dy in ((0, -3), (-3, -1), (3, -1), (-2, 2), (2, 2)):
            put(dx, dy, c_shd)
        for dx, dy in ((0, -2), (-1, -2), (1, -2), (-2, -1), (2, -1), (-2, 0), (2, 0), (-1, 1), (1, 1), (0, 2)):
            put(dx, dy, c_mid)
        for dx, dy in ((0, -1), (-1, -1), (1, -1), (-1, 0), (1, 0), (0, 1)):
            put(dx, dy, c_hi)
        put(0, 0, c_core)


def make_lunar_tear_textures(stone_pal_rgb: list) -> dict:
    """Create crisp 1:1 native DS pixel-art textures with ZERO sub-quadrant UV bleed."""
    st_dk = stone_pal_rgb[0]
    st_md = stone_pal_rgb[2]
    st_lt = stone_pal_rgb[3]

    # Calm deep moonlit cavern moss palette (smooth, never noisy)
    ms_dk = (40, 62, 50)
    ms_md = (50, 78, 60)
    ms_lt = (64, 96, 74)
    ms_hi = (78, 114, 88)

    # 1. `lt_moss` (16x16 seamless dark mossy floor)
    moss = np.zeros((16, 16, 4), dtype=np.uint8)
    moss[:, :, 3] = 255
    for y in range(16):
        for x in range(16):
            v = (x * 7 + y * 13 + (x ^ y) * 5) % 12
            moss[y, x, :3] = ms_dk if v < 3 else (ms_md if v < 8 else (ms_lt if v < 11 else ms_hi))

    # 2. Dedicated 16x16 stone -> moss transitions (NO 32x32 quadrant bleed ever possible!)
    #    `lt_moss_n`: stone along top (y=0..4), organic mossy edge below
    #    `lt_moss_nw`: stone along top & left, rounded mossy corner bottom-right
    def make_stone_bg():
        bg = np.zeros((16, 16, 4), dtype=np.uint8)
        bg[:, :, 3] = 255
        for y in range(16):
            for x in range(16):
                v = (x * 5 + y * 11 + (x ^ y) * 3) % 7
                bg[y, x, :3] = st_dk if v < 2 else (st_md if v < 5 else st_lt)
        return bg

    moss_n = make_stone_bg()
    for y in range(16):
        for x in range(16):
            edge = 4.2 + math.sin(x * 0.85) * 1.1
            if y >= edge + 1.2:
                moss_n[y, x, :3] = moss[y, x, :3]
            elif y >= edge:
                moss_n[y, x, :3] = ms_dk

    moss_nw = make_stone_bg()
    for y in range(16):
        for x in range(16):
            d = math.hypot(15 - x, 15 - y)
            wob = ((x * 3 + y * 5) % 3) * 0.55
            if d < 10.8 + wob:
                moss_nw[y, x, :3] = moss[y, x, :3]
            elif d < 12.1 + wob:
                moss_nw[y, x, :3] = ms_dk

    # 3. Dedicated 16x16 pool shoreline overlays (`lt_pool_n`, `lt_pool_nw`, c0=1 transparent water half!)
    #    Because each is a standalone 16x16 texture with CLAMP_S/T, ZERO neighbor-quadrant black dots can EVER bleed!
    wet_rim = (42, 58, 70)
    foam_hi = (166, 200, 232)

    pool_n = np.zeros((16, 16, 4), dtype=np.uint8)
    for y in range(16):
        for x in range(16):
            edge = 4.2 + math.sin(x * 0.78) * 1.0
            if y < edge:
                pool_n[y, x, :3] = moss[y, x, :3]; pool_n[y, x, 3] = 255
            elif y < edge + 1.5:
                pool_n[y, x, :3] = wet_rim; pool_n[y, x, 3] = 255
            elif y < edge + 2.4:
                pool_n[y, x, :3] = foam_hi; pool_n[y, x, 3] = 255

    pool_nw = np.zeros((16, 16, 4), dtype=np.uint8)
    for y in range(16):
        for x in range(16):
            d = math.hypot(15 - x, 15 - y)
            wob = ((x * 3 + y * 7) % 3) * 0.40
            if d > 11.4 + wob:
                pool_nw[y, x, :3] = moss[y, x, :3]; pool_nw[y, x, 3] = 255
            elif d > 9.8 + wob:
                pool_nw[y, x, :3] = wet_rim; pool_nw[y, x, 3] = 255
            elif d > 8.8 + wob:
                pool_nw[y, x, :3] = foam_hi; pool_nw[y, x, 3] = 255

    # 4. Lush white Lunar Tear meadow carpets (32x32 mapped across 2x2 tiles = true 1:1 16px/tile DS pixel density!)
    bed_a = np.zeros((32, 32, 4), dtype=np.uint8)
    for y in range(32):
        for x in range(32):
            bed_a[y, x] = moss[y % 16, x % 16]
    for cx, cy, sz in [(5, 5, 1), (17, 4, 0), (26, 8, 1), (11, 15, 1), (22, 18, 0), (5, 25, 1), (16, 26, 1), (27, 26, 0)]:
        draw_crisp_lunar_tear(bed_a, cx, cy, sz, glow=False)

    bed_b = np.zeros((32, 32, 4), dtype=np.uint8)
    for y in range(32):
        for x in range(32):
            bed_b[y, x] = moss[(y + 7) % 16, (x + 5) % 16]
    for cx, cy, sz in [(8, 6, 1), (22, 5, 1), (4, 17, 0), (16, 14, 1), (28, 17, 1), (10, 26, 1), (23, 27, 1)]:
        draw_crisp_lunar_tear(bed_b, cx, cy, sz, glow=False)

    # Central sanctuary carpet (EXACT same deep moss base -> zero tile edge; denser, larger radiant blossoms!)
    bed_glow = np.zeros((32, 32, 4), dtype=np.uint8)
    for y in range(32):
        for x in range(32):
            bed_glow[y, x] = moss[(y + 3) % 16, (x + 11) % 16]
    for cx, cy, sz in [(6, 6, 2), (19, 6, 1), (27, 7, 1), (13, 15, 2), (25, 16, 1), (5, 21, 1), (18, 25, 2), (8, 28, 1), (27, 26, 1)]:
        draw_crisp_lunar_tear(bed_glow, cx, cy, sz, glow=True)

    # 5. `lt_petals` (16x16 c0=1 drifting fallen snow-white petals on stone walkway)
    petals = np.zeros((16, 16, 4), dtype=np.uint8)
    for px, py, col in [
        (3, 4, (248, 252, 255, 255)), (4, 4, (206, 224, 240, 255)),
        (11, 6, (255, 255, 255, 255)), (11, 7, (202, 220, 238, 255)),
        (6, 12, (244, 250, 255, 255)), (7, 12, (244, 250, 255, 255)), (7, 13, (194, 214, 234, 255)),
    ]:
        petals[py, px] = col

    # 6. TRUE 16x16 NATIVE-RESOLUTION 3D UPRIGHT WHITE LUNAR TEAR CLUMPS! (Zero 1px hairline aliasing!)
    def make_16x16_clump(blooms, tall=False):
        sp = np.zeros((16, 16, 4), dtype=np.uint8)
        c_ldk = (38, 64, 48, 255)
        c_lmd = (64, 104, 74, 255)
        c_lhi = (94, 138, 102, 255)
        # Chunky, readable 2px leafy cushion at bottom (y=10..15) so it sits cleanly on the moss!
        for x in range(3, 13):
            sp[14, x] = c_ldk
            sp[13, x] = c_lmd if (x % 2 == 0) else c_ldk
        for x in range(4, 12):
            sp[12, x] = c_lhi if (x in (5, 7, 10)) else c_lmd
        for x in range(5, 11):
            sp[11, x] = c_lmd
        # Bold 2px stems up to each white blossom
        for bx, by, sz in blooms:
            for y in range(by + 1, 13):
                sp[y, bx] = c_lmd
                if bx + 1 < 15:
                    sp[y, bx + 1] = c_ldk
        # Crisp glowing 5-petal white Lunar Tear heads!
        for bx, by, sz in blooms:
            draw_crisp_lunar_tear(sp, bx, by, sz, glow=tall, wrap=False)
        return sp

    sprig_a  = make_16x16_clump([(5, 8, 1), (11, 6, 1)], tall=False)
    sprig_b  = make_16x16_clump([(4, 7, 1), (9, 5, 1), (12, 9, 0)], tall=False)
    big_blm  = make_16x16_clump([(5, 6, 1), (10, 5, 2)], tall=True)

    return {
        "lt_moss": moss,
        "lt_moss_n": moss_n,
        "lt_moss_nw": moss_nw,
        "lt_pool_n": pool_n,
        "lt_pool_nw": pool_nw,
        "lt_bed_a": bed_a,
        "lt_bed_b": bed_b,
        "lt_bed_glow": bed_glow,
        "lt_petals": petals,
        "lt_sprig_a": sprig_a,
        "lt_sprig_b": sprig_b,
        "lt_big_bloom": big_blm,
    }


# =============================================================================
# 3. Extract Byte-Exact Verity Cavern Shell Materials + Display Lists
# =============================================================================
def extract_verity_shell(ld543_bytes: bytes) -> dict:
    per_sz, prop_sz, bmd_sz, bdhc_sz = struct.unpack_from("<4I", ld543_bytes, 0)
    orig_per  = ld543_bytes[16 : 16 + per_sz]
    bmd       = ld543_bytes[16 + per_sz + prop_sz : 16 + per_sz + prop_sz + bmd_sz]
    orig_bdhc = ld543_bytes[16 + per_sz + prop_sz + bmd_sz :]

    mdl0_off = struct.unpack_from("<I", bmd, 16)[0]
    mdl0 = bmd[mdl0_off:]
    cnt = mdl0[9]
    first_mdl_rel = struct.unpack_from("<I", mdl0, 8 + 4 + 4 + (cnt + 1) * 4 + 4)[0]
    mdl = mdl0[first_mdl_rel:]
    tot_sz, sbc_off, mat_off, shp_off, evp_off = struct.unpack_from("<5I", mdl, 0)

    def read_dict(buf, off):
        c = buf[off + 1]
        d_off = off + 4 + 4 + (c + 1) * 4
        esz = struct.unpack_from("<H", buf, d_off)[0]
        vals = [struct.unpack_from("<I", buf, d_off + 4 + i * esz)[0] for i in range(c)]
        n_off = d_off + 4 + c * esz
        names = [buf[n_off + i * 16 : n_off + (i + 1) * 16].rstrip(b"\x00").decode("latin1") for i in range(c)]
        return list(zip(names, vals))

    mats = read_dict(mdl, mat_off + 4)
    shps = read_dict(mdl, shp_off)

    p = sbc_off
    mat_to_shp = {}
    cur_mat = None
    while p < mat_off:
        op = mdl[p]; base = op & 0x1F
        if base == 0x01: break
        elif base in (0x00, 0x0B): p += 1
        elif base == 0x02: p += 3
        elif base in (0x03, 0x04):
            if base == 0x04: cur_mat = mdl[p + 1]
            p += 2
        elif base == 0x05: mat_to_shp[cur_mat] = mdl[p + 1]; p += 2
        elif base == 0x06:
            flg = op >> 5
            p += 4 + (1 if (flg & 1) else 0) + (1 if (flg & 2) else 0)
        else: p += 1

    ofs_tex_d, ofs_pal_d = struct.unpack_from("<HH", mdl, mat_off)

    def read_bind(off):
        c = mdl[off + 1]
        d_off = off + 4 + 4 + (c + 1) * 4
        esz = struct.unpack_from("<H", buf := mdl, d_off)[0]
        vals = [struct.unpack_from("<HBB", buf, d_off + 4 + i * esz) for i in range(c)]
        n_off = d_off + 4 + c * esz
        names = [buf[n_off + i * 16 : n_off + (i + 1) * 16].rstrip(b"\x00").decode("latin1") for i in range(c)]
        rev = {}
        for nm, (o, n, _) in zip(names, vals):
            for mi in mdl[mat_off + o : mat_off + o + n]:
                rev[mi] = nm
        return rev

    m2tex = read_bind(mat_off + ofs_tex_d)
    m2pal = read_bind(mat_off + ofs_pal_d)

    shell_items = []
    for mi, (mname, mrel) in enumerate(mats):
        if mname not in KEEP_SHELL_MATS:
            continue
        si = mat_to_shp[mi]
        _, srel = shps[si]
        mat_raw = mdl[mat_off + mrel : mat_off + mrel + 44]
        _, _, shp_flg, ofs_dl, sz_dl = struct.unpack_from("<HHIII", mdl, shp_off + srel)
        dl_raw = mdl[shp_off + srel + ofs_dl : shp_off + srel + ofs_dl + sz_dl]
        shell_items.append({
            "mat_name": mname,
            "tex_name": m2tex.get(mi),
            "pal_name": m2pal.get(mi),
            "mat_raw": mat_raw,
            "shp_flag": shp_flg,
            "dl_raw": dl_raw,
        })

    return {"orig_per": orig_per, "orig_bdhc": orig_bdhc, "shell_items": shell_items}


# =============================================================================
# 4. Spliced Native BMD0 Builder
# =============================================================================
def build_spliced_cave_bmd0(shell_items: list, custom_quads: list, tex_meta: dict, tex_to_pal: dict, model_name="lt_cave") -> bytes:
    pos_scale = 64.0
    inv_pos_scale = 1.0 / pos_scale

    order_rank = {
        "puddle_b": 0,
        "dun_floor": 1, "dun_floor2": 2,
        "lt_moss": 3, "lt_moss_n": 4, "lt_moss_nw": 4,
        "lt_bed_a": 5, "lt_bed_b": 6, "lt_bed_glow": 7,
        "lt_pool_n": 8, "lt_pool_nw": 8,
        "lt_petals": 9,
        "lt_sprig_a": 10, "lt_sprig_b": 11, "lt_big_bloom": 12,
        "lt_sunbeam": 20, "dun_light": 21,
    }

    by_mat = {}
    for q in custom_quads:
        key = (q["tex"], q["poly_attr"])
        by_mat.setdefault(key, []).append(q)

    custom_keys = sorted(by_mat.keys(), key=lambda k: (order_rank.get(k[0], 15), k[0], k[1]))

    def pack_vtx16(v):
        return max(-32768, min(32767, int(round(v * inv_pos_scale * 4096.0))))

    def pack_tc(uv, w, h):
        s = max(-32768, min(32767, int(round(uv[0] * w * 16.0))))
        t = max(-32768, min(32767, int(round(uv[1] * h * 16.0))))
        return (s & 0xFFFF) | ((t & 0xFFFF) << 16)

    def pack_rgb555_col(shade):
        c = max(0, min(31, int(round(shade * 31.0))))
        return c | (c << 5) | (c << 10)

    def encode_quads_dl(qlist, tw, th):
        flat_grid = {}
        keep_raw = []
        for q in qlist:
            pts = q["pts"]
            if (q["tex"] in ("dun_floor", "lt_moss", "lt_bed_a", "lt_bed_b", "lt_bed_glow")
                    and pts[0][1] == pts[1][1] == pts[2][1] == pts[3][1]
                    and abs((pts[1][0] - pts[0][0]) - 16.0) < 0.01
                    and abs((pts[3][2] - pts[0][2]) - 16.0) < 0.01):
                ix = int(round((pts[0][0] + 256.0) / 16.0))
                iz = int(round((pts[0][2] + 256.0) / 16.0))
                scale_u = q["uvs"][1][0] - q["uvs"][0][0]
                flat_grid[(ix, iz)] = (pts[0][1], q["shade"], scale_u)
            else:
                keep_raw.append(q)

        merged_quads = list(keep_raw)
        if flat_grid:
            visited = set()
            for (ix, iz) in sorted(flat_grid.keys(), key=lambda p: (p[1], p[0])):
                if (ix, iz) in visited:
                    continue
                y0, sh, su = flat_grid[(ix, iz)]
                w = 1
                while (ix + w, iz) in flat_grid and (ix + w, iz) not in visited and flat_grid[(ix + w, iz)] == (y0, sh, su):
                    w += 1
                h = 1
                while all((ix + dx, iz + h) in flat_grid and (ix + dx, iz + h) not in visited and flat_grid[(ix + dx, iz + h)] == (y0, sh, su) for dx in range(w)):
                    h += 1
                for dz in range(h):
                    for dx in range(w):
                        visited.add((ix + dx, iz + dz))
                x0 = ix * 16.0 - 256.0
                z0 = iz * 16.0 - 256.0
                x1 = (ix + w) * 16.0 - 256.0
                z1 = (iz + h) * 16.0 - 256.0
                u0 = (ix * su) % 1.0
                v0 = (iz * su) % 1.0
                merged_quads.append({
                    "pts": ((x0, y0, z0), (x1, y0, z0), (x1, y0, z1), (x0, y0, z1)),
                    "uvs": ((u0, v0), (u0 + w * su, v0), (u0 + w * su, v0 + h * su), (u0, v0 + h * su)),
                    "shade": sh,
                })

        dl = bytearray()
        cmds, args = [], []

        def emit(cmd, *a):
            cmds.append(cmd)
            args.extend(a)
            if len(cmds) == 4:
                dl.extend(bytes(cmds))
                for val in args:
                    dl.extend(struct.pack("<I", val & 0xFFFFFFFF))
                cmds.clear()
                args.clear()

        emit(0x40, 1)
        last_col = -1
        for q in merged_quads:
            col = pack_rgb555_col(q["shade"])
            if col != last_col:
                emit(0x20, col)
                last_col = col
            for pt, uv in zip(q["pts"], q["uvs"]):
                emit(0x22, pack_tc(uv, tw, th))
                vx, vy, vz = pack_vtx16(pt[0]), pack_vtx16(pt[1]), pack_vtx16(pt[2])
                emit(0x23, (vx & 0xFFFF) | ((vy & 0xFFFF) << 16), vz & 0xFFFF)
        emit(0x41)
        if cmds:
            while len(cmds) < 4:
                cmds.append(0x00)
            dl.extend(bytes(cmds))
            for val in args:
                dl.extend(struct.pack("<I", val & 0xFFFFFFFF))
        return bytes(dl)

    entries = []
    shell_opaque = [s for s in shell_items if s["tex_name"] != "dun_light"]
    shell_light  = [s for s in shell_items if s["tex_name"] == "dun_light"]

    # Standalone clamped textures (ZERO UV edge wrap bleed!)
    clamped_texs = {"lt_pool_n", "lt_pool_nw", "lt_moss_n", "lt_moss_nw", "lt_sprig_a", "lt_sprig_b", "lt_big_bloom", "lt_petals", "lt_sunbeam"}

    def make_custom_entry(idx_tag, tex, poly_attr, qlist):
        tw, th, _, _ = tex_meta[tex]
        pal = tex_to_pal.get(tex, tex)
        dl = encode_quads_dl(qlist, tw, th)
        diff_amb  = 0x7FFF8000
        spec_emi  = 0x00000000
        poly_mask = 0x3F1FF8FF
        # Repeat S|T (0x00030000) for tiled grounds; Clamp S|T (0x00000000) for edges/sprites/sunbeam!
        tex_param = 0x00000000 if tex in clamped_texs else 0x00030000
        tex_mask  = 0xFFFFFFFF
        mat_raw = struct.pack(
            "<2H6I4H2i",
            0, 44, diff_amb, spec_emi, poly_attr, poly_mask,
            tex_param, tex_mask, 0, 0x1FCE, tw, th, 0x1000, 0x1000,
        )
        assert len(mat_raw) == 44
        mname = f"{tex[:11]}_{idx_tag}"[:16]
        return {
            "mat_name": mname, "tex_name": tex, "pal_name": pal,
            "mat_raw": mat_raw, "shp_flag": 0x00000006, "dl_raw": dl,
        }

    for idx, key in enumerate(custom_keys):
        if key[0] == "puddle_b":
            entries.append(make_custom_entry(f"c{idx}", key[0], key[1], by_mat[key]))
    for s in shell_opaque:
        entries.append(s)
    for idx, key in enumerate(custom_keys):
        if key[0] not in ("puddle_b", "dun_light", "lt_sunbeam"):
            entries.append(make_custom_entry(f"c{idx}", key[0], key[1], by_mat[key]))
    for s in shell_light:
        entries.append(s)
    for idx, key in enumerate(custom_keys):
        if key[0] in ("dun_light", "lt_sunbeam"):
            entries.append(make_custom_entry(f"c{idx}", key[0], key[1], by_mat[key]))

    num_mats = len(entries)
    node_dict = ccmd.build_res_dict([("map_root", struct.pack("<I", 40))])
    node_sec = node_dict + struct.pack("<HH", 0xF807, 0x1000)

    sbc = bytearray()
    sbc.extend(bytes([0x26, 0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0x01, 0x0B]))
    for i in range(num_mats):
        sbc.extend(bytes([0x04, i, 0x05, i]))
    sbc.extend(bytes([0x2B, 0x01]))
    while len(sbc) % 4 != 0:
        sbc.append(0x00)

    tex_groups, pal_groups = {}, {}
    for i, e in enumerate(entries):
        if e["tex_name"]: tex_groups.setdefault(e["tex_name"], []).append(i)
        if e["pal_name"]: pal_groups.setdefault(e["pal_name"], []).append(i)
    tex_names, pal_names = sorted(tex_groups.keys()), sorted(pal_groups.keys())

    ofs_tex_dict = 4 + len(ccmd.build_res_dict([(e["mat_name"], b"\x00\x00\x00\x00") for e in entries]))
    ofs_pal_dict = ofs_tex_dict + len(ccmd.build_res_dict([(tn, b"\x00\x00\x00\x00") for tn in tex_names]))
    idx_lists_off = ofs_pal_dict + len(ccmd.build_res_dict([(pn, b"\x00\x00\x00\x00") for pn in pal_names]))

    idx_blob = bytearray()
    tex_dict_entries, pal_dict_entries = [], []
    for tn in tex_names:
        o = idx_lists_off + len(idx_blob)
        ms = tex_groups[tn]; idx_blob.extend(bytes(ms))
        tex_dict_entries.append((tn, struct.pack("<HBB", o, len(ms), 0)))
    for pn in pal_names:
        o = idx_lists_off + len(idx_blob)
        ms = pal_groups[pn]; idx_blob.extend(bytes(ms))
        pal_dict_entries.append((pn, struct.pack("<HBB", o, len(ms), 0)))
    while (idx_lists_off + len(idx_blob)) % 4 != 0:
        idx_blob.append(0)

    mat_data_start = idx_lists_off + len(idx_blob)
    mat_sec = bytearray()
    mat_sec.extend(struct.pack("<HH", ofs_tex_dict, ofs_pal_dict))
    mat_sec.extend(ccmd.build_res_dict([(e["mat_name"], struct.pack("<I", mat_data_start + i * 44)) for i, e in enumerate(entries)]))
    mat_sec.extend(ccmd.build_res_dict(tex_dict_entries))
    mat_sec.extend(ccmd.build_res_dict(pal_dict_entries))
    mat_sec.extend(idx_blob)
    for e in entries:
        mat_sec.extend(e["mat_raw"])

    shp_names = [f"poly_{i}" for i in range(num_mats)]
    shp_hdrs_start = len(ccmd.build_res_dict([(sn, b"\x00\x00\x00\x00") for sn in shp_names]))
    dl_blob_start  = shp_hdrs_start + num_mats * 16
    shp_dict_entries, shp_hdrs, dl_blob = [], bytearray(), bytearray()
    for i, e in enumerate(entries):
        hdr_off = shp_hdrs_start + i * 16
        dl_off  = dl_blob_start + len(dl_blob)
        dl = e["dl_raw"]
        shp_dict_entries.append((shp_names[i], struct.pack("<I", hdr_off)))
        shp_hdrs.extend(struct.pack("<HHIII", 0, 16, e["shp_flag"], dl_off - hdr_off, len(dl)))
        dl_blob.extend(dl)
        while len(dl_blob) % 4 != 0:
            dl_blob.append(0)
    shp_sec = ccmd.build_res_dict(shp_dict_entries) + shp_hdrs + dl_blob

    sbc_off = 20 + 44 + len(node_sec)
    mat_off = sbc_off + len(sbc)
    shp_off = mat_off + len(mat_sec)
    mdl_tot = shp_off + len(shp_sec)

    mdl_info = struct.pack(
        "<8B2i4H6H2i",
        0, 0, 0, 1, num_mats, num_mats, 1, 0,
        int(round(pos_scale * 4096.0)), int(round(inv_pos_scale * 4096.0)),
        num_mats * 4, num_mats, 0, num_mats,
        0xFE00, 0xFFE0, 0xFE00, 0x0400, 0x0200, 0x0400,
        int(round(pos_scale * 4096.0)), int(round(inv_pos_scale * 4096.0)),
    )
    assert len(mdl_info) == 44
    mdl = struct.pack("<5I", mdl_tot, sbc_off, mat_off, shp_off, mdl_tot) + mdl_info + node_sec + sbc + mat_sec + shp_sec
    mdl_dict = ccmd.build_res_dict([(model_name, struct.pack("<I", 8 + 40))])
    mdl0_body = mdl_dict + mdl
    mdl0 = b"MDL0" + struct.pack("<I", 8 + len(mdl0_body)) + mdl0_body
    bmd0 = struct.pack("<4sHHIHHI", b"BMD0", 0xFEFF, 0x0002, 20 + len(mdl0), 16, 1, 20) + mdl0
    assert len(bmd0) < 0xF000, f"BMD0 {len(bmd0)}B exceeds 60KB cap!"
    return bmd0


# =============================================================================
# 5. Build the Glitch-Free Lunar Tear Cave Scene!
# =============================================================================
def build_lunar_tear_cave_scene(orig_per: bytes):
    W, H = 32, 32
    per = [[struct.unpack_from("<H", orig_per, (z * 32 + x) * 2)[0] for x in range(W)] for z in range(H)]

    inside = [[False] * W for _ in range(H)]
    for z in range(H):
        for x in range(W):
            if per[z][x] == 0x001D:
                per[z][x] = 0x0000
            if (per[z][x] & 0x8000) == 0:
                inside[z][x] = True

    kind = [["stone"] * W for _ in range(H)]

    # 1. Blanket the circular cavern amphitheater (z <= 22) in lush Lunar Tear flower beds!
    for z in range(2, 23):
        for x in range(2, 27):
            if inside[z][x]:
                kind[z][x] = "bed_a" if (((x // 3) + (z // 3)) % 2 == 0) else "bed_b"

    # 2. Carve two clean, smoothly rounded crystal mirror pools (minimum 2-tile spans -> ZERO square 1-tile ears!)
    west_pool = [
        (7, 13), (8, 13), (9, 13), (10, 13),
        (6, 14), (7, 14), (8, 14), (9, 14), (10, 14), (11, 14),
        (6, 15), (7, 15), (8, 15), (9, 15), (10, 15), (11, 15),
        (7, 16), (8, 16), (9, 16), (10, 16), (11, 16),
        (8, 17), (9, 17), (10, 17),
    ]
    east_pool = [
        (19, 11), (20, 11), (21, 11), (22, 11),
        (19, 12), (20, 12), (21, 12), (22, 12),
        (19, 13), (20, 13), (21, 13), (22, 13),
        (20, 14), (21, 14), (22, 14),
    ]
    for px, pz in west_pool + east_pool:
        if inside[pz][px]:
            kind[pz][px] = "pool"

    # 3. Winding natural stone footpath from South Entrance -> Central Sanctuary!
    for z in range(22, 30):
        for x in range(13, 16):
            if inside[z][x]:
                kind[z][x] = "stone"
    for px, pz in [
        (13, 21), (14, 21), (15, 21),
        (13, 20), (14, 20), (15, 20),
        (14, 19), (15, 19), (14, 18), (15, 18),
        (14, 17), (15, 17), (14, 16), (15, 16),
        (14, 15), (15, 15), (14, 14), (15, 14),
    ]:
        if inside[pz][px]:
            kind[pz][px] = "stone"

    # 4. Central Illuminated Lunar Tear Sanctuary Clearing around Devola (14, 9)!
    for z in range(6, 14):
        for x in range(10, 19):
            if not inside[z][x] or kind[z][x] == "pool":
                continue
            if math.hypot((x - 14.2) * 0.92, (z - 9.8) * 1.02) <= 3.4:
                kind[z][x] = "sanctuary"
    for px, pz in [(14, 13), (15, 13), (14, 12), (14, 11)]:
        kind[pz][px] = "stone"

    def is_pool(x, z):
        return 0 <= x < W and 0 <= z < H and kind[z][x] == "pool"

    def is_mossy(x, z):
        if not (0 <= x < W and 0 <= z < H):
            return False
        if not inside[z][x]:
            return True
        return kind[z][x] in ("moss", "bed_a", "bed_b", "sanctuary")

    # Assign 0x001D (live mirror reflection) ONLY to pure interior open-water pool tiles
    # (never under overhanging mossy edge masks -> ZERO sliced reflections!)
    for z in range(H):
        for x in range(W):
            if kind[z][x] == "pool":
                n_p = is_pool(x, z - 1); s_p = is_pool(x, z + 1)
                w_p = is_pool(x - 1, z); e_p = is_pool(x + 1, z)
                if n_p and s_p and w_p and e_p:
                    per[z][x] = 0x001D
                else:
                    per[z][x] = 0x0000  # Walkable shallow shoreline edge, reflection triggers cleanly once in water!

    quads = []

    def add_q(p0, p1, p2, p3, tex, uv0, uv1, uv2, uv3, shade=1.0, poly_attr=0x001F80C0):
        pts = tuple((p[0] * 16.0 - 256.0, p[1], p[2] * 16.0 - 256.0) for p in (p0, p1, p2, p3))
        quads.append({"pts": pts, "uvs": (uv0, uv1, uv2, uv3), "tex": tex, "shade": shade, "poly_attr": poly_attr})

    # A. Crystal-blue mirror planes (puddle_b) tightly scoped under the two pools (zero wall bleed, full north parallax!)
    add_q((5.0, POOL_Y, 9.5), (12.2, POOL_Y, 9.5), (12.2, POOL_Y, 17.5), (5.0, POOL_Y, 17.5),
          "puddle_b", (0, 0), (1, 0), (1, 1), (0, 1), shade=1.0, poly_attr=0x001F80C1)
    add_q((6.5, POOL_Y, 17.3), (12.2, POOL_Y, 17.3), (12.2, POOL_Y, 18.6), (6.5, POOL_Y, 18.6),
          "puddle_b", (0, 0), (1, 0), (1, 1), (0, 1), shade=1.0, poly_attr=0x001F80C1)
    add_q((18.0, POOL_Y, 8.8), (23.6, POOL_Y, 8.8), (23.6, POOL_Y, 16.4), (18.0, POOL_Y, 16.4),
          "puddle_b", (0, 0), (1, 0), (1, 1), (0, 1), shade=1.0, poly_attr=0x001F80C1)

    # Helper to emit a dedicated 16x16 clamped directional edge/corner texture (ZERO UV quadrant bleed!)
    def emit_edge_16(x, z, tex_n, tex_nw, n_same, s_same, w_same, e_same, shade=0.98):
        if (not n_same) and (not w_same) and s_same and e_same:
            add_q((x, FLOOR_Y, z), (x+1, FLOOR_Y, z), (x+1, FLOOR_Y, z+1), (x, FLOOR_Y, z+1),
                  tex_nw, (0, 0), (1, 0), (1, 1), (0, 1), shade)
            return True
        if (not n_same) and (not e_same) and s_same and w_same:
            add_q((x, FLOOR_Y, z), (x+1, FLOOR_Y, z), (x+1, FLOOR_Y, z+1), (x, FLOOR_Y, z+1),
                  tex_nw, (1, 0), (0, 0), (0, 1), (1, 1), shade)
            return True
        if (not s_same) and (not w_same) and n_same and e_same:
            add_q((x, FLOOR_Y, z), (x+1, FLOOR_Y, z), (x+1, FLOOR_Y, z+1), (x, FLOOR_Y, z+1),
                  tex_nw, (0, 1), (1, 1), (1, 0), (0, 0), shade)
            return True
        if (not s_same) and (not e_same) and n_same and w_same:
            add_q((x, FLOOR_Y, z), (x+1, FLOOR_Y, z), (x+1, FLOOR_Y, z+1), (x, FLOOR_Y, z+1),
                  tex_nw, (1, 1), (0, 1), (0, 0), (1, 0), shade)
            return True
        if (not n_same) and s_same:
            add_q((x, FLOOR_Y, z), (x+1, FLOOR_Y, z), (x+1, FLOOR_Y, z+1), (x, FLOOR_Y, z+1),
                  tex_n, (0, 0), (1, 0), (1, 1), (0, 1), shade)
            return True
        if (not s_same) and n_same:
            add_q((x, FLOOR_Y, z), (x+1, FLOOR_Y, z), (x+1, FLOOR_Y, z+1), (x, FLOOR_Y, z+1),
                  tex_n, (0, 1), (1, 1), (1, 0), (0, 0), shade)
            return True
        if (not w_same) and e_same:
            add_q((x, FLOOR_Y, z), (x+1, FLOOR_Y, z), (x+1, FLOOR_Y, z+1), (x, FLOOR_Y, z+1),
                  tex_n, (0, 0), (0, 1), (1, 1), (1, 0), shade)
            return True
        if (not e_same) and w_same:
            add_q((x, FLOOR_Y, z), (x+1, FLOOR_Y, z), (x+1, FLOOR_Y, z+1), (x, FLOOR_Y, z+1),
                  tex_n, (0, 1), (0, 0), (1, 0), (1, 1), shade)
            return True
        return False

    # B. Cavern Floor Tiles — inside[z][x] PLUS exact inner concave elbow tiles (>=2 orthogonal inside neighbors)
    #    which sit underneath Game Freak's curved concave dun_wall_c corners (seals 100% of inner elbow triangles
    #    with ZERO outer wall bleed)!
    rng = random.Random(2010)
    for z in range(H):
        for x in range(W):
            if not inside[z][x]:
                adj_in = sum(1 for dx, dz in ((-1, 0), (1, 0), (0, -1), (0, 1))
                             if 0 <= x + dx < W and 0 <= z + dz < H and inside[z + dz][x + dx])
                if adj_in >= 2:
                    tex = "dun_floor" if z >= 22 else "lt_moss"
                    add_q((x, FLOOR_Y, z), (x + 1, FLOOR_Y, z), (x + 1, FLOOR_Y, z + 1), (x, FLOOR_Y, z + 1),
                          tex, (0, 0), (1, 0), (1, 1), (0, 1), shade=0.88)
                continue
            k = kind[z][x]
            if k == "pool":
                emit_edge_16(x, z, "lt_pool_n", "lt_pool_nw",
                             is_pool(x, z - 1), is_pool(x, z + 1), is_pool(x - 1, z), is_pool(x + 1, z), shade=0.98)
                continue
            if k == "stone":
                tex = "dun_floor2" if ((x * 3 + z * 5) % 7 == 0) else "dun_floor"
                add_q((x, FLOOR_Y, z), (x + 1, FLOOR_Y, z), (x + 1, FLOOR_Y, z + 1), (x, FLOOR_Y, z + 1),
                      tex, (0, 0), (1, 0), (1, 1), (0, 1), shade=0.98)
                if (13 <= z <= 27 and rng.random() < 0.34) or (z in (11, 12) and x == 14):
                    add_q((x, FLOOR_Y + 0.35, z), (x + 1, FLOOR_Y + 0.35, z),
                          (x + 1, FLOOR_Y + 0.35, z + 1), (x, FLOOR_Y + 0.35, z + 1),
                          "lt_petals", (0, 0), (1, 0), (1, 1), (0, 1), shade=1.0)
                continue

            # Mossy White Lunar Tear Flower Beds:
            n_m = is_mossy(x, z - 1) or is_pool(x, z - 1)
            s_m = is_mossy(x, z + 1) or is_pool(x, z + 1)
            w_m = is_mossy(x - 1, z) or is_pool(x - 1, z)
            e_m = is_mossy(x + 1, z) or is_pool(x + 1, z)
            if not emit_edge_16(x, z, "lt_moss_n", "lt_moss_nw", n_m, s_m, w_m, e_m, shade=0.98):
                tex = "lt_bed_glow" if k == "sanctuary" else ("lt_bed_a" if k == "bed_a" else "lt_bed_b")
                sh = 1.0 if k == "sanctuary" else 0.96
                u0 = 0.0 if (x % 2 == 0) else 0.5
                v0 = 0.0 if (z % 2 == 0) else 0.5
                add_q((x, FLOOR_Y, z), (x + 1, FLOOR_Y, z), (x + 1, FLOOR_Y, z + 1), (x, FLOOR_Y, z + 1),
                      tex, (u0, v0), (u0 + 0.5, v0), (u0 + 0.5, v0 + 0.5), (u0, v0 + 0.5), shade=sh)

    # C. CRISP 16x16 NATIVE-RESOLUTION 3D UPRIGHT WHITE LUNAR TEAR CLUMPS (~95 intentional clusters — zero noisy clutter!)
    def add_3d_clump(cx, cz, scale=1.0, tex="lt_sprig_a", shade=1.0):
        hw = 0.52 * scale
        ht = 11.5 * scale
        tilt = 0.28 * scale
        add_q(
            (cx - hw, FLOOR_Y + ht, cz - tilt),
            (cx + hw, FLOOR_Y + ht, cz - tilt),
            (cx + hw, FLOOR_Y + 0.15, cz + 0.08),
            (cx - hw, FLOOR_Y + 0.15, cz + 0.08),
            tex, (0.0, 0.0), (1.0, 0.0), (1.0, 1.0), (0.0, 1.0),
            shade=shade, poly_attr=0x001F80C0,
        )

    for z in range(2, 23):
        for x in range(2, 27):
            if not inside[z][x]:
                continue
            k = kind[z][x]
            if k not in ("bed_a", "bed_b", "sanctuary"):
                continue
            if x == 14 and z == 9:
                continue  # Devola stands cleanly here!
            # Keep 3D clumps cleanly off water pool edges so no stem overhangs the water
            if any(is_pool(x + dx, z + dz) for dx, dz in ((-1, 0), (1, 0), (0, -1), (0, 1))):
                continue
            # Also keep off cave wall tiles so nothing clips curved rock walls
            if any(not inside[z + dz][x + dx] for dx, dz in ((-1, 0), (1, 0), (0, -1), (0, 1))):
                continue
            if k == "sanctuary":
                if rng.random() < 0.68:
                    jx = (rng.random() - 0.5) * 0.26
                    jz = (rng.random() - 0.5) * 0.26
                    sc = 0.88 + rng.random() * 0.24
                    tex = "lt_big_bloom" if rng.random() < 0.65 else "lt_sprig_b"
                    add_3d_clump(x + 0.5 + jx, z + 0.5 + jz, scale=sc, tex=tex, shade=1.0)
            else:
                if rng.random() < 0.28:
                    jx = (rng.random() - 0.5) * 0.30
                    jz = (rng.random() - 0.5) * 0.30
                    sc = 0.80 + rng.random() * 0.22
                    tex = "lt_sprig_a" if rng.random() < 0.5 else "lt_sprig_b"
                    add_3d_clump(x + 0.5 + jx, z + 0.5 + jz, scale=sc, tex=tex, shade=0.96)

    # D. SOFT RADIAL CEILING MOONLIGHT SHAFT (`lt_sunbeam` A5I3 — positioned behind Kainé z=9.5 so her crisp outline stays razor-sharp!)
    bx_top, bz_top, by_top = 13.8, 5.4, FLOOR_Y + 62.0
    bx_bot, bz_bot, by_bot = 14.5, 9.6, FLOOR_Y + 0.6
    add_q(
        (bx_top - 2.0, by_top, bz_top), (bx_top + 2.0, by_top, bz_top),
        (bx_bot + 3.2, by_bot, bz_bot), (bx_bot - 3.2, by_bot, bz_bot),
        "lt_sunbeam", (0.0, 0.0), (1.0, 0.0), (1.0, 1.0), (0.0, 1.0),
        shade=1.0, poly_attr=0x001380C0,
    )
    add_q(
        (11.6, FLOOR_Y + 0.55, 7.0), (17.4, FLOOR_Y + 0.55, 7.0),
        (17.4, FLOOR_Y + 0.55, 12.2), (11.6, FLOOR_Y + 0.55, 12.2),
        "lt_sunbeam", (0.0, 0.0), (1.0, 0.0), (1.0, 1.0), (0.0, 1.0),
        shade=1.0, poly_attr=0x001180C0,
    )

    per_bytes = bytearray()
    for z in range(H):
        for x in range(W):
            per_bytes.extend(struct.pack("<H", per[z][x]))
    return quads, bytes(per_bytes)


# =============================================================================
# 6. Compile & Inject into Isolated custom_preview Worker
# =============================================================================
def compile_and_inject_lunar_tear_cave(target_assets_dir: str):
    assert os.path.abspath(target_assets_dir).lower() != os.path.abspath(SRC_ASSETS).lower()
    assert "vitanum-fast-workers" in os.path.abspath(target_assets_dir).lower()

    mts_ents, mts_fntb = ccmd.read_narc(os.path.join(SRC_ASSETS, r"fielddata\areadata\area_map_tex\map_tex_set.narc"))
    t_raw, p_raw, pal_flg = brv.parse_btx0_raw(mts_ents[52])

    for pn in ("dun_floor", "dun_floor2", "dun_wall_n", "dun_wall_s", "dun_wall_e", "dun_wall_w",
               "dun_wall_c", "dun_ent", "dun_ent2", "dun_dhole", "dun_dhole2", "dun_step"):
        if pn in p_raw:
            p_raw[pn] = {"flag": p_raw[pn]["flag"], "bytes": remap_rgb555_palette(p_raw[pn]["bytes"], grade_moonlit_cave_stone)}
    for pn in ("puddle_b", "puddlep_dun"):
        if pn in p_raw:
            p_raw[pn] = {"flag": p_raw[pn]["flag"], "bytes": remap_rgb555_palette(p_raw[pn]["bytes"], grade_moonlit_puddle)}

    df_pb = p_raw["dun_floor"]["bytes"]
    stone_pal_rgb = [
        ((struct.unpack_from("<H", df_pb, i)[0] & 31) * 255 // 31,
         ((struct.unpack_from("<H", df_pb, i)[0] >> 5) & 31) * 255 // 31,
         ((struct.unpack_from("<H", df_pb, i)[0] >> 10) & 31) * 255 // 31)
        for i in range(0, min(16, len(df_pb)), 2)
    ]

    dim_to_code = {8: 0, 16: 1, 32: 2, 64: 3, 128: 4, 256: 5}
    for nm, rgba in make_lunar_tear_textures(stone_pal_rgb).items():
        w, h, fmt, c0, tb, pb = encode_ds_4bpp_texture(rgba)
        param_hi = (dim_to_code[w] << 20) | (dim_to_code[h] << 23) | (fmt << 26) | (c0 << 29)
        extra = (w & 0x7FF) | ((h & 0x7FF) << 11) | (1 << 31)
        t_raw[nm] = {"w": w, "h": h, "fmt": fmt, "c0": c0, "param_hi": param_hi, "extra": extra, "bytes": tb}
        p_raw[nm] = {"flag": 0, "bytes": pb}

    # Silky 32x32 A5I3 radial feathered moonlight glow texture `lt_sunbeam`
    sb_bytes = bytearray(32 * 32)
    for y in range(32):
        for x in range(32):
            nx = (x - 15.5) / 15.5
            ny = (y - 15.5) / 15.5
            r = math.hypot(nx, ny)
            a_f = max(0.0, 1.0 - r * r) ** 1.6
            a5 = max(0, min(31, int(round(a_f * 20.0))))
            sb_bytes[y * 32 + x] = (a5 << 3) | (0 if r < 0.45 else 1)
    sb_pal = struct.pack("<8H", 0x7FFF, (26) | (29 << 5) | (31 << 10), 0, 0, 0, 0, 0, 0)
    t_raw["lt_sunbeam"] = {
        "w": 32, "h": 32, "fmt": 6, "c0": 0,
        "param_hi": (dim_to_code[32] << 20) | (dim_to_code[32] << 23) | (6 << 26),
        "extra": (32 & 0x7FF) | ((32 & 0x7FF) << 11) | (1 << 31),
        "bytes": bytes(sb_bytes),
    }
    p_raw["lt_sunbeam"] = {"flag": 0, "bytes": sb_pal}

    btx52_lt = brv.build_btx0_from_raw(t_raw, p_raw, pal_flg=pal_flg)
    tex_meta = {nm: (t["w"], t["h"], t["fmt"], t["c0"]) for nm, t in t_raw.items()}
    mts_ents[52] = btx52_lt
    ccmd.write_narc(os.path.join(target_assets_dir, r"fielddata\areadata\area_map_tex\map_tex_set.narc"), mts_ents, mts_fntb)
    print(f"1) Wrote Moonlit Lunar Tear Cave map_tex_set[52] ({len(btx52_lt)}B)")

    ld_ents, ld_fntb = ccmd.read_narc(os.path.join(SRC_ASSETS, r"fielddata\land_data\land_data.narc"))
    shell = extract_verity_shell(ld_ents[543])
    custom_quads, per_bytes = build_lunar_tear_cave_scene(shell["orig_per"])
    tex_to_pal = {nm: nm for nm in tex_meta.keys()}
    bmd_bytes = build_spliced_cave_bmd0(shell["shell_items"], custom_quads, tex_meta, tex_to_pal, model_name="lt_cave")
    bdhc_bytes = shell["orig_bdhc"]

    hdr = struct.pack("<4I", len(per_bytes), 0, len(bmd_bytes), len(bdhc_bytes))
    ld_ents[543] = hdr + per_bytes + bmd_bytes + bdhc_bytes
    ccmd.write_narc(os.path.join(target_assets_dir, r"fielddata\land_data\land_data.narc"), ld_ents, ld_fntb)
    print(f"2) Wrote Glitch-Free Lunar Tear Cave -> land_data[543]: custom_quads={len(custom_quads)} BMD0={len(bmd_bytes)}B (cap 61440B)")

    mm_ents, mm_fntb = ccmd.read_narc(os.path.join(SRC_ASSETS, r"fielddata\mapmatrix\map_matrix.narc"))
    ccmd.write_narc(os.path.join(target_assets_dir, r"fielddata\mapmatrix\map_matrix.narc"), mm_ents, mm_fntb)

    mmod_ents, mmod_fntb = ccmd.read_narc(os.path.join(SRC_ASSETS, r"data\mmodel\mmodel.narc"))
    mmod_ents[5] = ccmd.patch_mmodel_btx0_inplace(mmod_ents[5], r"K:\Platinum Vita\assets\custom\kaine\kaine_overworld_sheet_32x32.png")
    ccmd.write_narc(os.path.join(target_assets_dir, r"data\mmodel\mmodel.narc"), mmod_ents, mmod_fntb)

    ze_ents, ze_fntb = ccmd.read_narc(os.path.join(SRC_ASSETS, r"fielddata\eventdata\zone_event.narc"))
    ze_ents[301] = ccmd.build_zone_event(
        objects=[{"id": 0, "gfx": 6, "x": 14, "z": 9, "y_tiles": 1.0, "dir": 1}],
        warps=[(14, 29, 411, 0)],
    )
    ccmd.write_narc(os.path.join(target_assets_dir, r"fielddata\eventdata\zone_event.narc"), ze_ents, ze_fntb)
    print("3) SUCCESS: Glitch-free Lunar Tear Cave compiled & injected cleanly!")


if __name__ == "__main__":
    target = sys.argv[1] if len(sys.argv) > 1 else r"K:\Platinum Vita\local-data\vitanum-fast-workers\custom_preview\pref\ux0\data\VITAnum\assets"
    compile_and_inject_lunar_tear_cave(target)
