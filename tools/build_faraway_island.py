#!/usr/bin/env python3
"""
Compile TRUE 1:1 Pokemon Emerald -> Pokemon Platinum Faraway Island maps:
  1. Faraway Island — Entrance (G26 M056, 34x46 -> 2x2 64x64 chunks: land_data_437..440)
  2. Faraway Island — Interior (G26 M057, 29x26 -> 1x1 32x32 chunk:  land_data_444)

100% VERBATIM GAME FREAK PLATINUM ASSETS & LIGHTING:
  - Texture archive: byte-for-byte verbatim Platinum `map_tex_set[10]`
  - Cliffs: exact 12-piece verbatim Game Freak `criffp` + 4 outer-corner `criff` aprons
  - Stairs: verbatim Game Freak `newstep` 3D stone staircases + 45-deg BDHC sloped ramps
  - Pier: verbatim Canalave `blueglay` stone pier + `seaside3` seawalls + `bridge` boarding plank
  - Ocean & Rocks: verbatim animated `sea` + 3D `searock` billboards
  - Jungle: verbatim `ngrass`, `tree2_01` woodland trees + `tshadow`, `lake` + `lakep.1` ponds,
            `nhana`/`rhana` wild flowers, and Route 210 `l_grass_u`/`l_grass_m`/`l_grass_d`
            very-tall-grass (`perm = 0x0003`) for Mew's authentic hide-and-seek clearing!
  - Props: native Platinum `build_model[2]` (`kanban01` Mr. Fuji weathered sign) and
           `build_model[7]` (`f_iwa_00` field boulders) via 10-byte `area_build[50]` table.
"""
import math
import os
import shutil
import struct
import sys
from collections import deque
from pathlib import Path

TOOLS_DIR = r"K:\Platinum Vita\tools"
if TOOLS_DIR not in sys.path:
    sys.path.insert(0, TOOLS_DIR)

import build_birth_island as bbi
import build_floaroma_grotto_preview as bfg
import build_lunar_tear_cave as bltc
import build_replicant_village_native as brv
import compile_custom_map_ds as ccmd
import transplant_verity_cave_hill as tvc

EMERALD_ROM = r"c:\Users\Sophie\Desktop\Pokemon - Emerald Version (USA, Europe).gba"
SRC_ASSETS  = r"K:\Platinum Vita\local-data\platinum\assets"
OUT_DIR     = r"K:\Platinum Vita\assets\custom\maps\faraway_island"
QA_OUT      = r"K:\Platinum Vita\local-data\vitanum-fast-workers\custom_preview\pref\ux0\data\VITAnumQA\assets\custom\maps\faraway_island"

# Emerald -> Platinum 64x64 offset for Faraway Entrance (34x46)
# Splits jungle (z<32) and rocky cliffs/pier (z>=32) evenly across all four 32x32 chunks!
ENT_OX = 16
ENT_OZ = 15
# Emerald -> Platinum 32x32 offset for Faraway Interior (29x26)
INT_OX = 1
INT_OZ = 3

Y_SEA = 2.0
Y_INT = 32.0


def parse_narc(path):
    data = Path(path).read_bytes()
    btaf_sz = struct.unpack_from("<I", data, 20)[0]
    cnt = struct.unpack_from("<I", data, 24)[0]
    btnt_off = 16 + btaf_sz
    btnt_sz = struct.unpack_from("<I", data, btnt_off + 4)[0]
    gmif = btnt_off + btnt_sz + 8
    return [data[gmif + s : gmif + e] for s, e in (struct.unpack_from("<II", data, 28 + i * 8) for i in range(cnt))]


def read_emerald_map(g, n):
    rom = Path(EMERALD_ROM).read_bytes()
    def u32(o): return struct.unpack_from("<I", rom, o)[0]
    def u16(o): return struct.unpack_from("<H", rom, o)[0]
    def ptr(o): return u32(o) - 0x08000000
    mh = ptr(ptr(0x486578 + g * 4) + n * 4)
    lay = ptr(mh)
    w, h = u32(lay), u32(lay + 4)
    mp = ptr(lay + 12)
    grid = []
    for y in range(h):
        row = []
        for x in range(w):
            cell = u16(mp + (y * w + x) * 2)
            row.append((cell & 0x3FF, (cell >> 10) & 3, (cell >> 12) & 0xF))
        grid.append(row)
    return w, h, grid


def extract_verbatim_library(ld_ents):
    """Extract verbatim Game Freak Platinum 3D meshes & directional-lit materials directly from land_data."""
    cliff_tiles, outer_caps, cliff_mat, cliff_sf, cap_mat, cap_sf = bbi.extract_verbatim_pt_cliff_library(ld_ents)

    mats = {}
    up_nrm = 0x0007FC00
    want_mats = {
        "ngrass", "lgreen", "lgreenp", "sea", "criff", "criffp",
        "blueglay", "seaside3", "bridge", "newstep", "searock",
        "lake", "lakep.1", "puddle_b", "puddle", "puddlep",
        "nhana", "rhana", "tree2_01", "tshadow",
        "l_grass_u", "l_grass_m", "l_grass_d", "fenter",
    }
    for lid in (0, 1, 66, 113, 54, 43, 21, 16, 9, 4, 52, 37, 38):
        raw = ld_ents[lid]
        sh = bfg.extract_all_shell_items(raw)
        per, prop, bmd_sz, _ = struct.unpack_from("<4I", raw, 0)
        bmd = raw[16 + per + prop : 16 + per + prop + bmd_sz]
        m0 = bmd[struct.unpack_from("<I", bmd, 16)[0]:]
        mdl = m0[struct.unpack_from("<I", m0, 8 + 4 + 4 + (m0[9] + 1) * 4 + 4)[0]:]
        ps = struct.unpack_from("<i", mdl, 28)[0] / 4096.0
        for s in sh["shell_items"]:
            tn = s["tex_name"]
            if tn in want_mats and tn not in mats:
                mats[tn] = (s["mat_raw"], s["shp_flag"], s["pal_name"])
                if tn == "ngrass":
                    prims = tvc.decode_dl_exact(s["dl_raw"], ps, 0.0, 0.0)
                    for _, vs in prims:
                        for v in vs:
                            if v[5] is not None:
                                up_nrm = v[5]
                                break

    # Extract 4-quad verbatim tree2_01 (2x2 footprint normalized to x=[0..32], z=[0..32], y_base=0.0) from land_data[66]
    def get_prims(lid, target_tex):
        raw = ld_ents[lid]
        sh = bfg.extract_all_shell_items(raw)
        per, prop, bmd_sz, _ = struct.unpack_from("<4I", raw, 0)
        bmd = raw[16 + per + prop : 16 + per + prop + bmd_sz]
        m0 = bmd[struct.unpack_from("<I", bmd, 16)[0]:]
        mdl = m0[struct.unpack_from("<I", m0, 8 + 4 + 4 + (m0[9] + 1) * 4 + 4)[0]:]
        ps = struct.unpack_from("<i", mdl, 28)[0] / 4096.0
        for s in sh["shell_items"]:
            if s["tex_name"] == target_tex:
                return tvc.decode_dl_exact(s["dl_raw"], ps, 0.0, 0.0)
        return []

    t66 = get_prims(66, "tree2_01")
    # First 4 prims are one complete tree centered at x=368 (tile 22..24 => origin 352), z=16 (origin 0), base y=32
    tree2_prims = []
    for k, vs in t66[:4]:
        tree2_prims.append((k, [(v[0] - 352.0, v[1] - 32.0, v[2] - 0.0, v[3], v[4], v[5]) for v in vs]))

    # Extract 1-quad verbatim searock (2x2 footprint normalized to x=[0..32], z=[0..32], y_base=0.0) from land_data[9]
    sr9 = get_prims(9, "searock")
    k0, vs0 = sr9[0]  # x=416..448, y=8.7..31.3, z=356.7..379.3 -> tile (26,22) origin (416, 352)
    searock_prim = (k0, [(v[0] - 416.0, v[1] - 8.7, v[2] - 352.0, v[3], v[4], v[5]) for v in vs0])

    # Extract 1-tile verbatim South->North ascending newstep staircase (0..16 in X, 0..16 in Z, 0..16 in Y)
    # Build clean 4-step verbatim stone staircase using land_data[16]'s real newstep UV & material!
    ns16 = get_prims(16, "newstep")
    ns_nrm = next((v[5] for _, vs in ns16 for v in vs if v[5] is not None), up_nrm)

    return {
        "cliff_tiles": cliff_tiles,
        "outer_caps": outer_caps,
        "cliff_mat": cliff_mat, "cliff_sf": cliff_sf,
        "cap_mat": cap_mat, "cap_sf": cap_sf,
        "mats": mats,
        "up_nrm": up_nrm,
        "tree2_prims": tree2_prims,
        "searock_prim": searock_prim,
        "ns_nrm": ns_nrm,
    }


