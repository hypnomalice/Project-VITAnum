#!/usr/bin/env python3
"""
Transplant Game Freak's REAL, FULL-SIZE sculpted 3D Lake Verity central cave hill
(from land_data[537, 538, 540, 541] + palettes from map_tex_set[62]) directly into
Floaroma Meadow NW (land_data[437] + map_tex_set[8]), preserving 100% of Game Freak's
exact vertices, normals, vertex colors, UVs, and multi-tier stepped cliff geometry!
"""
import os
import sys
import struct
import pathlib

TOOLS_DIR = r"K:\Platinum Vita\tools"
if TOOLS_DIR not in sys.path:
    sys.path.insert(0, TOOLS_DIR)

import compile_custom_map_ds as ccmd
import build_replicant_village_native as brv
import build_lunar_tear_cave as bltc
import build_floaroma_grotto_preview as bfg

SRC_ASSETS = r"K:\Platinum Vita\local-data\platinum\assets"
GROTTO_OUT = r"K:\Platinum Vita\assets\custom\maps\floaroma_grotto"
QA_GROTTO  = r"K:\Platinum Vita\local-data\vitanum-fast-workers\custom_preview\pref\ux0\data\VITAnumQA\assets\custom\maps\floaroma_grotto"


def decode_dl_exact(dl: bytes, pos_scale: float, cx_world: float, cz_world: float):
    """Decode DS GX display list into exact world-space triangles & quads.
    Returns list of (prim_type: 0=tri or 1=quad, [(x,y,z, st_raw, col, nrm), ...]).
    Coordinates are in global world units (1 tile = 16.0)."""
    prims = []
    cur_prim = None
    verts = []
    vx = vy = vz = 0.0
    st_raw = 0
    col = None
    nrm = None
    p = 0
    while p + 4 <= len(dl):
        cmds = dl[p : p + 4]
        p += 4
        for c in cmds:
            if c == 0x00:
                continue
            elif c == 0x40:
                cur_prim = struct.unpack_from("<I", dl, p)[0]; p += 4
                verts = []
            elif c == 0x41:
                if cur_prim is not None and verts:
                    if cur_prim == 0:
                        for i in range(0, len(verts) - 2, 3):
                            prims.append((0, verts[i : i + 3]))
                    elif cur_prim == 1:
                        for i in range(0, len(verts) - 3, 4):
                            prims.append((1, verts[i : i + 4]))
                    elif cur_prim == 2:
                        for i in range(len(verts) - 2):
                            tri = [verts[i], verts[i + 1], verts[i + 2]] if (i % 2 == 0) else [verts[i + 1], verts[i], verts[i + 2]]
                            prims.append((0, tri))
                    elif cur_prim == 3:
                        for i in range(0, len(verts) - 3, 2):
                            prims.append((1, [verts[i], verts[i + 1], verts[i + 3], verts[i + 2]]))
                cur_prim = None
                verts = []
            elif c == 0x20:
                col = struct.unpack_from("<I", dl, p)[0]; p += 4
                nrm = None
            elif c == 0x21:
                nrm = struct.unpack_from("<I", dl, p)[0]; p += 4
                col = None
            elif c == 0x22:
                st_raw = struct.unpack_from("<I", dl, p)[0]; p += 4
            elif c == 0x23:
                w1, w2 = struct.unpack_from("<II", dl, p); p += 8
                ix = w1 & 0xFFFF; iy = (w1 >> 16) & 0xFFFF; iz = w2 & 0xFFFF
                if ix >= 0x8000: ix -= 0x10000
                if iy >= 0x8000: iy -= 0x10000
                if iz >= 0x8000: iz -= 0x10000
                vx = (ix / 4096.0) * pos_scale + 256.0 + cx_world
                vy = (iy / 4096.0) * pos_scale
                vz = (iz / 4096.0) * pos_scale + 256.0 + cz_world
                verts.append((vx, vy, vz, st_raw, col, nrm))
            elif c == 0x24:
                w = struct.unpack_from("<I", dl, p)[0]; p += 4
                ix = w & 0x3FF; iy = (w >> 10) & 0x3FF; iz = (w >> 20) & 0x3FF
                if ix >= 0x200: ix -= 0x400
                if iy >= 0x200: iy -= 0x400
                if iz >= 0x200: iz -= 0x400
                vx = (ix / 64.0) * pos_scale + 256.0 + cx_world
                vy = (iy / 64.0) * pos_scale
                vz = (iz / 64.0) * pos_scale + 256.0 + cz_world
                verts.append((vx, vy, vz, st_raw, col, nrm))
            elif c == 0x25:
                w = struct.unpack_from("<I", dl, p)[0]; p += 4
                ix = w & 0xFFFF; iy = (w >> 16) & 0xFFFF
                if ix >= 0x8000: ix -= 0x10000
                if iy >= 0x8000: iy -= 0x10000
                vx = (ix / 4096.0) * pos_scale + 256.0 + cx_world
                vy = (iy / 4096.0) * pos_scale
                verts.append((vx, vy, vz, st_raw, col, nrm))
            elif c == 0x26:
                w = struct.unpack_from("<I", dl, p)[0]; p += 4
                ix = w & 0xFFFF; iz = (w >> 16) & 0xFFFF
                if ix >= 0x8000: ix -= 0x10000
                if iz >= 0x8000: iz -= 0x10000
                vx = (ix / 4096.0) * pos_scale + 256.0 + cx_world
                vz = (iz / 4096.0) * pos_scale + 256.0 + cz_world
                verts.append((vx, vy, vz, st_raw, col, nrm))
            elif c == 0x27:
                w = struct.unpack_from("<I", dl, p)[0]; p += 4
                iy = w & 0xFFFF; iz = (w >> 16) & 0xFFFF
                if iy >= 0x8000: iy -= 0x10000
                if iz >= 0x8000: iz -= 0x10000
                vy = (iy / 4096.0) * pos_scale
                vz = (iz / 4096.0) * pos_scale + 256.0 + cz_world
                verts.append((vx, vy, vz, st_raw, col, nrm))
            elif c == 0x28:
                w = struct.unpack_from("<I", dl, p)[0]; p += 4
                dx = w & 0x3FF; dy = (w >> 10) & 0x3FF; dz = (w >> 20) & 0x3FF
                if dx >= 0x200: dx -= 0x400
                if dy >= 0x200: dy -= 0x400
                if dz >= 0x200: dz -= 0x400
                vx += (dx / 4096.0) * pos_scale
                vy += (dy / 4096.0) * pos_scale
                vz += (dz / 4096.0) * pos_scale
                verts.append((vx, vy, vz, st_raw, col, nrm))
            elif c in (0x14, 0x1B, 0x29, 0x30, 0x31, 0x32, 0x33, 0x34):
                p += 4
            else:
                return prims
    return prims


