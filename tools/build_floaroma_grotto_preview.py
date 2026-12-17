#!/usr/bin/env python3
"""
Build a 100% REAL Platinum-asset prototype of the sunken rock-grotto entrance
to 'Kaine's Salvation' in Floaroma Meadow (land_data[437] + map_tex_set[8]),
inject it into the isolated `custom_preview` Vita3K worker (NEVER touching
local-data/platinum/assets/), and prepare an auto-sweep capture at (28, 24).
"""
import os
import sys
import math
import struct
import random
import numpy as np
from PIL import Image

TOOLS_DIR = r"K:\Platinum Vita\tools"
if TOOLS_DIR not in sys.path:
    sys.path.insert(0, TOOLS_DIR)

import compile_custom_map_ds as ccmd
import build_replicant_village_native as brv
import build_lunar_tear_cave as bltc

SRC_ASSETS = r"K:\Platinum Vita\local-data\platinum\assets"
WORKER_DATA = r"K:\Platinum Vita\local-data\vitanum-fast-workers\custom_preview\pref\ux0\data\VITAnum"
WORKER_ASSETS = os.path.join(WORKER_DATA, "assets")

GROUND_Y = 32.0  # Exact Y of Floaroma Meadow upper flower plateau (2.0 tiles)


def extract_all_shell_items(ld_bytes: bytes) -> dict:
    """Extract 100% of a land_data chunk's original BMD0 materials & shapes untouched."""
    per_sz, prop_sz, bmd_sz, bdhc_sz = struct.unpack_from("<4I", ld_bytes, 0)
    orig_per  = bytearray(ld_bytes[16 : 16 + per_sz])
    orig_prop = ld_bytes[16 + per_sz : 16 + per_sz + prop_sz]
    bmd       = ld_bytes[16 + per_sz + prop_sz : 16 + per_sz + prop_sz + bmd_sz]
    orig_bdhc = ld_bytes[16 + per_sz + prop_sz + bmd_sz :]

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
        esz = struct.unpack_from("<H", mdl, d_off)[0]
        n_off = d_off + 4 + c * esz
        out = {}
        for i in range(c):
            m_off, m_cnt = struct.unpack_from("<HB", mdl, d_off + 4 + i * esz)
            nm = mdl[n_off + i * 16 : n_off + (i + 1) * 16].rstrip(b"\x00").decode("latin1")
            for k in range(m_cnt):
                out[mdl[mat_off + m_off + k]] = nm
        return out

    mat_tex = read_bind(mat_off + ofs_tex_d)
    mat_pal = read_bind(mat_off + ofs_pal_d)

    shell_items = []
    for mi, (mname, mrel) in enumerate(mats):
        if mi not in mat_to_shp:
            continue
        si = mat_to_shp[mi]
        srel = shps[si][1]
        shp_flag, dl_rel, dl_sz = struct.unpack_from("<III", mdl, shp_off + srel + 4)
        shell_items.append({
            "mat_name": mname,
            "tex_name": mat_tex.get(mi, ""),
            "pal_name": mat_pal.get(mi, ""),
            "mat_raw": mdl[mat_off + mrel : mat_off + mrel + 44],
            "shp_flag": shp_flag,
            "dl_raw": mdl[shp_off + srel + dl_rel : shp_off + srel + dl_rel + dl_sz],
        })
    return {
        "orig_per": orig_per,
        "orig_prop": orig_prop,
        "orig_bdhc": orig_bdhc,
        "shell_items": shell_items,
    }