def make_flat_quad(x0, z0, x1, z1, y, nrm, u0=0, v0=0, u1=256, v1=256):
    def pst(u, v):
        return (u & 0xFFFF) | ((v & 0xFFFF) << 16)
    return (1, [
        (x0, y, z0, pst(u0, v0), None, nrm),
        (x0, y, z1, pst(u0, v1), None, nrm),
        (x1, y, z1, pst(u1, v1), None, nrm),
        (x1, y, z0, pst(u1, v0), None, nrm),
    ])


def make_uv_quad(x0, z0, x1, z1, y, nrm, uv_nw, uv_sw, uv_se, uv_ne):
    """Flat quad with explicit per-corner texel coordinates (s, t in texels -> 16*s, 16*t)."""
    def pst(u, v):
        su = int(round(u * 16.0))
        sv = int(round(v * 16.0))
        return (su & 0xFFFF) | ((sv & 0xFFFF) << 16)
    return (1, [
        (x0, y, z0, pst(*uv_nw), None, nrm),
        (x0, y, z1, pst(*uv_sw), None, nrm),
        (x1, y, z1, pst(*uv_se), None, nrm),
        (x1, y, z0, pst(*uv_ne), None, nrm),
    ])


def emit_platinum_pond_tile(g, kind, x, z, W, H, x0, z0, y_surf, nrm):
    """Emit authentic native Platinum sky-blue rounded pond (`puddle_b` + `puddlep` / `puddle`),
    with deep `puddle_b` backdrop (y_surf - 2.0) for zero Z-fighting and 4-quadrant rounding
    so even 1x1 / narrow ponds have smooth curved grassy banks with zero square corners!"""
    def is_pond(tx, tz):
        return 0 <= tx < W and 0 <= tz < H and kind[tz][tx] == "pond"

    n_out = not is_pond(x, z - 1)
    s_out = not is_pond(x, z + 1)
    w_out = not is_pond(x - 1, z)
    e_out = not is_pond(x + 1, z)

    # 1. Solid opaque bright sky-blue pond water base (`puddle_b`), safely 2.0 units below surface (zero Z-fight!)
    g["puddle_b"].append(make_flat_quad(x0, z0, x0 + 16.0, z0 + 16.0, y_surf - 2.0, nrm))

    # 2. Verbatim Platinum `puddlep` rounded banks / `puddle` tint right at y_surf
    def emit_rect(rx0, rz0, rx1, rz1, no, so, wo, eo):
        if no and wo:
            g["puddlep"].append(make_uv_quad(rx0, rz0, rx1, rz1, y_surf, nrm,
                                             (0.2, 0.2), (0.2, 15.8), (15.8, 15.8), (15.8, 0.2)))
        elif no and eo:
            g["puddlep"].append(make_uv_quad(rx0, rz0, rx1, rz1, y_surf, nrm,
                                             (15.8, 0.2), (15.8, 15.8), (0.2, 15.8), (0.2, 0.2)))
        elif so and wo:
            g["puddlep"].append(make_uv_quad(rx0, rz0, rx1, rz1, y_surf, nrm,
                                             (0.2, 15.8), (0.2, 0.2), (15.8, 0.2), (15.8, 15.8)))
        elif so and eo:
            g["puddlep"].append(make_uv_quad(rx0, rz0, rx1, rz1, y_surf, nrm,
                                             (15.8, 15.8), (15.8, 0.2), (0.2, 0.2), (0.2, 15.8)))
        elif no:
            g["puddlep"].append(make_uv_quad(rx0, rz0, rx1, rz1, y_surf, nrm,
                                             (0.0, 31.8), (0.0, 16.2), (16.0, 16.2), (16.0, 31.8)))
        elif so:
            g["puddlep"].append(make_uv_quad(rx0, rz0, rx1, rz1, y_surf, nrm,
                                             (0.0, 16.2), (0.0, 31.8), (16.0, 31.8), (16.0, 16.2)))
        elif wo:
            g["puddlep"].append(make_uv_quad(rx0, rz0, rx1, rz1, y_surf, nrm,
                                             (0.0, 31.8), (16.0, 31.8), (16.0, 16.2), (0.0, 16.2)))
        elif eo:
            g["puddlep"].append(make_uv_quad(rx0, rz0, rx1, rz1, y_surf, nrm,
                                             (0.0, 16.2), (16.0, 16.2), (16.0, 31.8), (0.0, 31.8)))
        else:
            g["puddle"].append(make_flat_quad(rx0, rz0, rx1, rz1, y_surf, nrm))

    if (n_out and s_out) or (w_out and e_out):
        # Narrow peninsula or 1x1 pond: split into 4 rounded 8x8 quadrants!
        mx, mz = x0 + 8.0, z0 + 8.0
        emit_rect(x0, z0, mx, mz, n_out, False, w_out, False)
        emit_rect(mx, z0, x0 + 16.0, mz, n_out, False, False, e_out)
        emit_rect(x0, mz, mx, z0 + 16.0, False, s_out, w_out, False)
        emit_rect(mx, mz, x0 + 16.0, z0 + 16.0, False, s_out, False, e_out)
    else:
        emit_rect(x0, z0, x0 + 16.0, z0 + 16.0, n_out, s_out, w_out, e_out)


def merge_flat_tile_quads(prims, nrm):
    """Greedy 2D rectangle merger for axis-aligned 16x16 flat tile quads (u0=0,v0=0,u1=256,v1=256).
    Preserves exact tiling UVs (u1=w*256, v1=h*256) while cutting BMD0 size by ~65-80%!"""
    by_y = {}
    keep = []
    for pr in prims:
        k, vs = pr
        if k == 1 and len(vs) == 4:
            x0, y0, z0, st0, c0, _ = vs[0]
            x1, y1, z1, st1, _, _  = vs[1]
            x2, y2, z2, st2, _, _  = vs[2]
            x3, y3, z3, st3, _, _  = vs[3]
            if (c0 is None and st0 == 0 and st2 == ((256 << 16) | 256)
                and abs(y0 - y1) < 0.01 and abs(y0 - y2) < 0.01
                and abs((x2 - x0) - 16.0) < 0.01 and abs((z2 - z0) - 16.0) < 0.01
                and abs(x0 % 16.0) < 0.01 and abs(z0 % 16.0) < 0.01):
                tx, tz = int(round(x0 / 16.0)), int(round(z0 / 16.0))
                yk = round(y0, 2)
                by_y.setdefault(yk, set()).add((tx, tz))
                continue
        keep.append(pr)

    for yk, cells in sorted(by_y.items()):
        rem = set(cells)
        while rem:
            tx, tz = min(rem, key=lambda c: (c[1], c[0]))
            w = 1
            while w < 8 and (tx + w, tz) in rem:
                w += 1
            h = 1
            while h < 8 and all((tx + dx, tz + h) in rem for dx in range(w)):
                h += 1
            for dz in range(h):
                for dx in range(w):
                    rem.remove((tx + dx, tz + dz))
            keep.append(make_flat_quad(
                tx * 16.0, tz * 16.0, (tx + w) * 16.0, (tz + h) * 16.0,
                yk, nrm, 0, 0, w * 256, h * 256
            ))
    return keep


