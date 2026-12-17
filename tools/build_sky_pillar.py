#!/usr/bin/env python3
"""
Compile 100% VERBATIM NATIVE GAME FREAK PLATINUM Sky Pillar maps (7 maps total):
  1. Sky Pillar Exterior (G24 M78, 28x23 -> 2x2 64x64 chunks: sky_ext_437..440.bin)
  2. Sky Pillar 1F..5F   (G24 M79..82,84, 14x14 -> 1x1 32x32 chunks: sky_pillar_1f..5f.bin)
  3. Sky Pillar 6F Apex  (G24 M85, 27x24 -> 1x1 32x32 chunk:  sky_pillar_6f.bin)

100% VERBATIM NATIVE PLATINUM SINNOH ASSETS (ZERO custom textures/tiles!):
  - Uses Platinum's verbatim Spear Pillar `map_tex_set[59]` (which includes ALL Sinnoh
    outdoor ocean/sand/cliffs `nsand`, `sea`, `asasea`, `searock`, `criff`, `criffp`,
    `blueglay`, `seaside3`, `dhole` PLUS Spear Pillar's ancient carved temple stonework
    `dun08_chip_a..e`, `dun08_chip_c` stone stairs, `dun08_chip_d` Delta sigil slab!).
  - Uses Platinum's verbatim `build_model` props:
      * bm[501] `r227_o0`    : small weathered grey stone rocks (scale 0.34, ~1 tile wide!)
      * bm[445] `r209s01`    : Lost Tower ancient stone tower facade (scale 1.20)
      * bm[508] `d5_colum01` : tall Spear Pillar ancient columns
      * bm[512] `d5_colum05` : broken weathered Spear Pillar column stump
      * bm[513] `d5_colum06` : broken weathered Spear Pillar column stump (alt)
      * bm[579] `d5_ana_d`   : Spear Pillar return portal (on flat sand, NO spawn rock!)
  - 6F Apex features a true 2-tier elevated summit (Y=48 lower terrace -> wide 3D
    `dun08_chip_c` stone staircase + exact 45-degree sloped BDHC ramp -> Y=64 upper
    summit sanctuary!) with clear sky weather (zero Fullmoon fog!).
"""
import os
import struct
import sys
from collections import deque
from pathlib import Path

TOOLS_DIR = r"K:\Platinum Vita\tools"
if TOOLS_DIR not in sys.path:
    sys.path.insert(0, TOOLS_DIR)

import build_birth_island as bbi
import build_faraway_island as bfi
import build_floaroma_grotto_preview as bfg
import build_lunar_tear_cave as bltc
import build_replicant_village_native as brv

EMERALD_ROM = r"c:\Users\Sophie\Desktop\Pokemon - Emerald Version (USA, Europe).gba"
SRC_ASSETS  = r"K:\Platinum Vita\local-data\platinum\assets"
OUT_DIR     = r"K:\Platinum Vita\assets\custom\maps\sky_pillar"
QA_OUT      = r"K:\Platinum Vita\local-data\vitanum-fast-workers\custom_preview\pref\ux0\data\VITAnumQA\assets\custom\maps\sky_pillar"

EXT_OX, EXT_OZ = 18, 20   # Centers 28x23 Exterior cleanly in 64x64 ocean
INT_OX, INT_OZ = 9, 9     # Centers 14x14 Interior floor cleanly in 32x32 chunk
TOP_OX, TOP_OZ = 2, 4     # Centers 27x24 6F Apex cleanly in 32x32 chunk

Y_SEA       = 2.0
Y_FLOOR     = 16.0
Y_APEX_LOW  = 48.0
Y_APEX_HIGH = 64.0
Y_TOP       = 64.0

# Exact calibrated scale for bm[501] (r227_o0, raw 46x18x32) -> ~15.6x6.1x10.9 (1-tile small grey rock!)
GREY_ROCK_SCALE = 0.34


def extract_sky_pillar_library(ld_ents):
    """Extract verbatim Game Freak Platinum outdoor + Spear Pillar temple materials."""
    lib = bfi.extract_verbatim_library(ld_ents)
    mats = lib["mats"]
    want_extra = {
        "nsand", "beach", "asasea", "blueglay", "seaside3", "newstep", "dhole", "wcliff",
        "dun08_chip_a", "dun08_chip_b", "dun08_chip_c", "dun08_chip_d", "dun08_chip_e",
    }
    for lid in (0, 7, 13, 19, 147, 375, 377, 383):
        raw = ld_ents[lid]
        sh = bfg.extract_all_shell_items(raw)
        for s in sh["shell_items"]:
            tn = s["tex_name"]
            if tn in want_extra and tn not in mats:
                mats[tn] = (s["mat_raw"], s["shp_flag"], s["pal_name"])

    for req in ("nsand", "sea", "criff", "criffp", "blueglay", "seaside3", "asasea", "dhole",
                "dun08_chip_a", "dun08_chip_b", "dun08_chip_c", "dun08_chip_d"):
        assert req in mats, f"Missing verbatim Platinum material: {req}"
    return lib


def _pst(u, v):
    return (u & 0xFFFF) | ((v & 0xFFFF) << 16)


def make_vertical_quad_south(x0, x1, y_bot, y_top, z, nrm, u0=0, v0=0, u1=256, v1=256):
    """South-facing vertical wall quad at plane Z (CCW viewed from +Z)."""
    return (1, [
        (x0, y_top, z, _pst(u0, v0), None, nrm),
        (x0, y_bot, z, _pst(u0, v1), None, nrm),
        (x1, y_bot, z, _pst(u1, v1), None, nrm),
        (x1, y_top, z, _pst(u1, v0), None, nrm),
    ])


def make_vertical_quad_north(x0, x1, y_bot, y_top, z, nrm, u0=0, v0=0, u1=256, v1=256):
    """North-facing vertical wall quad at plane Z (CCW viewed from -Z)."""
    return (1, [
        (x1, y_top, z, _pst(u0, v0), None, nrm),
        (x1, y_bot, z, _pst(u0, v1), None, nrm),
        (x0, y_bot, z, _pst(u1, v1), None, nrm),
        (x0, y_top, z, _pst(u1, v0), None, nrm),
    ])