def build_grotto_quads(orig_per: bytearray):
    """Build a natural grass-capped mossy rock grotto with official Platinum dhole arch,
    newstep stone entry steps, and white Lunar Tear blooms in Floaroma Meadow NW (x=27..30, z=19..21)."""
    quads = []

    def add_q(p0, p1, p2, p3, tex, uv0, uv1, uv2, uv3, shade=1.0, poly_attr=0x001F80C0):
        # Convert tile (tx, y_world, tz) -> BMD0 chunk-local world coords (x*16 - 256, y, z*16 - 256)
        pts = tuple((px * 16.0 - 256.0, py, pz * 16.0 - 256.0) for (px, py, pz) in (p0, p1, p2, p3))
        quads.append({"pts": pts, "uvs": (uv0, uv1, uv2, uv3), "tex": tex, "shade": shade, "poly_attr": poly_attr})

    Y0 = GROUND_Y         # 32.0 (upper meadow grass level)
    Y1 = GROUND_Y + 20.5  # 52.5 (1.28 tiles tall — organic hillside mound, never boxy!)
    Y_CAP = GROUND_Y + 23.0

    # 1. Front south face: center official Platinum cave mouth (`dhole`) + deep dark interior + left/right `criff` slopes!
    ax0, ax1 = 27.70, 29.30
    az_front = 21.15
    az_top_f = 20.55

    # Deep recessed pitch-dark cavern interior (sampled from solid dark purple-charcoal top-left of `dhole`!)
    add_q(
        (ax0 + 0.08, Y1 - 1.8, az_front - 0.55), (ax1 - 0.08, Y1 - 1.8, az_front - 0.55),
        (ax1 - 0.08, Y0 + 0.2, az_front - 0.55), (ax0 + 0.08, Y0 + 0.2, az_front - 0.55),
        "dhole", (0.06, 0.06), (0.22, 0.06), (0.22, 0.22), (0.06, 0.22), shade=0.42,
    )
    # Dark cavern floor receding inside the doorway
    add_q(
        (ax0 + 0.08, Y0 + 0.25, az_front - 0.55), (ax1 - 0.08, Y0 + 0.25, az_front - 0.55),
        (ax1 - 0.08, Y0 + 0.25, az_front + 0.02), (ax0 + 0.08, Y0 + 0.25, az_front + 0.02),
        "dhole", (0.06, 0.06), (0.22, 0.06), (0.22, 0.22), (0.06, 0.22), shade=0.45,
    )
    # Official Platinum `dhole` arched rock doorway frame (matched to meadow lighting!)
    add_q(
        (ax0, Y1 - 1.2, az_top_f + 0.35), (ax1, Y1 - 1.2, az_top_f + 0.35),
        (ax1, Y0 + 0.2, az_front),        (ax0, Y0 + 0.2, az_front),
        "dhole", (0.03, 0.44), (0.97, 0.44), (0.97, 0.99), (0.03, 0.99), shade=0.76,
    )

    # Rounded chamfered hillside rock walls (8-segment organic rocky mound silhouette using `criff`!)
    lx0, lx_mid, lx_top = 26.40, 26.80, 27.15
    rx1, rx_mid, rx_top = 30.60, 30.20, 29.85
    bz_back, bz_top_b = 18.45, 19.05

    # Front-left rock wall
    add_q(
        (lx_top, Y1,       az_top_f + 0.15), (ax0, Y1 - 1.2, az_top_f + 0.35),
        (ax0,    Y0 + 0.2, az_front),        (lx_mid, Y0 + 0.2, az_front - 0.12),
        "criff", (0.0, 0.0), (1.0, 0.0), (1.0, 1.3), (0.0, 1.3), shade=0.74,
    )
    # SW corner chamfer
    add_q(
        (lx_top - 0.22, Y1 - 0.6, az_top_f - 0.22), (lx_top, Y1, az_top_f + 0.15),
        (lx_mid,        Y0 + 0.2, az_front - 0.12), (lx0,    Y0 + 0.2, az_front - 0.55),
        "criff", (0.0, 0.0), (0.6, 0.0), (0.6, 1.3), (0.0, 1.3), shade=0.68,
    )
    # Front-right rock wall
    add_q(
        (ax1,    Y1 - 1.2, az_top_f + 0.35), (rx_top, Y1, az_top_f + 0.15),
        (rx_mid, Y0 + 0.2, az_front - 0.12), (ax1,    Y0 + 0.2, az_front),
        "criff", (0.0, 0.0), (1.0, 0.0), (1.0, 1.3), (0.0, 1.3), shade=0.71,
    )
    # SE corner chamfer
    add_q(
        (rx_top, Y1,       az_top_f + 0.15), (rx_top + 0.22, Y1 - 0.6, az_top_f - 0.22),
        (rx1,    Y0 + 0.2, az_front - 0.55), (rx_mid,        Y0 + 0.2, az_front - 0.12),
        "criff", (0.0, 0.0), (0.6, 0.0), (0.6, 1.3), (0.0, 1.3), shade=0.64,
    )
    # West flank
    add_q(
        (lx_top - 0.22, Y1 - 0.6, bz_top_b + 0.20), (lx_top - 0.22, Y1 - 0.6, az_top_f - 0.22),
        (lx0,           Y0 + 0.2, az_front - 0.55), (lx0,           Y0 + 0.2, bz_back + 0.35),
        "criff", (0.0, 0.0), (1.8, 0.0), (1.8, 1.3), (0.0, 1.3), shade=0.64,
    )
    # East flank
    add_q(
        (rx_top + 0.22, Y1 - 0.6, az_top_f - 0.22), (rx_top + 0.22, Y1 - 0.6, bz_top_b + 0.20),
        (rx1,           Y0 + 0.2, bz_back + 0.35),  (rx1,           Y0 + 0.2, az_front - 0.55),
        "criff", (0.0, 0.0), (1.8, 0.0), (1.8, 1.3), (0.0, 1.3), shade=0.62,
    )
    # Back north slope
    add_q(
        (rx_top, Y1 - 0.4, bz_top_b), (lx_top, Y1 - 0.4, bz_top_b),
        (lx_mid, Y0 + 0.2, bz_back),  (rx_mid, Y0 + 0.2, bz_back),
        "criff", (0.0, 0.0), (3.0, 0.0), (3.0, 1.3), (0.0, 1.3), shade=0.60,
    )

    # 3. Organic beveled grassy hill cap matching exact Floaroma Meadow lighting (shade=0.64..0.72)!
    # Outer soft sloped grassy skirt connecting cliff rim to crown (no razor-sharp flat box roof!)
    # Front grassy lip draping softly over the arch
    add_q(
        (lx_top + 0.20, Y_CAP,    az_top_f - 0.20), (rx_top - 0.20, Y_CAP,    az_top_f - 0.20),
        (rx_top + 0.04, Y1 - 0.6, az_top_f + 0.34), (lx_top - 0.04, Y1 - 0.6, az_top_f + 0.34),
        "ngrass", (0.0, 0.0), (2.8, 0.0), (2.8, 0.6), (0.0, 0.6), shade=0.62,
    )
    # Back grassy slope
    add_q(
        (lx_top - 0.04, Y1 - 0.4, bz_top_b - 0.05), (rx_top + 0.04, Y1 - 0.4, bz_top_b - 0.05),
        (rx_top - 0.20, Y_CAP,    bz_top_b + 0.35), (lx_top + 0.20, Y_CAP,    bz_top_b + 0.35),
        "ngrass", (0.0, 0.0), (2.8, 0.0), (2.8, 0.5), (0.0, 0.5), shade=0.64,
    )
    # Left grassy slope
    add_q(
        (lx_top - 0.24, Y1 - 0.6, bz_top_b + 0.15), (lx_top + 0.20, Y_CAP, bz_top_b + 0.35),
        (lx_top + 0.20, Y_CAP,    az_top_f - 0.20), (lx_top - 0.24, Y1 - 0.6, az_top_f - 0.15),
        "ngrass", (0.0, 0.0), (0.5, 0.0), (0.5, 1.4), (0.0, 1.4), shade=0.63,
    )
    # Right grassy slope
    add_q(
        (rx_top - 0.20, Y_CAP,    bz_top_b + 0.35), (rx_top + 0.24, Y1 - 0.6, bz_top_b + 0.15),
        (rx_top + 0.24, Y1 - 0.6, az_top_f - 0.15), (rx_top - 0.20, Y_CAP,    az_top_f - 0.20),
        "ngrass", (0.0, 0.0), (0.5, 0.0), (0.5, 1.4), (0.0, 1.4), shade=0.61,
    )
    # Center grassy crown
    add_q(
        (lx_top + 0.20, Y_CAP, bz_top_b + 0.35), (rx_top - 0.20, Y_CAP, bz_top_b + 0.35),
        (rx_top - 0.20, Y_CAP, az_top_f - 0.20), (lx_top + 0.20, Y_CAP, az_top_f - 0.20),
        "ngrass", (0.0, 0.0), (2.4, 0.0), (2.4, 1.2), (0.0, 1.2), shade=0.68,
    )

    # 4. Official Platinum carved stone entrance steps (`newstep`) matching meadow lighting!
    add_q(
        (27.85, Y0 + 0.38, 21.08), (29.15, Y0 + 0.38, 21.08),
        (29.15, Y0 + 0.38, 22.18), (27.85, Y0 + 0.38, 22.18),
        "newstep", (0.0, 0.0), (1.0, 0.0), (1.0, 1.0), (0.0, 1.0), shade=0.74,
    )

    # 5. Crisp 3D upright white Lunar Tear blossoms framing the grotto steps & crest!
    def add_lt(cx, cz, base_y, scale=1.0, tex="lt_big_bloom", shade=0.92):
        hw = 0.44 * scale
        ht = 13.8 * scale
        tilt = 0.32 * scale
        add_q(
            (cx - hw, base_y + ht, cz - tilt),
            (cx + hw, base_y + ht, cz - tilt),
            (cx + hw, base_y + 0.2, cz + 0.06),
            (cx - hw, base_y + 0.2, cz + 0.06),
            tex, (0.0, 0.0), (1.0, 0.0), (1.0, 1.0), (0.0, 1.0),
            shade=shade, poly_attr=0x001F80C0,
        )

    for (fx, fz, fy, sc, tn) in [
        (27.25, 21.65, Y0, 0.92, "lt_big_bloom"),
        (26.75, 22.10, Y0, 0.80, "lt_sprig_a"),
        (27.50, 22.35, Y0, 0.82, "lt_sprig_b"),
        (29.75, 21.65, Y0, 0.92, "lt_big_bloom"),
        (30.25, 22.10, Y0, 0.80, "lt_sprig_b"),
        (29.50, 22.35, Y0, 0.82, "lt_sprig_a"),
        # 2 subtle blooms resting organically atop the grassy hill crown
        (27.95, 19.75, Y_CAP - 0.1, 0.84, "lt_big_bloom"),
        (29.10, 19.85, Y_CAP - 0.1, 0.78, "lt_sprig_a"),
    ]:
        add_lt(fx, fz, fy, scale=sc, tex=tn)

    # Set clean solid collision on the mound footprint (x=27..30, z=19..20)
    for tz in (19, 20):
        for tx in (27, 28, 29, 30):
            struct.pack_into("<H", orig_per, (tz * 32 + tx) * 2, 0x8000)

    return quads, bytes(orig_per)