def make_north_stair_prims(x0, z0, y_lo, nrm):
    """Build a crisp 4-step stone staircase climbing South->North from y_lo (z=z0+16) to y_lo+16 (z=z0)
    using verbatim Platinum `newstep` texture & lighting."""
    def pst(u, v): return (u & 0xFFFF) | ((v & 0xFFFF) << 16)
    prims = []
    steps = 4
    dz = 16.0 / steps
    dy = 16.0 / steps
    for s in range(steps):
        # Step s: s=0 at south (z0+16 -> z0+12, rising y_lo -> y_lo+4) ... s=3 at north (z0+4 -> z0, y_lo+12 -> y_lo+16)
        zb = z0 + 16.0 - s * dz
        zt = zb - dz
        yb = y_lo + s * dy
        yt = yb + dy
        # Front riser (vertical face facing south)
        prims.append((1, [
            (x0,      yt, zb, pst(0,   128), None, nrm),
            (x0,      yb, zb, pst(0,   256), None, nrm),
            (x0+16.0, yb, zb, pst(256, 256), None, nrm),
            (x0+16.0, yt, zb, pst(256, 128), None, nrm),
        ]))
        # Top tread (flat face facing up)
        prims.append((1, [
            (x0,      yt, zt, pst(0,   0),   None, nrm),
            (x0,      yt, zb, pst(0,   128), None, nrm),
            (x0+16.0, yt, zb, pst(256, 128), None, nrm),
            (x0+16.0, yt, zt, pst(256, 0),   None, nrm),
        ]))
    return prims


def make_seaside_pier_walls(x0, z0, x1, z1, y_top, y_bot, nrm, sides):
    """Add verbatim `seaside3` stone seawall skirt & beveled coping around pier edges."""
    def pst(u, v): return (u & 0xFFFF) | ((v & 0xFFFF) << 16)
    prims = []
    if "S" in sides:
        prims.append((1, [
            (x0, y_top, z1, pst(0,   0),   None, nrm),
            (x0, y_bot, z1, pst(0,   256), None, nrm),
            (x1, y_bot, z1, pst(256, 256), None, nrm),
            (x1, y_top, z1, pst(256, 0),   None, nrm),
        ]))
        prims.append(make_flat_quad(x0, z1 - 2.5, x1, z1, y_top + 0.4, nrm, 0, 0, 256, 64))
    if "N" in sides:
        prims.append((1, [
            (x1, y_top, z0, pst(0,   0),   None, nrm),
            (x1, y_bot, z0, pst(0,   256), None, nrm),
            (x0, y_bot, z0, pst(256, 256), None, nrm),
            (x0, y_top, z0, pst(256, 0),   None, nrm),
        ]))
        prims.append(make_flat_quad(x0, z0, x1, z0 + 2.5, y_top + 0.4, nrm, 0, 0, 256, 64))
    if "W" in sides:
        prims.append((1, [
            (x0, y_top, z0, pst(0,   0),   None, nrm),
            (x0, y_bot, z0, pst(0,   256), None, nrm),
            (x0, y_bot, z1, pst(256, 256), None, nrm),
            (x0, y_top, z1, pst(256, 0),   None, nrm),
        ]))
        prims.append(make_flat_quad(x0, z0, x0 + 2.5, z1, y_top + 0.4, nrm, 0, 0, 64, 256))
    if "E" in sides:
        prims.append((1, [
            (x1, y_top, z1, pst(0,   0),   None, nrm),
            (x1, y_bot, z1, pst(0,   256), None, nrm),
            (x1, y_bot, z0, pst(256, 256), None, nrm),
            (x1, y_top, z0, pst(256, 0),   None, nrm),
        ]))
        prims.append(make_flat_quad(x1 - 2.5, z0, x1, z1, y_top + 0.4, nrm, 0, 0, 64, 256))
    return prims


def build_multi_plate_bdhc(plates_spec):
    """Build a valid Platinum BDHC binary from a list of plates:
    Each plate is (x0, z0, x1, z1, (nx, ny, nz), c) in local chunk coords [-256..+256].
    Coordinates satisfy: nx*x + ny*y + nz*z + c = 0.
    Uses clean horizontal Z-strips so every query point matches its exact elevation plate!"""
    def fx(v): return int(round(v * 4096.0))
    pts, pt_map = [], {}
    nrms, nrm_map = [], {}
    csts, cst_map = [], {}

    def get_pt(x, z):
        k = (fx(x), fx(z))
        if k not in pt_map:
            pt_map[k] = len(pts); pts.append(k)
        return pt_map[k]

    def get_nrm(n):
        k = (fx(n[0]), fx(n[1]), fx(n[2]))
        if k not in nrm_map:
            nrm_map[k] = len(nrms); nrms.append(k)
        return nrm_map[k]

    def get_cst(c):
        k = fx(c)
        if k not in cst_map:
            cst_map[k] = len(csts); csts.append(k)
        return cst_map[k]

    plates = []
    for x0, z0, x1, z1, nrm, c in plates_spec:
        p0 = get_pt(x0, z0)
        p1 = get_pt(x1, z1)
        ni = get_nrm(nrm)
        ci = get_cst(c)
        plates.append((p0, p1, ni, ci))

    # Build Z-sorted strips from all unique z1 boundaries
    z_bounds = sorted(set(z1 for _, _, _, z1, _, _ in plates_spec))
    strips = []
    access_list = []
    z_prev = -256.0
    for zb in z_bounds:
        start = len(access_list)
        for pi, (x0, z0, x1, z1, _, _) in enumerate(plates_spec):
            if z0 < zb and z1 > z_prev:
                access_list.append(pi)
        cnt = len(access_list) - start
        if cnt > 0:
            strips.append((zb, cnt, start))
        z_prev = zb

    out = bytearray()
    out += b"BDHC"
    out += struct.pack("<6H", len(pts), len(nrms), len(csts), len(plates), len(strips), len(access_list))
    for px, pz in pts:
        out += struct.pack("<2i", px, pz)
    for nx, ny, nz in nrms:
        out += struct.pack("<3i", nx, ny, nz)
    for c in csts:
        out += struct.pack("<i", c)
    for p0, p1, ni, ci in plates:
        out += struct.pack("<4H", p0, p1, ni, ci)
    for sc, cnt, st in strips:
        out += struct.pack("<iHH", fx(sc), cnt, st)
    for a in access_list:
        out += struct.pack("<H", a)
    return bytes(out)


def build_bdhc_from_tile_grid(elev_grid, stair_tiles):
    """Build exact multi-plate BDHC for a 32x32 chunk.
    elev_grid[z][x] = float Y height of tile (x,z) in 0..31.
    stair_tiles: dict {(x,z): (y_south, y_north)} for South->North ascending ramps!"""
    plates = []
    s2 = math.sqrt(0.5)  # 0.70710678

    for z in range(32):
        x = 0
        while x < 32:
            if (x, z) in stair_tiles:
                y_s, y_n = stair_tiles[(x, z)]
                # South->North ramp: at z_local = (z+1)*16-256 (south) -> y = y_s; at z_local = z*16-256 (north) -> y = y_n
                # Plane: y = y_n - (z_loc - z0)  =>  y + z_loc - (y_n + z0) = 0  =>  s2*y + s2*z_loc - s2*(y_n + z0) = 0
                x0 = x * 16.0 - 256.0
                z0 = z * 16.0 - 256.0
                c = -s2 * (y_n + z0)
                plates.append((x0, z0, x0 + 16.0, z0 + 16.0, (0.0, s2, s2), c))
                x += 1
            else:
                y = elev_grid[z][x]
                x_end = x + 1
                while x_end < 32 and (x_end, z) not in stair_tiles and abs(elev_grid[z][x_end] - y) < 0.01:
                    x_end += 1
                x0 = x * 16.0 - 256.0
                x1 = x_end * 16.0 - 256.0
                z0 = z * 16.0 - 256.0
                z1 = (z + 1) * 16.0 - 256.0
                plates.append((x0, z0, x1, z1, (0.0, 1.0, 0.0), -y))
                x = x_end

    # Merge vertically identical flat plates to keep BDHC super compact!
    merged = []
    by_key = {}
    for pl in plates:
        x0, z0, x1, z1, nrm, c = pl
        if abs(nrm[1] - 1.0) < 0.001:
            k = (x0, x1, c)
            if k in by_key and abs(by_key[k][3] - z0) < 0.01:
                idx = by_key[k][4]
                prev = merged[idx]
                merged[idx] = (x0, prev[1], x1, z1, nrm, c)
                by_key[k] = (x0, prev[1], x1, z1, idx)
                continue
            by_key[k] = (x0, z0, x1, z1, len(merged))
        merged.append(pl)

    return build_multi_plate_bdhc(merged)