def encode_prims_dl(prims, dx: float, dy: float, dz: float, inv_pos_scale: float = 1.0 / 64.0) -> bytes:
    """Re-encode decoded tris & quads into a clean DS GX display list translated by (dx, dy, dz)."""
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

    def pack_v(v):
        return max(-32768, min(32767, int(round(v * inv_pos_scale * 4096.0))))

    for ptype in (0, 1):
        sub = [vs for (k, vs) in prims if k == ptype]
        if not sub:
            continue
        emit(0x40, ptype)
        last_col = -1
        last_nrm = -1
        for vs in sub:
            for (vx, vy, vz, st_raw, col, nrm) in vs:
                if col is not None and col != last_col:
                    emit(0x20, col)
                    last_col = col
                    last_nrm = -1
                elif nrm is not None and nrm != last_nrm:
                    emit(0x21, nrm)
                    last_nrm = nrm
                    last_col = -1
                emit(0x22, st_raw)
                px = pack_v(vx + dx - 256.0)
                py = pack_v(vy + dy)
                pz = pack_v(vz + dz - 256.0)
                emit(0x23, (px & 0xFFFF) | ((py & 0xFFFF) << 16), pz & 0xFFFF)
        emit(0x41)

    if cmds:
        while len(cmds) < 4:
            cmds.append(0x00)
        dl.extend(bytes(cmds))
        for val in args:
            dl.extend(struct.pack("<I", val & 0xFFFFFFFF))
    return bytes(dl)