def main():
    assert "vitanum-fast-workers" in os.path.abspath(WORKER_ASSETS).lower()

    # 1. Inject white Lunar Tear textures into map_tex_set[8] (Floaroma Meadow) without altering any existing texture!
    mts_ents, mts_fntb = ccmd.read_narc(os.path.join(SRC_ASSETS, r"fielddata\areadata\area_map_tex\map_tex_set.narc"))
    t8, p8, flg8 = brv.parse_btx0_raw(mts_ents[8])

    # Build Lunar Tear flower sprite textures using a neutral soft grass/stone base
    lt_textures = bltc.make_lunar_tear_textures([(58, 72, 62)] * 8)
    dim_to_code = {8: 0, 16: 1, 32: 2, 64: 3, 128: 4, 256: 5}
    for nm in ("lt_sprig_a", "lt_sprig_b", "lt_big_bloom"):
        w, h, fmt, c0, tb, pb = bltc.encode_ds_4bpp_texture(lt_textures[nm])
        param_hi = (dim_to_code[w] << 20) | (dim_to_code[h] << 23) | (fmt << 26) | (c0 << 29)
        extra = (w & 0x7FF) | ((h & 0x7FF) << 11) | (1 << 31)
        t8[nm] = {"w": w, "h": h, "fmt": fmt, "c0": c0, "param_hi": param_hi, "extra": extra, "bytes": tb}
        p8[nm] = {"flag": 0, "bytes": pb}

    btx8 = brv.build_btx0_from_raw(t8, p8, pal_flg=flg8)
    grotto_out = r"K:\Platinum Vita\assets\custom\maps\floaroma_grotto"
    qa_grotto = os.path.join(r"K:\Platinum Vita\local-data\vitanum-fast-workers\custom_preview\pref\ux0\data\VITAnumQA\assets\custom\maps\floaroma_grotto")
    os.makedirs(grotto_out, exist_ok=True)
    os.makedirs(qa_grotto, exist_ok=True)
    for d in (grotto_out, qa_grotto):
        with open(os.path.join(d, "map_tex_set_8.nsbtx"), "wb") as f:
            f.write(btx8)
    print(f"Wrote Floaroma Meadow map_tex_set_8.nsbtx ({len(btx8)} B)")

    # 2. Splice our real-asset grotto into land_data[437] (Floaroma Meadow NW)!
    ld_ents, ld_fntb = ccmd.read_narc(os.path.join(SRC_ASSETS, r"fielddata\land_data\land_data.narc"))
    shell = extract_all_shell_items(ld_ents[437])
    quads, per_bytes = build_grotto_quads(shell["orig_per"])

    tex_meta = {nm: (t["w"], t["h"], t["fmt"], t["c0"]) for nm, t in t8.items()}
    tex_to_pal = {}
    for nm in tex_meta:
        if nm in p8:
            tex_to_pal[nm] = nm
        elif nm == "ngrass":
            for s in shell["shell_items"]:
                if s["tex_name"] == "ngrass":
                    tex_to_pal[nm] = s["pal_name"]
                    break
        else:
            tex_to_pal[nm] = nm
    print("Grotto palette bindings:", {k: tex_to_pal.get(k) for k in ("dhole", "criff", "newstep", "ngrass", "lt_big_bloom")})

    bmd_bytes = bltc.build_spliced_cave_bmd0(shell["shell_items"], quads, tex_meta, tex_to_pal, model_name="fm_grotto")
    hdr = struct.pack("<4I", len(per_bytes), len(shell["orig_prop"]), len(bmd_bytes), len(shell["orig_bdhc"]))
    ld437 = hdr + per_bytes + shell["orig_prop"] + bmd_bytes + shell["orig_bdhc"]
    for d in (grotto_out, qa_grotto):
        with open(os.path.join(d, "land_data_437.bin"), "wb") as f:
            f.write(ld437)
    print(f"Wrote Floaroma Meadow land_data_437.bin (BMD0={len(bmd_bytes)} B, total={len(ld437)} B)")

    # 3. Write 1-case auto-sweep.plan to warp straight to Floaroma Meadow (28, 24) and capture a 960x544 screenshot!
    for f in ("auto-sweep.log", "auto-test.log", "kaine-demo.enabled", "zero-demo.enabled", "auto-sweep.features"):
        p = os.path.join(WORKER_DATA, f)
        if os.path.exists(p):
            os.remove(p)
    with open(os.path.join(WORKER_DATA, "capture.enabled"), "w") as f:
        f.write("1\n")
    with open(os.path.join(WORKER_DATA, "auto-sweep.plan"), "w") as f:
        f.write("M floaroma_grotto 256 28 24 0 0 0 0 0 0\n")
    print("Prepared auto-sweep.plan for Floaroma Meadow (28, 24)!")


if __name__ == "__main__":
    main()