def pack_prop_entry(model_id, x_local, y_local, z_local, scale=1.0):
    """Pack a 48-byte Platinum land_data prop placement entry (coordinates relative to chunk center 256, 256)."""
    def fx(v): return int(round(v * 4096.0))
    return struct.pack(
        "<I11i",
        model_id,
        fx(x_local - 256.0), fx(y_local), fx(z_local - 256.0),
        0, 0, 0,
        fx(scale), fx(scale), fx(scale),
        0, 0,
    )


def pack_land_data_chunk(perms, props_bytes, groups_prims, lib, bdhc_bytes, tex_meta, tex_to_pal, mdl_name="faraway_chunk"):
    """Compile a complete Platinum 32x32 land_data chunk using verbatim Game Freak materials & compact GX display lists."""
    per_bytes = struct.pack("<1024H", *perms)
    draw_order = [
        ("sea",       "sea",       "sea"),
        ("puddle_b",  "puddle_b",  "puddle_b"),
        ("criff",     "criff",     "criff"),
        ("criffp",    "criffp",    "criffp"),
        ("blueglay",  "blueglay",  "blueglay"),
        ("seaside3",  "seaside3",  "seaside3"),
        ("bridge",    "bridge",    "bridge"),
        ("newstep",   "newstep",   "newstep"),
        ("ngrass",    "ngrass",    "ngrass"),
        ("fenter",    "fenter",    "fenter"),
        ("rhana",     "rhana",     "rhana"),
        ("l_grass_u", "l_grass_u", "l_grass_u"),
        ("l_grass_m", "l_grass_m", "l_grass_m"),
        ("l_grass_d", "l_grass_d", "l_grass_d"),
        ("puddle",    "puddle",    "puddle"),
        ("puddlep",   "puddlep",   "puddlep"),
        ("lake",      "lake",      "lake"),
        ("lakep.1",   "lakep.1",   "lakep.1"),
        ("nhana",     "nhana",     "nhana"),
        ("tshadow",   "tshadow",   "tshadow"),
        ("searock",   "searock",   "searock"),
        ("tree2_01",  "tree2_01",  "tree2_01"),
    ]
    # Keep l_grass_u and l_grass_d unmerged (eliminates T-junction seams next to ngrass) while keeping BMD0 < 60KB!
    MERGEABLE = {"ngrass", "criff", "blueglay", "lake", "puddle_b", "puddle", "l_grass_m", "fenter"}
    shell_items = []
    for key, tex_name, mat_key in draw_order:
        prs = groups_prims.get(key)
        if not prs:
            continue
        if key in MERGEABLE:
            prs = merge_flat_tile_quads(prs, lib["up_nrm"])
        if mat_key == "criffp":
            mat_raw, sf, pal_name = lib["cliff_mat"], lib["cliff_sf"], "criff"
        elif mat_key == "criff":
            mat_raw, sf, pal_name = lib["cap_mat"], lib["cap_sf"], "criff"
        else:
            mat_raw, sf, pal_name = lib["mats"][mat_key]
        dl = bbi.encode_prims_dl_compact(prs, 1.0 / 64.0)
        shell_items.append({
            "mat_name": f"fi_{key}",
            "tex_name": tex_name,
            "pal_name": pal_name,
            "mat_raw": mat_raw,
            "shp_flag": sf,
            "dl_raw": dl,
        })

    bmd_bytes = bltc.build_spliced_cave_bmd0(shell_items, [], tex_meta, tex_to_pal, model_name=mdl_name)
    hdr = struct.pack("<4I", len(per_bytes), len(props_bytes), len(bmd_bytes), len(bdhc_bytes))
    return hdr + per_bytes + props_bytes + bmd_bytes + bdhc_bytes


def emit_cliff_walls_from_corners(CH, W, H, lib, groups_by_chunk, stair_set):
    """Emit 100% watertight verbatim Game Freak 12-piece `criffp` rocky cliff walls + 4 outer-corner
    `criff` aprons from a 1-Lipschitz corner heightfield CH[H+1][W+1] (zero gaps, zero saddles!).
    Merges contiguous straight N/S/E/W cliff walls within each 32x32 chunk for compact BMD0!"""
    cliff_tiles = lib["cliff_tiles"]
    outer_caps = lib["outer_caps"]

    def scale_st_s(st_raw, ds_texels):
        s = st_raw & 0xFFFF
        if s >= 0x8000: s -= 0x10000
        t = (st_raw >> 16) & 0xFFFF
        s_new = max(-32768, min(32767, int(round(s + ds_texels * 16.0))))
        return (s_new & 0xFFFF) | (t << 16)

    visited = [[False] * W for _ in range(H)]
    for (sx, sz) in stair_set:
        visited[sz][sx] = True

    for z in range(H):
        cz = z // 32
        lz = z % 32
        for x in range(W):
            if visited[z][x]:
                continue
            cs = (CH[z][x], CH[z][x + 1], CH[z + 1][x], CH[z + 1][x + 1])
            lo, hi = min(cs), max(cs)
            if hi == lo:
                continue
            assert hi - lo == 1, f"Non-unit corner slope at ({x},{z}): {cs}"
            pat = tuple(c - lo for c in cs)
            assert pat in cliff_tiles, f"Unexpected saddle at ({x},{z}): {pat}"

            cx = x // 32
            lx = x % 32
            g = groups_by_chunk[(cx, cz)]
            wx, wz, y_base = lx * 16.0, lz * 16.0, float(lo * 16)

            if pat in ((1, 1, 0, 0), (0, 0, 1, 1)):
                run = 0
                while (x + run) // 32 == cx and (x + run) < W and not visited[z][x + run]:
                    cs2 = (CH[z][x + run], CH[z][x + run + 1], CH[z + 1][x + run], CH[z + 1][x + run + 1])
                    if min(cs2) == lo and max(cs2) == hi and tuple(c - lo for c in cs2) == pat:
                        visited[z][x + run] = True
                        run += 1
                    else:
                        break
                for k, vs in cliff_tiles[pat]:
                    s0 = [((v[3] & 0xFFFF) - (0x10000 if (v[3] & 0xFFFF) >= 0x8000 else 0)) / 16.0 for v in vs if v[0] < 8.0]
                    s1 = [((v[3] & 0xFFFF) - (0x10000 if (v[3] & 0xFFFF) >= 0x8000 else 0)) / 16.0 for v in vs if v[0] >= 8.0]
                    ds_t = (s1[0] - s0[0]) if (s0 and s1) else 16.0
                    nvs = []
                    for (vx, vy, vz, uv, col, nrm) in vs:
                        nvx = wx + vx + ((run - 1) * 16.0 if vx >= 8.0 else 0.0)
                        nuv = scale_st_s(uv, (run - 1) * ds_t) if vx >= 8.0 else uv
                        nvs.append((nvx, vy + y_base, vz + wz, nuv, col, nrm))
                    g["criffp"].append((k, nvs))
            elif pat in ((1, 0, 1, 0), (0, 1, 0, 1)):
                run = 0
                while (z + run) // 32 == cz and (z + run) < H and not visited[z + run][x]:
                    cs2 = (CH[z + run][x], CH[z + run][x + 1], CH[z + run + 1][x], CH[z + run + 1][x + 1])
                    if min(cs2) == lo and max(cs2) == hi and tuple(c - lo for c in cs2) == pat:
                        visited[z + run][x] = True
                        run += 1
                    else:
                        break
                for k, vs in cliff_tiles[pat]:
                    s0 = [((v[3] & 0xFFFF) - (0x10000 if (v[3] & 0xFFFF) >= 0x8000 else 0)) / 16.0 for v in vs if v[2] < 8.0]
                    s1 = [((v[3] & 0xFFFF) - (0x10000 if (v[3] & 0xFFFF) >= 0x8000 else 0)) / 16.0 for v in vs if v[2] >= 8.0]
                    ds_t = (s1[0] - s0[0]) if (s0 and s1) else 16.0
                    nvs = []
                    for (vx, vy, vz, uv, col, nrm) in vs:
                        nvz = wz + vz + ((run - 1) * 16.0 if vz >= 8.0 else 0.0)
                        nuv = scale_st_s(uv, (run - 1) * ds_t) if vz >= 8.0 else uv
                        nvs.append((vx + wx, vy + y_base, nvz, nuv, col, nrm))
                    g["criffp"].append((k, nvs))
            else:
                visited[z][x] = True
                for k, vs in cliff_tiles[pat]:
                    g["criffp"].append((k, [(vx + wx, vy + y_base, vz + wz, uv, col, nrm) for (vx, vy, vz, uv, col, nrm) in vs]))
                if pat in outer_caps and lo > 0:
                    for k, vs in outer_caps[pat]:
                        g["criff"].append((k, [(vx + wx, vy + y_base, vz + wz, uv, col, nrm) for (vx, vy, vz, uv, col, nrm) in vs]))