def make_vertical_quad_east(z0, z1, y_bot, y_top, x, nrm, u0=0, v0=0, u1=256, v1=256):
    """East-facing vertical wall quad at plane X (CCW viewed from +X)."""
    return (1, [
        (x, y_top, z1, _pst(u0, v0), None, nrm),
        (x, y_bot, z1, _pst(u0, v1), None, nrm),
        (x, y_bot, z0, _pst(u1, v1), None, nrm),
        (x, y_top, z0, _pst(u1, v0), None, nrm),
    ])


def make_vertical_quad_west(z0, z1, y_bot, y_top, x, nrm, u0=0, v0=0, u1=256, v1=256):
    """West-facing vertical wall quad at plane X (CCW viewed from -X)."""
    return (1, [
        (x, y_top, z0, _pst(u0, v0), None, nrm),
        (x, y_bot, z0, _pst(u0, v1), None, nrm),
        (x, y_bot, z1, _pst(u1, v1), None, nrm),
        (x, y_top, z1, _pst(u1, v0), None, nrm),
    ])


def make_sloped_stair_quad(x0, x1, z_north, z_south, y_north, y_south, nrm, u0=0, v0=0, u1=256, v1=256):
    """Sloped staircase quad climbing South (+Z, y_south) -> North (-Z, y_north) (CCW viewed from +Y)."""
    return (1, [
        (x0, y_north, z_north, _pst(u0, v0), None, nrm),
        (x0, y_south, z_south, _pst(u0, v1), None, nrm),
        (x1, y_south, z_south, _pst(u1, v1), None, nrm),
        (x1, y_north, z_north, _pst(u1, v0), None, nrm),
    ])


def pack_sky_chunk(perms, props_bytes, groups_prims, lib, bdhc_bytes, tex_meta, tex_to_pal, mdl_name="sky_chunk"):
    """Compile a complete Platinum 32x32 land_data chunk using verbatim map_tex_set[59] Spear Pillar materials."""
    per_bytes = struct.pack("<1024H", *perms)
    draw_order = [
        "dhole", "asasea", "sea", "criff", "criffp", "nsand",
        "blueglay", "dun08_chip_a", "dun08_chip_d", "dun08_chip_e",
        "dun08_chip_c", "newstep", "dun08_chip_b", "seaside3", "searock",
    ]
    MERGEABLE = {"nsand", "blueglay", "criff", "dun08_chip_a", "dun08_chip_d", "dun08_chip_e"}
    shell_items = []
    for key in draw_order:
        prs = groups_prims.get(key)
        if not prs:
            continue
        if key in MERGEABLE:
            prs = bfi.merge_flat_tile_quads(prs, lib["up_nrm"])
        if key == "criffp":
            mat_raw, sf, pal_name = lib["cliff_mat"], lib["cliff_sf"], "criff"
        elif key == "criff":
            mat_raw, sf, pal_name = lib["cap_mat"], lib["cap_sf"], "criff"
        else:
            mat_raw, sf, pal_name = lib["mats"][key]
            # Ensure clean directional Light-0 shading on all ancient stonework (except pitch-black dhole void)
            if key.startswith("dun08_"):
                mat_raw = lib["mats"]["blueglay"][0]
        dl = bbi.encode_prims_dl_compact(prs, 1.0 / 64.0)
        shell_items.append({
            "mat_name": f"sp_{key}",
            "tex_name": key,
            "pal_name": pal_name,
            "mat_raw": mat_raw,
            "shp_flag": sf,
            "dl_raw": dl,
        })
    bmd_bytes = bltc.build_spliced_cave_bmd0(shell_items, [], tex_meta, tex_to_pal, model_name=mdl_name)
    hdr = struct.pack("<4I", len(per_bytes), len(props_bytes), len(bmd_bytes), len(bdhc_bytes))
    return hdr + per_bytes + props_bytes + bmd_bytes + bdhc_bytes


def bfs_verify(label, perms_fn, w, h, start, targets):
    q = deque([start])
    vis = {start}
    while q:
        x, z = q.popleft()
        for dx, dz in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            nx, nz = x + dx, z + dz
            if 0 <= nx < w and 0 <= nz < h and (nx, nz) not in vis and perms_fn(nx, nz) == 0:
                vis.add((nx, nz))
                q.append((nx, nz))
    missing = [t for t in targets if t not in vis]
    assert not missing, f"[{label}] BFS FAILED from {start}! Unreachable targets: {missing} (reached {len(vis)} tiles)"
    print(f"  [BFS OK] {label}: {len(vis)} walkable tiles reachable from {start}; all targets {targets} verified!")