def main():
    ld_ents, _ = ccmd.read_narc(os.path.join(SRC_ASSETS, r"fielddata\land_data\land_data.narc"))
    mts_ents, _ = ccmd.read_narc(os.path.join(SRC_ASSETS, r"fielddata\areadata\area_map_tex\map_tex_set.narc"))

    t8, p8, flg8 = brv.parse_btx0_raw(mts_ents[8])
    t62, p62, _ = brv.parse_btx0_raw(mts_ents[62])  # Lake Verity map_tex_set (area_data[62] -> let's check!)
    # Check exact mapTexSet of area_data[62]
    ad_ents, _ = ccmd.read_narc(os.path.join(SRC_ASSETS, r"fielddata\areadata\area_data.narc"))
    ad62_bm, ad62_tex = struct.unpack_from("<2H", ad_ents[62], 0)
    print(f"Lake Verity area_data[62]: buildSet={ad62_bm}, mapTexSet={ad62_tex}")
    t_lv, p_lv, _ = brv.parse_btx0_raw(mts_ents[ad62_tex])

    # Extract Game Freak's REAL Lake Verity central cave island hill from land_data[537, 538, 540, 541]!
    # Keep ONLY the sculpted rocky hill & cave mouth (criff, criffp, dhole) above Y=15.0 (skip lake shoreline wcliff/criffp3)!
    keep_texs = {"criff", "criffp", "dhole"}
    hill_groups = {}  # (tex_name, pal_name) -> {mat_raw, shp_flag, prims}

    for (cx, cz, lid) in [(0, 0, 537), (1, 0, 538), (0, 1, 540), (1, 1, 541)]:
        b = ld_ents[lid]
        sh = bfg.extract_all_shell_items(b)
        per_sz, prop_sz, bmd_sz, _ = struct.unpack_from("<4I", b, 0)
        bmd = b[16 + per_sz + prop_sz : 16 + per_sz + prop_sz + bmd_sz]
        m0 = bmd[struct.unpack_from("<I", bmd, 16)[0]:]
        mdl = m0[struct.unpack_from("<I", m0, 8 + 4 + 4 + (m0[9] + 1) * 4 + 4)[0]:]
        ps = struct.unpack_from("<i", mdl, 28)[0] / 4096.0
        for s in sh["shell_items"]:
            tn, pn = s["tex_name"], s["pal_name"]
            if tn not in keep_texs:
                continue
            prims = decode_dl_exact(s["dl_raw"], ps, cx * 512.0, cz * 512.0)
            kept = []
            for k, vs in prims:
                txs = [v[0] / 16.0 for v in vs]
                tzs = [v[2] / 16.0 for v in vs]
                ys  = [v[1] for v in vs]
                # Island rocky mound footprint: x in [28.0..37.0], z in [27.0..33.8]
                if min(txs) >= 27.8 and max(txs) <= 37.2 and min(tzs) >= 26.8 and max(tzs) <= 34.0:
                    # Keep ALL dhole doorway prims + sculpted rock hill above water/shoreline
                    if tn == "dhole" or max(ys) >= 16.5:
                        kept.append((k, vs))
            if kept:
                key = (tn, pn)
                if key not in hill_groups:
                    hill_groups[key] = {"mat_raw": s["mat_raw"], "shp_flag": s["shp_flag"], "prims": []}
                hill_groups[key]["prims"].extend(kept)

    # Measure exact bounds of extracted Game Freak Lake Verity cave hill!
    dhole_v = [v for (tn, _), g in hill_groups.items() if tn == "dhole" for _, vs in g["prims"] for v in vs]
    print(f"Extracted Game Freak Lake Verity cave hill: {sum(len(g['prims']) for g in hill_groups.values())} prims across {len(hill_groups)} materials!")
    for (tn, pn), g in sorted(hill_groups.items()):
        vs = [v for _, l in g["prims"] for v in l]
        print(f"  {tn:10s}/{pn:10s}: {len(g['prims']):3d} prims  X=[{min(v[0]/16 for v in vs):.2f}..{max(v[0]/16 for v in vs):.2f}]  Z=[{min(v[2]/16 for v in vs):.2f}..{max(v[2]/16 for v in vs):.2f}]  Y=[{min(v[1] for v in vs):.1f}..{max(v[1] for v in vs):.1f}]")

    # Compute exact translation: align Game Freak's cave doorway center to Floaroma Meadow open green corridor (27.5, 22.0)
    # and rest hill base cleanly on Floaroma Meadow upper plateau GROUND_Y = 32.0!
    door_cx = 0.5 * (min(v[0] for v in dhole_v) + max(v[0] for v in dhole_v))
    door_cz = max(v[2] for v in dhole_v)
    door_y0 = 14.8  # Keep Game Freak's real tunnel floor (Y=15.0..16.0) cleanly above Floaroma Meadow Y=32.0 grass!
    print(f"Game Freak doorway anchor: X={door_cx/16:.2f} tiles, Z={door_cz/16:.2f} tiles, baseY={door_y0:.1f}")

    # Target position in Floaroma Meadow NW (land_data[437], x=0..31, z=0..31):
    # Centered cleanly at x = 27.5 (right at the top of the natural open green meadow walkway!)
    target_door_x = 27.5 * 16.0
    target_door_z = 22.0 * 16.0
    target_base_y = 32.0
    dx = target_door_x - door_cx
    dz = target_door_z - door_cz
    dy = target_base_y - door_y0
    print(f"Translating hill by dTile=({dx/16:+.2f}, dY={dy:+.1f}, {dz/16:+.2f})")

    # Copy any missing palettes/textures from Lake Verity's map_tex_set into Floaroma Meadow's map_tex_set[8]
    for (tn, pn) in hill_groups:
        if tn not in t8 and tn in t_lv:
            t8[tn] = t_lv[tn]
        if pn not in p8 and pn in p_lv:
            p8[pn] = p_lv[pn]

    # Add our crisp white Lunar Tear flower sprites to map_tex_set[8]
    lt_textures = bltc.make_lunar_tear_textures([(58, 72, 62)] * 8)
    dim_to_code = {8: 0, 16: 1, 32: 2, 64: 3, 128: 4, 256: 5}
    for nm in ("lt_sprig_a", "lt_sprig_b", "lt_big_bloom"):
        w, h, fmt, c0, tb, pb = bltc.encode_ds_4bpp_texture(lt_textures[nm])
        param_hi = (dim_to_code[w] << 20) | (dim_to_code[h] << 23) | (fmt << 26) | (c0 << 29)
        extra = (w & 0x7FF) | ((h & 0x7FF) << 11) | (1 << 31)
        t8[nm] = {"w": w, "h": h, "fmt": fmt, "c0": c0, "param_hi": param_hi, "extra": extra, "bytes": tb}
        p8[nm] = {"flag": 0, "bytes": pb}

    btx8 = brv.build_btx0_from_raw(t8, p8, pal_flg=flg8)

    # Extract Floaroma Meadow land_data[437] shell, culling ONLY vanilla flowers inside the cave hill & front clearing!
    fm_shell = bfg.extract_all_shell_items(ld_ents[437])
    combined_shell = []
    for s in fm_shell["shell_items"]:
        if s["tex_name"] in ("t3_fl_b.1", "t3_fl_p.1", "t3_fl_r.1", "t3_fl_y.1"):
            prims = decode_dl_exact(s["dl_raw"], 64.0, 0.0, 0.0)
            kept = []
            for k, vs in prims:
                cx_t = sum(v[0] for v in vs) / (len(vs) * 16.0)
                cz_t = sum(v[2] for v in vs) / (len(vs) * 16.0)
                # Clear ONLY flower blossoms inside the cave hill footprint (x=23.2..31.8, z=16.5..22.8) & doorway approach (x=25.8..29.2, z=22.0..23.6)
                in_hill = (23.2 <= cx_t <= 31.8 and 16.5 <= cz_t <= 22.8)
                in_door = (25.8 <= cx_t <= 29.2 and 22.0 <= cz_t <= 23.6)
                if not (in_hill or in_door):
                    kept.append((k, vs))
            if kept:
                s2 = dict(s)
                s2["dl_raw"] = encode_prims_dl(kept, 0.0, 0.0, 0.0, inv_pos_scale=1.0 / 64.0)
                combined_shell.append(s2)
        else:
            combined_shell.append(s)

    for idx, ((tn, pn), g) in enumerate(sorted(hill_groups.items())):
        dl_raw = encode_prims_dl(g["prims"], dx, dy, dz, inv_pos_scale=1.0 / 64.0)
        combined_shell.append({
            "mat_name": f"lv_{tn[:9]}_{idx}"[:16],
            "tex_name": tn,
            "pal_name": pn,
            "mat_raw": g["mat_raw"],
            "shp_flag": g["shp_flag"],
            "dl_raw": dl_raw,
        })

    # Add deep dark cavern interior quad inside the official doorway arch so meadow grass never shows through,
    # plus delicate white Lunar Tear blossoms framing the full-scale cave doorway at (27.5, 22.0)!
    quads = []
    # Close ONLY the far back end of Game Freak's real 3D cave tunnel (z_orig=31.0 -> z=20.0, x=26.75..28.25)
    # so Game Freak's own curved arch (prims 0..3), side walls (4..7), and tunnel floor (8) render 100% untouched!
    quads = []
    pts_tunnel_end = tuple((px * 16.0 - 256.0, py, pz * 16.0 - 256.0) for (px, py, pz) in (
        (26.75, 48.0, 20.05),
        (28.25, 48.0, 20.05),
        (28.25, 32.0, 20.05),
        (26.75, 32.0, 20.05),
    ))
    quads.append({
        "pts": pts_tunnel_end, "uvs": ((0.06, 0.06), (0.20, 0.06), (0.20, 0.20), (0.06, 0.20)),
        "tex": "dhole", "shade": 0.45, "poly_attr": 0x001F80C0,
    })
    # Subtle dark ceiling cap inside Game Freak's tunnel (z=20.05..21.15 at Y=47.2) so steep camera angles never peek over
    pts_tunnel_ceil = tuple((px * 16.0 - 256.0, py, pz * 16.0 - 256.0) for (px, py, pz) in (
        (26.75, 47.2, 20.05),
        (28.25, 47.2, 20.05),
        (28.25, 47.2, 21.15),
        (26.75, 47.2, 21.15),
    ))
    quads.append({
        "pts": pts_tunnel_ceil, "uvs": ((0.06, 0.06), (0.20, 0.06), (0.20, 0.20), (0.06, 0.20)),
        "tex": "dhole", "shade": 0.45, "poly_attr": 0x001F80C0,
    })
    def add_lt(cx, cz, base_y, scale=1.0, tex="lt_big_bloom", shade=0.92):
        hw = 0.45 * scale
        ht = 14.0 * scale
        tilt = 0.32 * scale
        pts = tuple((px * 16.0 - 256.0, py, pz * 16.0 - 256.0) for (px, py, pz) in (
            (cx - hw, base_y + ht, cz - tilt),
            (cx + hw, base_y + ht, cz - tilt),
            (cx + hw, base_y + 0.2, cz + 0.06),
            (cx - hw, base_y + 0.2, cz + 0.06),
        ))
        quads.append({
            "pts": pts, "uvs": ((0.0, 0.0), (1.0, 0.0), (1.0, 1.0), (0.0, 1.0)),
            "tex": tex, "shade": shade, "poly_attr": 0x001F80C0,
        })

    for (fx, fz, sc, tn) in [
        (26.05, 22.30, 0.94, "lt_big_bloom"),
        (25.35, 22.75, 0.84, "lt_sprig_a"),
        (26.35, 23.05, 0.86, "lt_sprig_b"),
        (28.95, 22.30, 0.94, "lt_big_bloom"),
        (29.65, 22.75, 0.84, "lt_sprig_b"),
        (28.65, 23.05, 0.86, "lt_sprig_a"),
        # 2 subtle blooms perched on the grassy top clearing? No — Lake Verity hill is pure sculpted stone! Keep Lunar Tears organically framing the meadow grass base!
        (24.55, 22.20, 0.80, "lt_sprig_b"),
        (30.45, 22.20, 0.80, "lt_sprig_a"),
    ]:
        add_lt(fx, fz, 32.0, scale=sc, tex=tn)

    tex_meta = {nm: (t["w"], t["h"], t["fmt"], t["c0"]) for nm, t in t8.items()}
    tex_to_pal = {nm: nm for nm in tex_meta}
    bmd_bytes = bltc.build_spliced_cave_bmd0(combined_shell, quads, tex_meta, tex_to_pal, model_name="fm_lvcave")

    # Mark solid collision on the transplanted 7x5 cave hill footprint, and set
    # doorway tile (27, 21) to 0x006E (TILE_BEHAVIOR_WARP_NORTH, walkable) matching
    # Game Freak's exact Lake Verity cave entrance so walking North enters Kaine's Salvation!
    per = bytearray(fm_shell["orig_per"])
    for tz in range(17, 22):
        for tx in range(24, 31):
            if tx == 27 and tz == 21:
                struct.pack_into("<H", per, (tz * 32 + tx) * 2, 0x006E)
                continue
            struct.pack_into("<H", per, (tz * 32 + tx) * 2, 0x8000)

    hdr = struct.pack("<4I", len(per), len(fm_shell["orig_prop"]), len(bmd_bytes), len(fm_shell["orig_bdhc"]))
    ld437 = hdr + bytes(per) + fm_shell["orig_prop"] + bmd_bytes + fm_shell["orig_bdhc"]

    os.makedirs(GROTTO_OUT, exist_ok=True)
    os.makedirs(QA_GROTTO, exist_ok=True)
    for d in (GROTTO_OUT, QA_GROTTO):
        with open(os.path.join(d, "map_tex_set_8.nsbtx"), "wb") as f:
            f.write(btx8)
        with open(os.path.join(d, "land_data_437.bin"), "wb") as f:
            f.write(ld437)
    print(f"SUCCESS: Transplanted Game Freak Lake Verity cave hill into land_data_437.bin (BMD0={len(bmd_bytes)} B, total={len(ld437)} B, tex={len(btx8)} B)")


if __name__ == "__main__":
    main()