def build_entrance(ld_ents, lib, tex_meta, tex_to_pal):
    """Build 1:1 Faraway Island Entrance (34x46 Emerald -> 64x64 Platinum 2x2 chunks)."""
    ew, eh, egrid = read_emerald_map(26, 56)
    assert (ew, eh) == (34, 46)

    SEA   = {368, 369, 384, 393, 400, 402, 408, 410, 671}
    ROCK  = {336, 337, 344, 345, 346, 347, 370}
    PIER  = {85, 86, 93, 94, 95, 645, 851, 852, 853, 854, 855, 859, 860, 861}
    PIER_TOP = {85, 86, 93, 94, 95, 645, 851, 852, 853, 854, 855}
    STAIR = {175, 207}
    WALL  = {115, 116, 117, 123, 124, 125, 137, 169}
    POND  = {200, 201, 202, 209, 210, 216, 217, 218}
    TREE  = {22, 198, 775}
    GRASS = {1, 2, 4, 14, 783, 791}

    W, H = 64, 64
    # Classify every tile in 64x64 world space
    kind = [["sea"] * W for _ in range(H)]
    ecoll = [[1] * W for _ in range(H)]
    emid = [[368] * W for _ in range(H)]

    for ey in range(eh):
        for ex in range(ew):
            x, z = ex + ENT_OX, ey + ENT_OZ
            m, coll, elev = egrid[ey][ex]
            emid[z][x] = m
            ecoll[z][x] = coll
            if m in SEA:          kind[z][x] = "sea"
            elif m in ROCK:       kind[z][x] = "searock"
            elif m in PIER_TOP:   kind[z][x] = "pier"
            elif m in PIER:       kind[z][x] = "sea"  # pier water-shadow row (y=40)
            elif m in STAIR:      kind[z][x] = "stair"
            elif m == 113:        kind[z][x] = "rock_ground"
            elif m in WALL:       kind[z][x] = "cliff_wall"
            elif m in POND:       kind[z][x] = "pond"
            elif m == 4:          kind[z][x] = "flower"
            elif m in TREE:       kind[z][x] = "tree"
            elif m == 225:        kind[z][x] = "boulder"
            elif m == 856:        kind[z][x] = "sign"
            elif m in (783, 791): kind[z][x] = "door"
            else:                 kind[z][x] = "grass"

    # TRUE 1:1 5-tier Emerald elevation topology (BFS-verified against BPEE map 26.56):
    #   tier 0: ocean & sea rocks (Y = 2.0)
    #   tier 1: stone pier (Comp 11) + West Coast & Mr. Fuji sign (Comp 10, below West stairs (3,23)) (Y = 16.0)
    #   tier 2: main lower rocky maze (Comp 9, above Pier stairs (15..16,34) & West stairs (3,23)) (Y = 32.0)
    #   tier 3: middle canyon (Comp 8, above East stairs (17,21), winds around to Middle stairs (11,28)) (Y = 48.0)
    #   tier 4: upper rocky ledge (Comp 7, above Middle stairs (11,28), leads to Jungle stairs (9,17)) (Y = 64.0)
    #   tier 5: upper jungle plateau (Comp 3, above Jungle stairs (9,17)) (Y = 80.0)
    tier = [[0] * W for _ in range(H)]
    for z in range(H):
        for x in range(W):
            if kind[z][x] == "pier":
                tier[z][x] = 1

    def flood_tier(seed_ex, seed_ey, tval, allow_kinds):
        sx, sz = seed_ex + ENT_OX, seed_ey + ENT_OZ
        q = deque([(sx, sz)])
        tier[sz][sx] = tval
        while q:
            cx, cz = q.popleft()
            for dx, dz in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                nx, nz = cx + dx, cz + dz
                if 0 <= nx < W and 0 <= nz < H and tier[nz][nx] == 0 and kind[nz][nx] in allow_kinds:
                    tier[nz][nx] = tval
                    q.append((nx, nz))

    ROCK_SURFACE = {"rock_ground", "sign", "boulder"}
    JUNGLE_SURFACE = {"grass", "flower", "tree", "pond", "door"}

    flood_tier(12, 12, 5, JUNGLE_SURFACE)
    flood_tier(32, 33, 2, JUNGLE_SURFACE)
    for ey in range(eh):
        for ex in range(ew):
            x, z = ex + ENT_OX, ey + ENT_OZ
            if kind[z][x] in JUNGLE_SURFACE and tier[z][x] == 0:
                tier[z][x] = 5 if ey < 25 else 2

    # Extend 4 rows north of jungle (z = ENT_OZ-4..ENT_OZ-1) with dense trees so camera never sees north cutoff
    for z in range(max(0, ENT_OZ - 4), ENT_OZ):
        for x in range(ENT_OX + 5, ENT_OX + 29):
            kind[z][x] = "tree"
            tier[z][x] = 5
            ecoll[z][x] = 1

    # Flood all 4 walkable rocky elevation components cleanly!
    flood_tier(3,  32, 1, ROCK_SURFACE)  # Comp 10: West coast & Mr. Fuji sign = Tier 1
    flood_tier(15, 33, 2, ROCK_SURFACE)  # Comp 9:  Lower rocky maze = Tier 2
    flood_tier(17, 20, 3, ROCK_SURFACE)  # Comp 8:  Middle canyon = Tier 3
    flood_tier(11, 27, 4, ROCK_SURFACE)  # Comp 7:  Upper ledge = Tier 4

    # Overhanging southern jungle trees at ey>=17 sit cleanly on Tier 4 cliff shelf
    for ey in range(17, 25):
        for ex in range(ew):
            x, z = ex + ENT_OX, ey + ENT_OZ
            if kind[z][x] == "tree" and tier[z][x] == 5:
                tier[z][x] = 4

    # Unwalkable rocky ridge caps & boulders: set safely so 1-Lipschitz corner relaxation never lifts walkable paths!
    walk_tiles = [
        (x, z, tier[z][x])
        for z in range(H) for x in range(W)
        if tier[z][x] > 0 and kind[z][x] in ("rock_ground", "sign", "pier", "grass", "flower", "door")
    ]
    for z in range(H):
        for x in range(W):
            if kind[z][x] in ROCK_SURFACE and tier[z][x] == 0:
                cap = 5 if ((z - ENT_OZ) <= 16 or (x - ENT_OX) <= 12) else 4
                for wx, wz, wt in walk_tiles:
                    d = max(abs(x - wx), abs(z - wz))
                    if d <= 4:
                        cap = min(cap, wt + max(0, d - 1))
                tier[z][x] = max(1, cap)

    # Exact 6 staircases matching all 5 tiers 1:1
    stair_upper = {
        (15 + ENT_OX, 34 + ENT_OZ): 2,  # pier (1) -> lower maze (2)
        (16 + ENT_OX, 34 + ENT_OZ): 2,  # pier (1) -> lower maze (2)
        (3  + ENT_OX, 23 + ENT_OZ): 2,  # west coast/sign (1) -> lower maze (2)
        (17 + ENT_OX, 21 + ENT_OZ): 3,  # lower maze (2) -> middle canyon (3)
        (11 + ENT_OX, 28 + ENT_OZ): 4,  # middle canyon (3) -> upper ledge (4)
        (9  + ENT_OX, 17 + ENT_OZ): 5,  # upper ledge (4) -> upper jungle (5)
    }

    # Build 100% watertight 1-Lipschitz corner heightfield CH[H+1][W+1] (0 non-unit, 0 saddles, 0 water holes!)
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

    # Prepare 4 chunks (2x2)
    groups = {(cx, cz): {k: [] for k in (
        "sea", "puddle_b", "puddle", "puddlep", "lake", "lakep.1", "criff", "criffp", "blueglay", "seaside3", "bridge",
        "newstep", "ngrass", "fenter", "nhana", "rhana", "l_grass_u", "l_grass_m",
        "l_grass_d", "tshadow", "searock", "tree2_01",
    )} for cx in (0, 1) for cz in (0, 1)}
    perms = {(cx, cz): [0x8000] * 1024 for cx in (0, 1) for cz in (0, 1)}
    elev_f = {(cx, cz): [[Y_SEA] * 32 for _ in range(32)] for cx in (0, 1) for cz in (0, 1)}
    chunk_stairs = {(cx, cz): {} for cx in (0, 1) for cz in (0, 1)}
    chunk_props = {(cx, cz): bytearray() for cx in (0, 1) for cz in (0, 1)}

    nrm = lib["up_nrm"]

    # 1. Base ocean plane across ALL 4 chunks at Y_SEA = 2.0 (compact 8x8 tiled quads)
    for cx in (0, 1):
        for cz in (0, 1):
            g = groups[(cx, cz)]
            for tz in range(0, 32, 8):
                for tx in range(0, 32, 8):
                    g["sea"].append(make_flat_quad(tx * 16.0, tz * 16.0, (tx + 8) * 16.0, (tz + 8) * 16.0, Y_SEA, nrm, 0, 0, 2048, 2048))

    # 2. Emit 100% watertight verbatim 12-piece Game Freak criffp cliff walls + outer aprons from CH!
    emit_cliff_walls_from_corners(CH, W, H, lib, groups, stair_upper)

    # 3. Emit ground surfaces, ponds, flowers, pier, stairs, trees, sea rocks, and props!
    placed_searock = set()
    placed_tree = set()

    for z in range(H):
        for x in range(W):
            cx, cz = x // 32, z // 32
            lx, lz = x % 32, z % 32
            x0, z0 = lx * 16.0, lz * 16.0
            g = groups[(cx, cz)]
            k = kind[z][x]
            cs = (CH[z][x], CH[z][x + 1], CH[z + 1][x], CH[z + 1][x + 1])
            lo, hi = min(cs), max(cs)
            is_flat = (lo == hi)
            y_surf = lo * 16.0 if lo > 0 else Y_SEA

            # Staircases
            if (x, z) in stair_upper:
                ut = stair_upper[(x, z)]
                y_lo = (ut - 1) * 16.0
                g["newstep"].extend(make_north_stair_prims(x0, z0, y_lo, lib["ns_nrm"]))
                g["criff"].append(make_flat_quad(x0, z0, x0 + 16.0, z0 + 16.0, y_lo, nrm))
                perms[(cx, cz)][lz * 32 + lx] = 0x0000
                elev_f[(cx, cz)][lz][lx] = y_lo + 8.0
                chunk_stairs[(cx, cz)][(lx, lz)] = (y_lo, y_lo + 16.0)
                continue

            # Any sloped cliff tile already received its watertight 3D criffp mesh above!
            if not is_flat:
                perms[(cx, cz)][lz * 32 + lx] = 0x8000
                elev_f[(cx, cz)][lz][lx] = (lo + hi) * 8.0
                continue

            if k == "sea":
                if lo >= 1:
                    g["criff"].append(make_flat_quad(x0, z0, x0 + 16.0, z0 + 16.0, y_surf, nrm))
                perms[(cx, cz)][lz * 32 + lx] = 0x8000
                elev_f[(cx, cz)][lz][lx] = y_surf
                continue

            if k == "searock":
                perms[(cx, cz)][lz * 32 + lx] = 0x8000
                elev_f[(cx, cz)][lz][lx] = Y_SEA
                if (x, z) not in placed_searock:
                    if x + 1 < W and z + 1 < H and kind[z][x + 1] == "searock" and kind[z + 1][x] == "searock":
                        for dx in (0, 1):
                            for dz in (0, 1):
                                placed_searock.add((x + dx, z + dz))
                        sk, svs = lib["searock_prim"]
                        g["searock"].append((sk, [(vx + x0, vy + Y_SEA, vz + z0, uv, col, sn) for (vx, vy, vz, uv, col, sn) in svs]))
                continue

            if k == "pier":
                ex, ey = x - ENT_OX, z - ENT_OZ
                if ey == 39 and ex in (13, 14):
                    g["bridge"].append(make_flat_quad(x0, z0, x0 + 16.0, z0 + 16.0, 16.0, nrm))
                else:
                    g["blueglay"].append(make_flat_quad(x0, z0, x0 + 16.0, z0 + 16.0, 16.0, nrm))
                sides = ""
                if z + 1 < H and kind[z + 1][x] != "pier": sides += "S"
                if z - 1 >= 0 and kind[z - 1][x] not in ("pier", "stair", "cliff_wall"): sides += "N"
                if x - 1 >= 0 and kind[z][x - 1] != "pier": sides += "W"
                if x + 1 < W and kind[z][x + 1] != "pier": sides += "E"
                if sides:
                    g["seaside3"].extend(make_seaside_pier_walls(x0, z0, x0 + 16.0, z0 + 16.0, 16.0, Y_SEA, nrm, sides))
                # Entire flat stone pier deck is walkable; surrounding ocean (0x8000) forms the visual & physical edge!
                perms[(cx, cz)][lz * 32 + lx] = 0x0000
                elev_f[(cx, cz)][lz][lx] = 16.0
                continue

            if k == "cliff_wall":
                if lo >= 1:
                    g["criff"].append(make_flat_quad(x0, z0, x0 + 16.0, z0 + 16.0, y_surf, nrm))
                    # Never leave a flat featureless criff tile as an invisible 0x8000 wall:
                    # If adjacent to a walkable tile at the exact same height (and not bridging two tiers), make walkable!
                    # If bridging different heights/ridges, place a visible native boulder prop so it's never invisible!
                    adj_walk_tiers = set()
                    for dx, dz in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                        nx, nz = x + dx, z + dz
                        if 0 <= nx < W and 0 <= nz < H and ecoll[nz][nx] == 0 and kind[nz][nx] not in ("sea", "cliff_wall"):
                            ncs = (CH[nz][nx], CH[nz][nx + 1], CH[nz + 1][nx], CH[nz + 1][nx + 1])
                            if min(ncs) == max(ncs):
                                adj_walk_tiers.add(min(ncs))
                    if adj_walk_tiers == {lo}:
                        perms[(cx, cz)][lz * 32 + lx] = 0x0000
                    elif adj_walk_tiers:
                        chunk_props[(cx, cz)] += pack_prop_entry(7, x0 + 8.0, y_surf, z0 + 8.0, 0.72)
                        perms[(cx, cz)][lz * 32 + lx] = 0x8000
                    else:
                        perms[(cx, cz)][lz * 32 + lx] = 0x8000
                else:
                    perms[(cx, cz)][lz * 32 + lx] = 0x8000
                elev_f[(cx, cz)][lz][lx] = y_surf
                continue

            if k in ("rock_ground", "boulder", "sign"):
                g["criff"].append(make_flat_quad(x0, z0, x0 + 16.0, z0 + 16.0, y_surf, nrm))
                perms[(cx, cz)][lz * 32 + lx] = 0x8000 if (k in ("boulder", "sign") or ecoll[z][x]) else 0x0000
                elev_f[(cx, cz)][lz][lx] = y_surf
                if k == "boulder":
                    chunk_props[(cx, cz)] += pack_prop_entry(7, x0 + 8.0, y_surf, z0 + 8.0, 0.75)
                elif k == "sign":
                    chunk_props[(cx, cz)] += pack_prop_entry(41, x0 + 8.0, y_surf, z0 + 8.0, 1.0)
                continue

            if k == "pond":
                emit_platinum_pond_tile(g, kind, x, z, W, H, x0, z0, y_surf, nrm)
                perms[(cx, cz)][lz * 32 + lx] = 0x0016  # TILE_BEHAVIOR_PUDDLE (walkable shallow puddle with splash!)
                elev_f[(cx, cz)][lz][lx] = y_surf
                continue

            if k in ("grass", "flower", "door", "tree"):
                if k == "flower":
                    if ((x + z) & 1) == 0:
                        g["rhana"].append(make_flat_quad(x0, z0, x0 + 16.0, z0 + 16.0, y_surf, nrm))
                    else:
                        g["ngrass"].append(make_flat_quad(x0, z0, x0 + 16.0, z0 + 16.0, y_surf, nrm))
                        g["nhana"].append(make_flat_quad(x0, z0, x0 + 16.0, z0 + 16.0, y_surf + 0.5, nrm))
                elif k == "door":
                    # Shaded jungle pathway leading into Faraway Island Interior (opaque, no ngrass under!)
                    g["fenter"].append(make_flat_quad(x0, z0, x0 + 16.0, z0 + 16.0, y_surf, nrm))
                else:
                    g["ngrass"].append(make_flat_quad(x0, z0, x0 + 16.0, z0 + 16.0, y_surf, nrm))
                if k == "tree":
                    # Place verbatim lush woodland tree2_01 cleanly without overlapping non-tree tiles!
                    # Prefer 2x2 canopy on even-aligned 2x2 tree blocks; single-tile scaled 0.62x canopy on narrow 1-tile tree dividers!
                    if (x, z) not in placed_tree:
                        can_2x2 = (
                            x + 1 < W and z + 1 < H
                            and (x % 32) < 31 and (z % 32) < 31
                            and kind[z][x + 1] == "tree" and kind[z + 1][x] == "tree" and kind[z + 1][x + 1] == "tree"
                            and (x + 1, z) not in placed_tree and (x, z + 1) not in placed_tree and (x + 1, z + 1) not in placed_tree
                        )
                        if can_2x2:
                            for dx in (0, 1):
                                for dz in (0, 1):
                                    placed_tree.add((x + dx, z + dz))
                            for tk, tvs in lib["tree2_prims"]:
                                g["tree2_01"].append((tk, [(vx + x0, vy + y_surf, vz + z0, uv, col, tn) for (vx, vy, vz, uv, col, tn) in tvs]))
                        else:
                            placed_tree.add((x, z))
                            sc = 0.62
                            for tk, tvs in lib["tree2_prims"]:
                                g["tree2_01"].append((tk, [((vx - 16.0) * sc + x0 + 8.0, vy * 0.78 + y_surf, (vz - 16.0) * sc + z0 + 8.0, uv, col, tn) for (vx, vy, vz, uv, col, tn) in tvs]))
                perms[(cx, cz)][lz * 32 + lx] = 0x8000 if (k == "tree") else 0x0000
                elev_f[(cx, cz)][lz][lx] = y_surf

    # Post-pass: eliminate ANY invisible wall where a flat featureless `criff` tile (rock_ground/cliff_wall)
    # sits at the EXACT same elevation `lo` as an adjacent reachable tile with no visual obstacle!
    # Because elevation `lo` must match strictly, this NEVER crosses a cliff or skips a tier/staircase!
    while True:
        q_w = deque([(12 + ENT_OX, 37 + ENT_OZ)])  # Pier spawn Pt(28, 52)
        vis_w = {(12 + ENT_OX, 37 + ENT_OZ)}
        while q_w:
            wx, wz = q_w.popleft()
            for dx, dz in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                nx, nz = wx + dx, wz + dz
                if 0 <= nx < W and 0 <= nz < H and (nx, nz) not in vis_w:
                    if perms[(nx // 32, nz // 32)][(nz % 32) * 32 + (nx % 32)] != 0x8000:
                        vis_w.add((nx, nz))
                        q_w.append((nx, nz))
        unlocked = 0
        for (wx, wz) in vis_w:
            wcs = (CH[wz][wx], CH[wz][wx + 1], CH[wz + 1][wx], CH[wz + 1][wx + 1])
            if min(wcs) != max(wcs):
                continue
            wlo = min(wcs)
            for dx, dz in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                nx, nz = wx + dx, wz + dz
                if 0 <= nx < W and 0 <= nz < H and perms[(nx // 32, nz // 32)][(nz % 32) * 32 + (nx % 32)] == 0x8000:
                    if kind[nz][nx] in ("rock_ground", "cliff_wall"):
                        ncs = (CH[nz][nx], CH[nz][nx + 1], CH[nz + 1][nx], CH[nz + 1][nx + 1])
                        if min(ncs) == max(ncs) == wlo and wlo >= 1:
                            perms[(nx // 32, nz // 32)][(nz % 32) * 32 + (nx % 32)] = 0x0000
                            unlocked += 1
        if unlocked == 0:
            break

    # Pack all 4 chunks: (0,0)=437, (1,0)=438, (0,1)=439, (1,1)=440
    chunk_map = {(0, 0): 437, (1, 0): 438, (0, 1): 439, (1, 1): 440}
    out_files = {}
    for (cx, cz), lid in chunk_map.items():
        bdhc = build_bdhc_from_tile_grid(elev_f[(cx, cz)], chunk_stairs[(cx, cz)])
        blob = pack_land_data_chunk(perms[(cx, cz)], bytes(chunk_props[(cx, cz)]), groups[(cx, cz)], lib, bdhc, tex_meta, tex_to_pal, f"faraway_ent_{lid}")
        out_files[f"land_data_{lid}.bin"] = blob
        print(f"  Entrance chunk ({cx},{cz}) -> land_data_{lid}.bin: {len(blob):,} B (props={len(chunk_props[(cx,cz)])//48}, bdhc={len(bdhc)} B)")
    return out_files


def build_interior(ld_ents, lib, tex_meta, tex_to_pal):
    """Build 1:1 Faraway Island Interior (29x26 Emerald -> 32x32 Platinum land_data_444.bin)."""
    iw, ih, igrid = read_emerald_map(26, 57)
    assert (iw, ih) == (29, 26)

    TREE   = {198, 22, 790, 791}
    LGRASS = {21, 520}
    GRASS  = {1, 14, 15, 464, 466}
    FLOWER = {4}
    BOULD  = {224}
    POND   = {200, 201, 202, 208, 209, 210, 216, 217, 218}
    WARP   = {782, 783}

    kind = [["tree"] * 32 for _ in range(32)]
    for ey in range(ih):
        for ex in range(iw):
            x, z = ex + INT_OX, ey + INT_OZ
            m, coll, elev = igrid[ey][ex]
            if m in TREE:     kind[z][x] = "tree"
            elif m in LGRASS: kind[z][x] = "long_grass"
            elif m in FLOWER: kind[z][x] = "flower"
            elif m in BOULD:  kind[z][x] = "boulder"
            elif m in POND:   kind[z][x] = "pond"
            elif m in WARP:   kind[z][x] = "warp"
            else:             kind[z][x] = "grass"

    g = {k: [] for k in (
        "sea", "puddle_b", "puddle", "puddlep", "lake", "lakep.1", "criff", "criffp", "blueglay", "seaside3", "bridge",
        "newstep", "ngrass", "fenter", "nhana", "rhana", "l_grass_u", "l_grass_m",
        "l_grass_d", "tshadow", "searock", "tree2_01",
    )}
    perms = [0x8000] * 1024
    props = bytearray()
    nrm = lib["up_nrm"]
    placed_tree = set()

    def is_lg_field(tx, tz):
        if not (0 <= tx < 32 and 0 <= tz < 32):
            return False
        if kind[tz][tx] == "long_grass":
            return True
        if kind[tz][tx] == "boulder":
            adj = sum(
                1 for dx, dz in ((1, 0), (-1, 0), (0, 1), (0, -1))
                if 0 <= tx + dx < 32 and 0 <= tz + dz < 32 and kind[tz + dz][tx + dx] == "long_grass"
            )
            return adj >= 2
        return False

    # Full-chunk solid opaque grass safety backing plane 3.5 units below Y_INT (below puddle_b at Y_INT-2.0):
    # Mathematically prevents ANY black clear-buffer line from ever bleeding through sub-pixel seams when moving!
    g["ngrass"].append(make_flat_quad(0.0, 0.0, 512.0, 512.0, Y_INT - 3.5, nrm, 0, 0, 32 * 256, 32 * 256))

    # Emit EXACTLY ONE opaque ground quad per tile at Y_INT (zero overlapping quads, zero Z-fighting!)
    lg_count = 0
    for z in range(32):
        for x in range(32):
            x0, z0 = x * 16.0, z * 16.0
            k = kind[z][x]

            if k == "long_grass":
                lg_count += 1
                # Authentic Platinum Route 210 l_grass_u / l_grass_m directly at Y_INT (opaque, no ngrass under!)
                is_top = (z == 0 or not is_lg_field(x, z - 1))
                if is_top:
                    # Inset V by 0.25 texels (4..252) so REPEAT wrap never bleeds top light-green onto bottom dark-grass!
                    g["l_grass_u"].append(make_flat_quad(x0, z0, x0 + 16.0, z0 + 16.0, Y_INT, nrm, 0, 4, 256, 252))
                else:
                    g["l_grass_m"].append(make_flat_quad(x0, z0, x0 + 16.0, z0 + 16.0, Y_INT, nrm))
                perms[z * 32 + x] = 0x0003  # TILE_BEHAVIOR_VERY_TALL_GRASS (walkable + native waist-high grass rustle!)
            elif k == "flower":
                if ((x + z) & 1) == 0:
                    g["rhana"].append(make_flat_quad(x0, z0, x0 + 16.0, z0 + 16.0, Y_INT, nrm))
                else:
                    g["ngrass"].append(make_flat_quad(x0, z0, x0 + 16.0, z0 + 16.0, Y_INT, nrm))
                    g["nhana"].append(make_flat_quad(x0, z0, x0 + 16.0, z0 + 16.0, Y_INT + 0.5, nrm))
                perms[z * 32 + x] = 0x0000
            elif k == "warp":
                g["fenter"].append(make_flat_quad(x0, z0, x0 + 16.0, z0 + 16.0, Y_INT, nrm))
                perms[z * 32 + x] = 0x0000
            elif k == "grass":
                # Emit opaque l_grass_d skirt cleanly INSTEAD of ngrass when immediately south of tall grass!
                # Inset V by 0.25 texels (4..252) so REPEAT wrap never bleeds bottom light-green onto top dark-grass seam!
                if z > 0 and is_lg_field(x, z - 1):
                    g["l_grass_d"].append(make_flat_quad(x0, z0, x0 + 16.0, z0 + 16.0, Y_INT, nrm, 0, 4, 256, 252))
                else:
                    g["ngrass"].append(make_flat_quad(x0, z0, x0 + 16.0, z0 + 16.0, Y_INT, nrm))
                perms[z * 32 + x] = 0x0000
            elif k == "boulder":
                if is_lg_field(x, z):
                    g["l_grass_m"].append(make_flat_quad(x0, z0, x0 + 16.0, z0 + 16.0, Y_INT, nrm))
                else:
                    g["ngrass"].append(make_flat_quad(x0, z0, x0 + 16.0, z0 + 16.0, Y_INT, nrm))
                props += pack_prop_entry(7, x0 + 8.0, Y_INT, z0 + 8.0, 0.75)
                perms[z * 32 + x] = 0x8000
            elif k == "pond":
                emit_platinum_pond_tile(g, kind, x, z, 32, 32, x0, z0, Y_INT, nrm)
                perms[z * 32 + x] = 0x0016  # TILE_BEHAVIOR_PUDDLE (walkable shallow puddle!)
            elif k == "tree":
                g["ngrass"].append(make_flat_quad(x0, z0, x0 + 16.0, z0 + 16.0, Y_INT, nrm))
                if (x, z) not in placed_tree:
                    can_2x2 = (
                        x + 1 < 32 and z + 1 < 32
                        and kind[z][x + 1] == "tree" and kind[z + 1][x] == "tree" and kind[z + 1][x + 1] == "tree"
                        and (x + 1, z) not in placed_tree and (x, z + 1) not in placed_tree and (x + 1, z + 1) not in placed_tree
                    )
                    if can_2x2:
                        for dx in (0, 1):
                            for dz in (0, 1):
                                placed_tree.add((x + dx, z + dz))
                        for tk, tvs in lib["tree2_prims"]:
                            g["tree2_01"].append((tk, [(vx + x0, vy + Y_INT, vz + z0, uv, col, tn) for (vx, vy, vz, uv, col, tn) in tvs]))
                    else:
                        placed_tree.add((x, z))
                        # Skip deep off-camera outer padding (z>=29) trees already covered by south tree wall
                        if z <= 28:
                            sc = 0.62
                            for tk, tvs in lib["tree2_prims"]:
                                g["tree2_01"].append((tk, [((vx - 16.0) * sc + x0 + 8.0, vy * 0.78 + Y_INT, (vz - 16.0) * sc + z0 + 8.0, uv, col, tn) for (vx, vy, vz, uv, col, tn) in tvs]))
                perms[z * 32 + x] = 0x8000

    bdhc = bbi.build_flat_plateau_bdhc(Y_INT)
    blob = pack_land_data_chunk(perms, bytes(props), g, lib, bdhc, tex_meta, tex_to_pal, "faraway_int_444")
    print(f"  Interior chunk -> land_data_444.bin: {len(blob):,} B (long_grass={lg_count} tiles, boulders={len(props)//48}, bdhc={len(bdhc)} B)")
    return {"land_data_444.bin": blob}


def main():
    ld_ents = parse_narc(os.path.join(SRC_ASSETS, "fielddata/land_data/land_data.narc"))
    mt_ents = parse_narc(os.path.join(SRC_ASSETS, "fielddata/areadata/area_map_tex/map_tex_set.narc"))
    lib = extract_verbatim_library(ld_ents)

    os.makedirs(OUT_DIR, exist_ok=True)
    os.makedirs(QA_OUT, exist_ok=True)

    btx10 = mt_ents[10]
    t10 = brv.parse_btx0_raw(btx10)[0]
    tex_meta = {nm: (info["w"], info["h"], 0, 0) for nm, info in t10.items()}
    tex_to_pal = {nm: nm for nm in tex_meta}
    tex_to_pal["ngrass"] = "grass"
    tex_to_pal["criffp"] = "criff"
    tex_to_pal["lakep.1"] = "lakep.1_pl"
    tex_to_pal["l_grass_u"] = "l_grass_u_pl"
    tex_to_pal["l_grass_m"] = "l_grass_m_pl"
    tex_to_pal["l_grass_d"] = "l_grass_d_pl"

    print("Building Faraway Island Entrance (2x2 = 64x64)...")
    files = build_entrance(ld_ents, lib, tex_meta, tex_to_pal)
    print("Building Faraway Island Interior (1x1 = 32x32)...")
    files.update(build_interior(ld_ents, lib, tex_meta, tex_to_pal))

    # Byte-for-byte verbatim Platinum map_tex_set[10] (has ALL 21 required native textures!)
    files["map_tex_set_53.nsbtx"] = btx10
    # Native Platinum build_model list for area_build[50]: board_a(41), f_iwa_00(7), d3_s01(147), d3_door1(441)
    files["area_build_50.bin"] = struct.pack("<5H", 4, 41, 7, 147, 441)

    for name, data in files.items():
        for d in (OUT_DIR, QA_OUT):
            Path(d, name).write_bytes(data)
    print(f"Saved {len(files)} Faraway Island files to {OUT_DIR} & synced to Vita3K QA!")


if __name__ == "__main__":
    main()