def build_exterior(ld_ents, lib, tex_meta, tex_to_pal):
    """Build 2x2 64x64 Sky Pillar Exterior:
      - Warm golden Sinnoh sand (`nsand`) plateau surrounded by 4-tier `criffp` coastal cliffs & `sea`
      - NO central spawn rock! Clean flat sandy arrival with Spear Pillar portal on a stone sigil pad
        at global (32, 34), player spawns cleanly on flat sand at (32, 33) facing straight north at the tower!
      - Verbatim Lost Tower (`bm[445]`) at north crown flanked by Spear Pillar columns (`bm[508]`, `bm[512]`)
      - All giant brown rocks replaced with crisp small grey Platinum rocks (`bm[501]` r227_o0, scale=0.34)!
    """
    ew, eh, grid = bfi.read_emerald_map(24, 78)
    W, H = 64, 64

    tier = [[0] * W for _ in range(H)]
    kind = [["sea"] * W for _ in range(H)]

    # Flood-fill Emerald's sandy island plateau (excluding the old cave hill — flatten it into golden sand!)
    q = deque([(14, 7)])
    plateau = {(14, 7)}
    while q:
        ex, ey = q.popleft()
        for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            nx, ny = ex + dx, ey + dy
            if 0 <= nx < ew and 0 <= ny < eh and (nx, ny) not in plateau:
                _, col, _ = grid[ny][nx]
                if col == 0 and ny <= 17:
                    plateau.add((nx, ny))
                    q.append((nx, ny))

    # Flatten the old central cave hill (x=15..20, y=9..13) into open golden sand (NO spawn rock!)
    for ey in range(9, 15):
        for ex in range(14, 21):
            plateau.add((ex, ey))

    tower_em = set()
    boulder_em = set()
    for ey in range(eh):
        for ex in range(ew):
            _, col, _ = grid[ey][ex]
            if 11 <= ex <= 17 and 0 <= ey <= 5:
                tower_em.add((ex, ey))
                plateau.add((ex, ey))
            elif col != 0 and ey <= 16 and not (14 <= ex <= 20 and 9 <= ey <= 14):
                nbr_p = sum(1 for dx, dy in ((1,0),(-1,0),(0,1),(0,-1),(1,1),(-1,1),(1,-1),(-1,-1))
                            if (ex+dx, ey+dy) in plateau)
                if nbr_p >= 3:
                    boulder_em.add((ex, ey))
                    plateau.add((ex, ey))

    # Fill any tiny 1-tile interior holes in plateau
    for ey in range(1, 16):
        for ex in range(5, 23):
            if (ex, ey) not in plateau:
                nbr_p = sum(1 for dx, dy in ((1,0),(-1,0),(0,1),(0,-1)) if (ex+dx, ey+dy) in plateau)
                if nbr_p >= 3:
                    plateau.add((ex, ey))

    # Keep central approach & south portal landing 100% open & clean!
    # Portal cleanly on flat sand at em(14, 15) -> global (32, 35);
    # Player spawns cleanly on flat sand at em(14, 12) -> global (32, 32) facing UP (zero portal overlap, Lost Tower in view)!
    portal_em = (14, 15)
    spawn_em  = (14, 12)
    for ey in range(5, 16):
        for ex in range(12, 17):
            boulder_em.discard((ex, ey))
    # Fill the south cliff rim cleanly at ey=15, ex=13..15 so the portal sits on flat open golden sand
    for ex in range(12, 17):
        plateau.add((ex, 15))
    # Also remove any boulders directly next to tower columns
    for ex, ey in ((11, 5), (17, 5), (10, 6), (18, 6)):
        boulder_em.discard((ex, ey))

    for (ex, ey) in plateau:
        x, z = ex + EXT_OX, ey + EXT_OZ
        tier[z][x] = 4
        if (ex, ey) in tower_em:
            kind[z][x] = "tower_door" if (ex, ey) == (14, 5) else "tower"
        elif (ex, ey) == portal_em:
            kind[z][x] = "portal_pad"
        elif 13 <= ex <= 15 and 6 <= ey <= 8:
            kind[z][x] = "plaza"  # Ancient weathered Spear Pillar entrance apron
        elif (ex, ey) in boulder_em:
            kind[z][x] = "boulder"
        else:
            kind[z][x] = "sand"

    # South sand spit below south cliff (ey=20..22, ex=11..17) at Tier 1
    for ey in range(20, 23):
        for ex in range(11, 18):
            x, z = ex + EXT_OX, ey + EXT_OZ
            if tier[z][x] == 0:
                tier[z][x] = 1
                kind[z][x] = "sand_low"

    # 1-Lipschitz corner heightfield CH[H+1][W+1] (watertight 4-tier stepped coastal cliffs!)
    CH = [[0] * (W + 1) for _ in range(H + 1)]
    for z in range(H):
        for x in range(W):
            t = tier[z][x]
            if t > 0:
                for dz in (0, 1):
                    for dx in (0, 1):
                        if t > CH[z + dz][x + dx]:
                            CH[z + dz][x + dx] = t
    for _ in range(8):
        changed = False
        for cy in range(H + 1):
            for cx in range(W + 1):
                m = CH[cy][cx]
                for dy in (-1, 0, 1):
                    for dx in (-1, 0, 1):
                        ny, nx = cy + dy, cx + dx
                        if 0 <= ny <= H and 0 <= nx <= W and CH[ny][nx] - 1 > m:
                            m = CH[ny][nx] - 1
                if m > CH[cy][cx]:
                    CH[cy][cx] = m
                    changed = True
        if not changed:
            break

    groups = {(cx, cz): {k: [] for k in (
        "sea", "criff", "criffp", "nsand", "blueglay", "dun08_chip_a", "dun08_chip_d", "searock",
    )} for cx in (0, 1) for cz in (0, 1)}
    perms = {(cx, cz): [0x8000] * 1024 for cx in (0, 1) for cz in (0, 1)}
    elev_f = {(cx, cz): [[Y_SEA] * 32 for _ in range(32)] for cx in (0, 1) for cz in (0, 1)}
    chunk_props = {(cx, cz): bytearray() for cx in (0, 1) for cz in (0, 1)}
    nrm = lib["up_nrm"]

    # 1. Endless Sinnoh ocean across ALL 4 chunks
    for cx in (0, 1):
        for cz in (0, 1):
            g = groups[(cx, cz)]
            for tz in range(0, 32, 8):
                for tx in range(0, 32, 8):
                    g["sea"].append(bfi.make_flat_quad(tx * 16.0, tz * 16.0, (tx + 8) * 16.0, (tz + 8) * 16.0, Y_SEA, nrm, 0, 0, 2048, 2048))

    # 2. Watertight 12-piece Game Freak criffp coastal cliffs + outer criff caps!
    bfi.emit_cliff_walls_from_corners(CH, W, H, lib, groups, {})

    # 3. Emit key architectural props FIRST (strictly within Platinum's 32-prop/chunk limit!):
    #    - Lost Tower (bm[445] r209s01) centered right on the north tower footprint (global x=32.5, z=22.0)
    chunk_props[(1, 0)] += bfi.pack_prop_entry(445, 8.0, Y_TOP, 22.0 * 16.0, 1.18)
    #    - Majestic Spear Pillar columns (bm[508]) flanking the tower entrance
    chunk_props[(0, 0)] += bfi.pack_prop_entry(508, 30.0 * 16.0 + 8.0, Y_TOP, 25.0 * 16.0 + 8.0, 0.62)
    chunk_props[(1, 0)] += bfi.pack_prop_entry(508, 2.0 * 16.0 + 8.0, Y_TOP, 25.0 * 16.0 + 8.0, 0.62)
    #    - Broken weathered column stumps (bm[512], bm[513]) flanking the outer approach
    chunk_props[(0, 0)] += bfi.pack_prop_entry(512, 28.0 * 16.0 + 8.0, Y_TOP, 27.0 * 16.0 + 8.0, 0.48)
    chunk_props[(1, 0)] += bfi.pack_prop_entry(513, 4.0 * 16.0 + 8.0, Y_TOP, 27.0 * 16.0 + 8.0, 0.48)
    #    - Spear Pillar dimensional return portal (bm[579]) cleanly on flat south sand at global (32, 35) -> chunk (1,1) local (0,3)!
    chunk_props[(1, 1)] += bfi.pack_prop_entry(579, 0.0 * 16.0 + 8.0, Y_TOP, 3.0 * 16.0 + 8.0, 0.72)

    col_blocked = {(30, 25), (34, 25), (28, 27), (36, 27)}

    # 4. Emit golden sand plateau, ancient stone tower apron, portal pad, and small grey rocks!
    for z in range(H):
        for x in range(W):
            cx, cz = x // 32, z // 32
            lx, lz = x % 32, z % 32
            x0, z0 = lx * 16.0, lz * 16.0
            g = groups[(cx, cz)]
            cs = (CH[z][x], CH[z][x + 1], CH[z + 1][x], CH[z + 1][x + 1])
            lo, hi = min(cs), max(cs)
            if lo != hi:
                perms[(cx, cz)][lz * 32 + lx] = 0x8000
                elev_f[(cx, cz)][lz][lx] = (lo + hi) * 8.0
                continue
            if lo == 0:
                perms[(cx, cz)][lz * 32 + lx] = 0x8000
                elev_f[(cx, cz)][lz][lx] = Y_SEA
                continue

            y_surf = lo * 16.0
            k = kind[z][x]
            elev_f[(cx, cz)][lz][lx] = y_surf

            if k == "sand":
                g["nsand"].append(bfi.make_flat_quad(x0, z0, x0 + 16.0, z0 + 16.0, y_surf, nrm))
                perms[(cx, cz)][lz * 32 + lx] = 0x8000 if (x, z) in col_blocked else 0x0000
            elif k == "plaza":
                mat = "dun08_chip_d" if (x, z) == (32, 26) else "dun08_chip_a"
                g[mat].append(bfi.make_flat_quad(x0, z0, x0 + 16.0, z0 + 16.0, y_surf, nrm))
                perms[(cx, cz)][lz * 32 + lx] = 0x8000 if (x, z) in col_blocked else 0x0000
            elif k == "portal_pad":
                g["nsand"].append(bfi.make_flat_quad(x0, z0, x0 + 16.0, z0 + 16.0, y_surf, nrm))
                perms[(cx, cz)][lz * 32 + lx] = 0x0000
            elif k == "sand_low":
                g["nsand"].append(bfi.make_flat_quad(x0, z0, x0 + 16.0, z0 + 16.0, y_surf, nrm))
                perms[(cx, cz)][lz * 32 + lx] = 0x8000
            elif k == "boulder":
                g["nsand"].append(bfi.make_flat_quad(x0, z0, x0 + 16.0, z0 + 16.0, y_surf, nrm))
                if (x, z) not in col_blocked and (len(chunk_props[(cx, cz)]) // 48) < 28:
                    chunk_props[(cx, cz)] += bfi.pack_prop_entry(501, x0 + 8.0, y_surf, z0 + 8.0, GREY_ROCK_SCALE)
                    perms[(cx, cz)][lz * 32 + lx] = 0x8000
                else:
                    perms[(cx, cz)][lz * 32 + lx] = 0x0000
            elif k == "tower":
                g["dun08_chip_a"].append(bfi.make_flat_quad(x0, z0, x0 + 16.0, z0 + 16.0, y_surf, nrm))
                perms[(cx, cz)][lz * 32 + lx] = 0x8000
            elif k == "tower_door":
                g["dun08_chip_a"].append(bfi.make_flat_quad(x0, z0, x0 + 16.0, z0 + 16.0, y_surf, nrm))
                perms[(cx, cz)][lz * 32 + lx] = 0x0000
            else:
                g["criff"].append(bfi.make_flat_quad(x0, z0, x0 + 16.0, z0 + 16.0, y_surf, nrm))
                perms[(cx, cz)][lz * 32 + lx] = 0x8000

    # 5. Verbatim Sinnoh searock billboards around the surrounding ocean!
    sr_k, sr_vs = lib["searock_prim"]
    for ex, ey in ((2, 13), (0, 16), (4, 19), (6, 22), (25, 17), (26, 20), (3, 4), (24, 5)):
        gx, gz = ex + EXT_OX, ey + EXT_OZ
        if CH[gz][gx] == 0 and CH[gz + 1][gx + 1] == 0:
            cx, cz = gx // 32, gz // 32
            lx, lz = gx % 32, gz % 32
            groups[(cx, cz)]["searock"].append(
                (sr_k, [(vx + lx * 16.0, vy + Y_SEA, vz + lz * 16.0, uv, col, tn) for (vx, vy, vz, uv, col, tn) in sr_vs])
            )

    # Verify walkability from flat-sand spawn (32, 32) -> tower doorway (32, 25) AND return portal (32, 35)!
    bfs_verify(
        "SkyPillar_Outside",
        lambda x, z: perms[(x // 32, z // 32)][(z % 32) * 32 + (x % 32)],
        W, H,
        start=(32, 32),
        targets=[(32, 25), (32, 26), (32, 35)],
    )

    chunk_map = {(0, 0): 437, (1, 0): 438, (0, 1): 439, (1, 1): 440}
    out = {}
    for (cx, cz), lid in chunk_map.items():
        bdhc = bfi.build_bdhc_from_tile_grid(elev_f[(cx, cz)], {})
        blob = pack_sky_chunk(
            perms[(cx, cz)], bytes(chunk_props[(cx, cz)]), groups[(cx, cz)], lib, bdhc, tex_meta, tex_to_pal, f"sky_ext_{lid}"
        )
        out[f"sky_ext_{lid}.bin"] = blob
        print(f"  Exterior chunk ({cx},{cz}) -> sky_ext_{lid}.bin: {len(blob):,} B (props={len(chunk_props[(cx,cz)])//48})")
    return out


def build_interior_floor(floor_num, em_map_id, entry_em, exit_em, lib, tex_meta, tex_to_pal):
    """Build one 14x14 Sky Pillar Interior Floor (1F..5F) using verbatim Spear Pillar stone assets:
      - Clean uniform ancient cool-slate stone (`blueglay`) floor with weathered temple stone
        (`dun08_chip_a`) doorway aprons & carved temple walls (`dun08_chip_b`) — ZERO checkerboard!
      - Real 3D grey stone staircases (`dun08_chip_c`) inside every north stairwell alcove!
      - Deep pitch-black central abyss shaft framed with vertical stone shaft walls (`seaside3`)!
      - Small weathered grey Platinum rocks (`bm[501]` r227_o0, scale=0.34, strictly <= 28 props/chunk
        with ZERO invisible walls)!
    """
    ew, eh, grid = bfi.read_emerald_map(24, em_map_id)
    assert (ew, eh) == (14, 14)

    shaft = set()
    if floor_num <= 4:
        for ey in range(5, 11):
            for ex in range(4, 10):
                shaft.add((ex, ey))
    else:
        for ey in range(4, 12):
            for ex in range(3, 11):
                shaft.add((ex, ey))

    boulders = set()
    doors = set(entry_em) | set(exit_em)

    for ey in range(eh):
        for ex in range(ew):
            _, col, _ = grid[ey][ex]
            if (ex, ey) in doors or ey <= 1 or (ex, ey) in shaft:
                continue
            if col != 0:
                boulders.add((ex, ey))

    # On 4F, open a clean 2-tile passage at (2,3), (3,3), (1,4) since cracked floors are omitted
    if floor_num == 4:
        for bx, by in ((2, 3), (3, 3), (1, 4)):
            boulders.discard((bx, by))

    # Keep tiles directly in front of every door clear
    for dx, dy in doors:
        if dy == 1 and dy + 1 < eh:
            boulders.discard((dx, dy + 1))
        if dy == 13 and dy - 1 >= 0:
            boulders.discard((dx, dy - 1))

    # Strictly cap boulders to 26 per chunk so Platinum NEVER drops a prop (and ZERO invisible walls!)
    boulder_list = sorted(boulders)
    if len(boulder_list) > 26:
        # Thin evenly while preserving Emerald's iconic silhouette
        step = len(boulder_list) / 26.0
        boulders = {boulder_list[int(i * step)] for i in range(26)}

    g = {k: [] for k in ("dhole", "blueglay", "dun08_chip_a", "dun08_chip_b", "dun08_chip_c", "dun08_chip_d", "seaside3")}
    perms = [0x8000] * 1024
    props = bytearray()
    nrm = lib["up_nrm"]

    # 1. Pitch-black void backing across entire 32x32 chunk (uses upper solid-black region of verbatim `dhole`!)
    for tz in range(0, 32, 8):
        for tx in range(0, 32, 8):
            g["dhole"].append(bfi.make_flat_quad(tx * 16.0, tz * 16.0, (tx + 8) * 16.0, (tz + 8) * 16.0, Y_FLOOR - 24.0, nrm, 0, 0, 16, 16))

    rx0, rx1 = INT_OX * 16.0, (INT_OX + ew) * 16.0
    rz0, rz1 = (INT_OZ + 2) * 16.0, (INT_OZ + eh) * 16.0
    wall_top = Y_FLOOR + 32.0

    # Place 2 broken Spear Pillar corner columns on the north chamber corners for monumental ancient feel!
    props += bfi.pack_prop_entry(512, (INT_OX + 0) * 16.0 + 8.0, Y_FLOOR, (INT_OZ + 2) * 16.0 + 8.0, 0.45)
    props += bfi.pack_prop_entry(513, (INT_OX + ew - 1) * 16.0 + 8.0, Y_FLOOR, (INT_OZ + 2) * 16.0 + 8.0, 0.45)
    boulders.discard((0, 2))
    boulders.discard((ew - 1, 2))
    corner_cols = {(0, 2), (ew - 1, 2)}

    # 2. North ancient temple wall (dun08_chip_b) with recessed 3D stone staircases (dun08_chip_c)!
    north_doors = {dx for (dx, dy) in doors if dy == 1}
    for ex in range(ew):
        x0 = (INT_OX + ex) * 16.0
        # Dark void cap behind north wall
        g["dhole"].append(bfi.make_flat_quad(x0, INT_OZ * 16.0, x0 + 16.0, rz0, wall_top, nrm, 0, 0, 16, 16))
        if ex in north_doors:
            # Recessed stairwell alcove with sloped 3D stone staircase rising into the tower!
            g["dun08_chip_c"].append(make_sloped_stair_quad(x0, x0 + 16.0, rz0 - 16.0, rz0, Y_FLOOR + 12.0, Y_FLOOR, nrm))
            g["dhole"].append(make_vertical_quad_south(x0, x0 + 16.0, Y_FLOOR + 12.0, wall_top, rz0 - 16.0, nrm, 0, 0, 16, 16))
            g["dun08_chip_b"].append(make_vertical_quad_east(rz0 - 16.0, rz0, Y_FLOOR, wall_top, x0, nrm))
            g["dun08_chip_b"].append(make_vertical_quad_west(rz0 - 16.0, rz0, Y_FLOOR, wall_top, x0 + 16.0, nrm))
            gx, gz = INT_OX + ex, INT_OZ + 1
            perms[gz * 32 + gx] = 0x0000
        else:
            g["dun08_chip_b"].append(make_vertical_quad_south(x0, x0 + 16.0, Y_FLOOR, wall_top, rz0, nrm))

    # West & East ancient temple walls (dun08_chip_b) + dark outer caps
    for ey in range(2, eh):
        z0 = (INT_OZ + ey) * 16.0
        g["dun08_chip_b"].append(make_vertical_quad_east(z0, z0 + 16.0, Y_FLOOR, wall_top, rx0, nrm))
        g["dun08_chip_b"].append(make_vertical_quad_west(z0, z0 + 16.0, Y_FLOOR, wall_top, rx1, nrm))
        g["dhole"].append(bfi.make_flat_quad(rx0 - 32.0, z0, rx0, z0 + 16.0, wall_top, nrm, 0, 0, 16, 16))
        g["dhole"].append(bfi.make_flat_quad(rx1, z0, rx1 + 32.0, z0 + 16.0, wall_top, nrm, 0, 0, 16, 16))

    # 3. Emit floor tiles (clean uniform blueglay slate stone + dun08_chip_a doorway aprons!),
    #    deep central abyss shaft, and small grey rocks (bm[501])!
    for ey in range(2, eh):
        for ex in range(ew):
            gx, gz = INT_OX + ex, INT_OZ + ey
            x0, z0 = gx * 16.0, gz * 16.0
            if (ex, ey) in shaft:
                # Pitch-black vertical shaft abyss dropping 24 units down with inner dark stone walls!
                g["dhole"].append(bfi.make_flat_quad(x0, z0, x0 + 16.0, z0 + 16.0, Y_FLOOR - 24.0, nrm, 0, 0, 16, 16))
                if (ex, ey - 1) not in shaft:
                    g["seaside3"].append(make_vertical_quad_south(x0, x0 + 16.0, Y_FLOOR - 24.0, Y_FLOOR, z0, nrm))
                if (ex - 1, ey) not in shaft:
                    g["seaside3"].append(make_vertical_quad_east(z0, z0 + 16.0, Y_FLOOR - 24.0, Y_FLOOR, x0, nrm))
                if (ex + 1, ey) not in shaft:
                    g["seaside3"].append(make_vertical_quad_west(z0, z0 + 16.0, Y_FLOOR - 24.0, Y_FLOOR, x0 + 16.0, nrm))
                perms[gz * 32 + gx] = 0x8000
            elif (ex, ey) in doors and ey == 13:
                # 1F South exit stone steps -> Exterior
                g["dun08_chip_c"].append(bfi.make_flat_quad(x0, z0, x0 + 16.0, z0 + 16.0, Y_FLOOR, nrm))
                perms[gz * 32 + gx] = 0x0000
            elif (ex, ey) in corner_cols:
                g["dun08_chip_a"].append(bfi.make_flat_quad(x0, z0, x0 + 16.0, z0 + 16.0, Y_FLOOR, nrm))
                perms[gz * 32 + gx] = 0x8000
            elif (ex, ey) in boulders:
                g["blueglay"].append(bfi.make_flat_quad(x0, z0, x0 + 16.0, z0 + 16.0, Y_FLOOR, nrm))
                props += bfi.pack_prop_entry(501, x0 + 8.0, Y_FLOOR, z0 + 8.0, GREY_ROCK_SCALE)
                perms[gz * 32 + gx] = 0x8000
            else:
                # Ancient carved stone threshold directly in front of stairs; uniform slate blueglay elsewhere!
                if ey == 2 and ex in north_doors:
                    g["dun08_chip_d"].append(bfi.make_flat_quad(x0, z0, x0 + 16.0, z0 + 16.0, Y_FLOOR, nrm))
                elif ey == 2 or ey == 13 or ex == 0 or ex == ew - 1:
                    g["dun08_chip_a"].append(bfi.make_flat_quad(x0, z0, x0 + 16.0, z0 + 16.0, Y_FLOOR, nrm))
                else:
                    g["blueglay"].append(bfi.make_flat_quad(x0, z0, x0 + 16.0, z0 + 16.0, Y_FLOOR, nrm))
                perms[gz * 32 + gx] = 0x0000

    s_em = entry_em[0]
    t_em = [(INT_OX + tx, INT_OZ + ty) for (tx, ty) in exit_em]
    bfs_verify(f"SkyPillar_{floor_num}F", lambda x, z: perms[z * 32 + x], 32, 32,
               start=(INT_OX + s_em[0], INT_OZ + s_em[1]), targets=t_em)

    bdhc = bbi.build_flat_plateau_bdhc(Y_FLOOR)
    blob = pack_sky_chunk(perms, bytes(props), g, lib, bdhc, tex_meta, tex_to_pal, f"sky_pillar_{floor_num}f")
    print(f"  Floor {floor_num}F -> sky_pillar_{floor_num}f.bin: {len(blob):,} B (props={len(props)//48})")
    return blob


def build_apex_6f(ld_ents, lib, tex_meta, tex_to_pal):
    """Build Sky Pillar 6F Apex (27x24 -> 1x1 32x32 chunk, 100% verbatim Platinum Spear Pillar assets):
      - TRUE 2-TIER ELEVATED SUMMIT:
          * South Lower Arrival Terrace (ey=15..17, Y = 48.0): 5F stairwell at em(16,14) -> (18,18),
            spawn at em(16,15) -> (18,19).
          * Wide 3D Stone Staircase (ex=11..12, ey=14): verbatim `dun08_chip_c` stone steps climbing
            from Y=48.0 up to Y=64.0 with exact 45-degree sloped BDHC ramp plates!
          * Elevated Retaining Wall (ey=14, ex != 11,12,16): 16-unit tall Spear Pillar stone wall
            (`dun08_chip_b`) + upper parapet edge (`ey=13`, Y=64.0 -> Y=74.0) framing the summit!
          * North Upper Summit Sanctuary (ey=3..12, Y = 64.0): clean slate stone (`blueglay`) +
            ancient temple ceremonial runner (`dun08_chip_a`) leading to Zinnia (16,15) and
            Rayquaza's sacred carved Delta sigil altar (`dun08_chip_d`) at (16,10)!
      - Framed by Spear Pillar columns (`bm[508]`, `bm[512]`, `bm[513]`) + small grey rocks (`bm[501]`,
        scale=0.34, strictly <= 28 props/chunk, ZERO invisible walls)!
      - Open bright sky horizon (`asasea` far below at Y=2.0) + clear weather (NO fog!).
    """
    ew, eh, grid = bfi.read_emerald_map(24, 85)
    assert (ew, eh) == (27, 24)

    g = {k: [] for k in ("asasea", "blueglay", "dun08_chip_a", "dun08_chip_b", "dun08_chip_c", "dun08_chip_d", "seaside3", "dhole")}
    perms = [0x8000] * 1024
    elev_f = [[Y_SEA] * 32 for _ in range(32)]
    stair_tiles = {}
    props = bytearray()
    nrm = lib["up_nrm"]

    # 1. Open void below summit so Spear Pillar's drifting cloud/fog haze (OVERWORLD_WEATHER_CLEAR_13)
    #    fills the abyss cleanly instead of rendering sea tiles below the tower peak.

    # 2. Emit Spear Pillar columns FIRST (strictly <= 28 total props in chunk!):
    #    - 4 tall intact Spear Pillar columns flanking Rayquaza's altar & top of staircase
    tall_pillars = {(10, 5), (18, 5), (10, 12), (13, 12)}
    #    - 4 weathered broken column stumps flanking mid-sanctuary & lower terrace
    broken_pillars = {(10, 9), (18, 9), (18, 12), (9, 16)}
    all_pillars = tall_pillars | broken_pillars

    for ex, ey in sorted(tall_pillars):
        gx, gz = TOP_OX + ex, TOP_OZ + ey
        props += bfi.pack_prop_entry(508, gx * 16.0 + 8.0, Y_APEX_HIGH, gz * 16.0 + 8.0, 0.65)
    for i, (ex, ey) in enumerate(sorted(broken_pillars)):
        gx, gz = TOP_OX + ex, TOP_OZ + ey
        y_p = Y_APEX_LOW if ey >= 15 else Y_APEX_HIGH
        bm_id = 512 if (i & 1) == 0 else 513
        props += bfi.pack_prop_entry(bm_id, gx * 16.0 + 8.0, y_p, gz * 16.0 + 8.0, 0.50)

    # Keep central ceremonial walkway, staircase landing, Zinnia, Rayquaza, and 5F arrival clear of rocks
    sanctuary_clear = set()
    for ey in range(4, 14):
        for ex in range(10, 18):
            sanctuary_clear.add((ex, ey))
    for ey in range(15, 18):
        for ex in range(10, 19):
            sanctuary_clear.add((ex, ey))

    parapet_top = Y_APEX_HIGH + 10.0

    for ey in range(3, 18):
        for ex in range(ew):
            gx, gz = TOP_OX + ex, TOP_OZ + ey
            x0, z0 = gx * 16.0, gz * 16.0
            _, col, _ = grid[ey][ex]

            # --- ROW ey == 14: Elevated Retaining Wall + REAL 3D STONE STAIRCASE + 5F Stairwell Door! ---
            if ey == 14:
                if ex in (11, 12):
                    # REAL 3D SLOPED STONE STAIRCASE climbing Y=48.0 -> Y=64.0!
                    g["dun08_chip_c"].append(
                        make_sloped_stair_quad(x0, x0 + 16.0, z0, z0 + 16.0, Y_APEX_HIGH, Y_APEX_LOW, nrm)
                    )
                    # Stone side cheeks flanking the staircase
                    if ex == 11:
                        g["dun08_chip_b"].append(make_vertical_quad_east(z0, z0 + 16.0, Y_APEX_LOW, Y_APEX_HIGH, x0, nrm))
                    if ex == 12:
                        g["dun08_chip_b"].append(make_vertical_quad_west(z0, z0 + 16.0, Y_APEX_LOW, Y_APEX_HIGH, x0 + 16.0, nrm))
                    perms[gz * 32 + gx] = 0x0000
                    elev_f[gz][gx] = Y_APEX_LOW
                    stair_tiles[(gx, gz)] = (Y_APEX_LOW, Y_APEX_HIGH)
                elif ex == 16:
                    # 5F Stairwell return alcove recessed into the retaining wall!
                    g["dun08_chip_c"].append(bfi.make_flat_quad(x0, z0, x0 + 16.0, z0 + 16.0, Y_APEX_LOW, nrm))
                    g["dhole"].append(make_vertical_quad_south(x0, x0 + 16.0, Y_APEX_LOW, Y_APEX_HIGH, z0, nrm, 0, 0, 16, 16))
                    g["dun08_chip_b"].append(make_vertical_quad_east(z0, z0 + 16.0, Y_APEX_LOW, Y_APEX_HIGH, x0, nrm))
                    g["dun08_chip_b"].append(make_vertical_quad_west(z0, z0 + 16.0, Y_APEX_LOW, Y_APEX_HIGH, x0 + 16.0, nrm))
                    perms[gz * 32 + gx] = 0x0000
                    elev_f[gz][gx] = Y_APEX_LOW
                else:
                    # Solid 16-unit tall weathered Spear Pillar stone retaining wall supporting upper summit!
                    g["dun08_chip_a"].append(bfi.make_flat_quad(x0, z0, x0 + 16.0, z0 + 16.0, Y_APEX_HIGH, nrm))
                    g["dun08_chip_b"].append(make_vertical_quad_south(x0, x0 + 16.0, Y_APEX_LOW, Y_APEX_HIGH, z0 + 16.0, nrm))
                    if ex == 0:
                        g["seaside3"].append(make_vertical_quad_west(z0, z0 + 16.0, Y_SEA, Y_APEX_HIGH, x0, nrm))
                    if ex == ew - 1:
                        g["seaside3"].append(make_vertical_quad_east(z0, z0 + 16.0, Y_SEA, Y_APEX_HIGH, x0 + 16.0, nrm))
                    perms[gz * 32 + gx] = 0x8000
                    elev_f[gz][gx] = Y_APEX_HIGH
                continue

            # --- ROW ey == 13: Upper Summit South Parapet Wall + Open Staircase Top Landing! ---
            if ey == 13:
                if ex in (11, 12):
                    # Seamless stone landing at top of the 3D staircase (Y = 64.0)
                    g["dun08_chip_a"].append(bfi.make_flat_quad(x0, z0, x0 + 16.0, z0 + 16.0, Y_APEX_HIGH, nrm))
                    perms[gz * 32 + gx] = 0x0000
                    elev_f[gz][gx] = Y_APEX_HIGH
                else:
                    # Low ancient stone balustrade along the south cliff rim of upper summit
                    g["dun08_chip_a"].append(bfi.make_flat_quad(x0, z0, x0 + 16.0, z0 + 16.0, parapet_top, nrm))
                    g["dun08_chip_b"].append(make_vertical_quad_south(x0, x0 + 16.0, Y_APEX_HIGH, parapet_top, z0 + 16.0, nrm))
                    g["dun08_chip_b"].append(make_vertical_quad_north(x0, x0 + 16.0, Y_APEX_HIGH, parapet_top, z0, nrm))
                    if ex == 0:
                        g["seaside3"].append(make_vertical_quad_west(z0, z0 + 16.0, Y_SEA, parapet_top, x0, nrm))
                    if ex == ew - 1:
                        g["seaside3"].append(make_vertical_quad_east(z0, z0 + 16.0, Y_SEA, parapet_top, x0 + 16.0, nrm))
                    perms[gz * 32 + gx] = 0x8000
                    elev_f[gz][gx] = parapet_top
                continue

            # --- LOWER TERRACE (ey=15..17, Y=48.0) vs UPPER SUMMIT (ey=3..12, Y=64.0) ---
            y_cur = Y_APEX_LOW if ey >= 15 else Y_APEX_HIGH
            elev_f[gz][gx] = y_cur

            # Choose cohesive verbatim Spear Pillar temple stonework!
            if (ex, ey) == (14, 6):
                # Rayquaza's sacred carved Delta sigil altar!
                g["dun08_chip_d"].append(bfi.make_flat_quad(x0, z0, x0 + 16.0, z0 + 16.0, y_cur, nrm))
            elif (13 <= ex <= 15 and 5 <= ey <= 12) or (11 <= ex <= 15 and ey == 12) or (ey == 3) or (ey == 17) or (ex in (0, ew - 1)):
                # Ancient carved temple stone runner & perimeter trim (`dun08_chip_a`)
                g["dun08_chip_a"].append(bfi.make_flat_quad(x0, z0, x0 + 16.0, z0 + 16.0, y_cur, nrm))
            else:
                # Cool weathered slate stone (`blueglay`) matching Emerald's Sky Pillar summit!
                g["blueglay"].append(bfi.make_flat_quad(x0, z0, x0 + 16.0, z0 + 16.0, y_cur, nrm))

            # Vertical drop-off tower walls into the open sky below!
            if ey == 3:
                g["seaside3"].append(make_vertical_quad_north(x0, x0 + 16.0, Y_SEA, y_cur, z0, nrm))
            if ey == 17:
                g["seaside3"].append(make_vertical_quad_south(x0, x0 + 16.0, Y_SEA, y_cur, z0 + 16.0, nrm))
            if ex == 0:
                g["seaside3"].append(make_vertical_quad_west(z0, z0 + 16.0, Y_SEA, y_cur, x0, nrm))
            if ex == ew - 1:
                g["seaside3"].append(make_vertical_quad_east(z0, z0 + 16.0, Y_SEA, y_cur, x0 + 16.0, nrm))

            # Walkability & small grey weathered rocks (ZERO invisible walls!)
            if ey == 3 or ex == 0 or ex == ew - 1 or (ex, ey) in all_pillars:
                perms[gz * 32 + gx] = 0x8000
            elif col != 0 and (ex, ey) not in sanctuary_clear and (ex + ey) % 3 == 0 and (len(props) // 48) < 26:
                props += bfi.pack_prop_entry(501, x0 + 8.0, y_cur, z0 + 8.0, GREY_ROCK_SCALE)
                perms[gz * 32 + gx] = 0x8000
            else:
                perms[gz * 32 + gx] = 0x0000

    # Verify BFS from 5F lower arrival (18,19) -> UP the 3D staircase (13..14,18->17) -> Zinnia (16,15) -> Rayquaza (16,11)!
    bfs_verify(
        "SkyPillar_Top_6F",
        lambda x, z: perms[z * 32 + x],
        32, 32,
        start=(18, 19),
        targets=[(18, 18), (13, 18), (13, 17), (16, 16), (16, 15), (16, 11)],
    )

    bdhc = bfi.build_bdhc_from_tile_grid(elev_f, stair_tiles)
    blob = pack_sky_chunk(perms, bytes(props), g, lib, bdhc, tex_meta, tex_to_pal, "sky_pillar_6f")
    print(f"  Apex 6F -> sky_pillar_6f.bin: {len(blob):,} B (props={len(props)//48}, stairs={len(stair_tiles)})")
    return blob


def main():
    ld_ents = bfi.parse_narc(os.path.join(SRC_ASSETS, "fielddata/land_data/land_data.narc"))
    mt_ents = bfi.parse_narc(os.path.join(SRC_ASSETS, "fielddata/areadata/area_map_tex/map_tex_set.narc"))
    lib = extract_sky_pillar_library(ld_ents)

    os.makedirs(OUT_DIR, exist_ok=True)
    os.makedirs(QA_OUT, exist_ok=True)

    # Use verbatim Platinum Spear Pillar `map_tex_set[59]` for ALL Sky Pillar maps (Exterior, 1F..5F, 6F Apex)!
    btx59 = mt_ents[59]
    t59, p59 = brv.parse_btx0_raw(btx59)[:2]
    tex_meta_59 = {nm: (info["w"], info["h"], 0, 0) for nm, info in t59.items()}
    tex_to_pal_59 = {}
    for nm in tex_meta_59:
        if nm in lib["mats"] and lib["mats"][nm][2] in p59:
            tex_to_pal_59[nm] = lib["mats"][nm][2]
        elif nm in p59:
            tex_to_pal_59[nm] = nm
        elif (nm + "_pl") in p59:
            tex_to_pal_59[nm] = nm + "_pl"
        else:
            tex_to_pal_59[nm] = nm
    tex_to_pal_59["nsand"] = "sandset"
    tex_to_pal_59["criffp"] = "criff"

    files = {}
    print("Building Sky Pillar Exterior (v2 — golden sand, NO spawn rock, small grey rocks, Lost Tower)...")
    files.update(build_exterior(ld_ents, lib, tex_meta_59, tex_to_pal_59))

    print("Building Sky Pillar Interior 1F..5F (v2 — Spear Pillar stone, real stairs, small grey rocks)...")
    floor_specs = [
        (1, 79, [(6, 13), (7, 13)], [(10, 1)]),
        (2, 80, [(10, 1)],          [(3, 1)]),
        (3, 81, [(3, 1)],           [(11, 1)]),
        (4, 82, [(11, 1)],          [(3, 1)]),
        (5, 84, [(3, 1)],           [(10, 1)]),
    ]
    for fnum, mid, ent_d, ext_d in floor_specs:
        files[f"sky_pillar_{fnum}f.bin"] = build_interior_floor(fnum, mid, ent_d, ext_d, lib, tex_meta_59, tex_to_pal_59)

    print("Building Sky Pillar 6F Apex (v2 — 2-tier summit, 3D stone staircase + sloped BDHC, small grey rocks)...")
    files["sky_pillar_6f.bin"] = build_apex_6f(ld_ents, lib, tex_meta_59, tex_to_pal_59)

    # Verbatim Platinum Spear Pillar texture archive for both Outdoor (53) and Interior (52)!
    files["map_tex_set_53.nsbtx"] = btx59
    files["map_tex_set_52.nsbtx"] = btx59
    # Outdoor area_build[50]: small grey rock r227_o0(501), Lost Tower(445), Spear Columns(508,512,513), Portal(579)
    files["area_build_50.bin"] = struct.pack("<7H", 6, 501, 445, 508, 512, 513, 579)
    # Interior area_build[49]: small grey rock r227_o0(501), Spear Columns(508,512,513)
    files["area_build_49.bin"] = struct.pack("<5H", 4, 501, 508, 512, 513)

    for name, data in files.items():
        for d in (OUT_DIR, QA_OUT):
            Path(d, name).write_bytes(data)
    print(f"Saved {len(files)} Sky Pillar v2 files to {OUT_DIR} & synced to Vita3K QA!")


if __name__ == "__main__":
    main()
