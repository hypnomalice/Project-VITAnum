"""
Project VITAnum — Native Nintendo DS Pokemon Platinum 3D Map Builder & External 3D Previewer
Uses REAL unpacked Pokemon Platinum ROM textures from map_tex_set.narc & areabm_texset.narc
(with minimal custom accents only where Platinum has no equivalent, e.g. Rina's tech rug).
Exports:
  - Native 2048-byte .per (1024 u16 terrainAttributes)
  - Textured 3D .obj + .mtl + real Platinum DS textures
  - High-clarity external 3D visual overviews + Vita 16:9 camera preview + annotated blueprints
"""
import os, json, math, struct
import numpy as np
from PIL import Image, ImageDraw

OUT_MAPS       = r"K:\Platinum Vita\assets\custom\maps"
BRAIN          = r"C:\Users\Sophie\.gemini\antigravity\brain\e0076fe5-d0ee-437b-9b22-05a99382bd6a"
PLAT_TEX_ROOT  = os.path.join(BRAIN, "scratch", "plat_tex")
CUSTOM_SPRITES = r"K:\Platinum Vita\assets\custom"

ATTR_WALK      = 0x0000
ATTR_SOLID     = 0x8000
ATTR_GRASS     = 0x0002
ATTR_WATER     = 0x8010
ATTR_WARP_MAT  = 0x0069
ATTR_PC_DESK   = 0x8083

FONT_5X7 = {
    'A':["01110","10001","10001","11111","10001","10001","10001"],'B':["11110","10001","10001","11110","10001","10001","11110"],
    'C':["01111","10000","10000","10000","10000","10000","01111"],'D':["11110","10001","10001","10001","10001","10001","11110"],
    'E':["11111","10000","10000","11110","10000","10000","11111"],'F':["11111","10000","10000","11110","10000","10000","10000"],
    'G':["01111","10000","10000","10111","10001","10001","01111"],'H':["10001","10001","10001","11111","10001","10001","10001"],
    'I':["11111","00100","00100","00100","00100","00100","11111"],'J':["00111","00010","00010","00010","10010","10010","01100"],
    'K':["10001","10010","10100","11000","10100","10010","10001"],'L':["10000","10000","10000","10000","10000","10000","11111"],
    'M':["10001","11011","10101","10101","10001","10001","10001"],'N':["10001","11001","10101","10011","10001","10001","10001"],
    'O':["01110","10001","10001","10001","10001","10001","01110"],'P':["11110","10001","10001","11110","10000","10000","10000"],
    'Q':["01110","10001","10001","10001","10101","10010","01101"],'R':["11110","10001","10001","11110","10100","10010","10001"],
    'S':["01111","10000","10000","01110","00001","00001","11110"],'T':["11111","00100","00100","00100","00100","00100","00100"],
    'U':["10001","10001","10001","10001","10001","10001","01110"],'V':["10001","10001","10001","10001","10001","01010","00100"],
    'W':["10001","10001","10001","10101","10101","11011","10001"],'X':["10001","10001","01010","00100","01010","10001","10001"],
    'Y':["10001","10001","01010","00100","00100","00100","00100"],'Z':["11111","00001","00010","00100","01000","10000","11111"],
    '0':["01110","10011","10101","10101","11001","10001","01110"],'1':["00100","01100","00100","00100","00100","00100","01110"],
    '2':["01110","10001","00001","00110","01000","10000","11111"],'3':["11110","00001","00001","01110","00001","00001","11110"],
    '4':["10010","10010","10010","11111","00010","00010","00010"],'5':["11111","10000","11110","00001","00001","10001","01110"],
    '6':["01110","10000","11110","10001","10001","10001","01110"],'7':["11111","00001","00010","00100","01000","01000","01000"],
    '8':["01110","10001","10001","01110","10001","10001","01110"],'9':["01110","10001","10001","01111","00001","00001","01110"],
    ' ':["000","000","000","000","000","000","000"],'-':["00000","00000","00000","11111","00000","00000","00000"],
    '/':["00001","00010","00010","00100","01000","01000","10000"],'&':["01100","10010","10100","01000","10101","10010","01101"],
    '(':["0010","0100","1000","1000","1000","0100","0010"],')':["1000","0100","0010","0010","0010","0100","1000"],
    '.':["00","00","00","00","00","11","11"],':':["00","11","11","00","11","11","00"],
    '+':["00000","00100","00100","11111","00100","00100","00000"],'|':["010","010","010","010","010","010","010"],
    "'":["10","10","00","00","00","00","00"],',':["00","00","00","00","01","01","10"],
    '>':["1000","0100","0010","0001","0010","0100","1000"],
}

def draw_pixel_text(img, x, y, text, scale=1, color=(255, 255, 255)):
    draw = ImageDraw.Draw(img)
    cx = x
    for ch in text.upper():
        g = FONT_5X7.get(ch, FONT_5X7[' '])
        gw = len(g[0])
        for ry, row in enumerate(g):
            for rx, v in enumerate(row):
                if v == '1':
                    draw.rectangle([cx + rx * scale, y + ry * scale,
                                    cx + (rx + 1) * scale - 1, y + (ry + 1) * scale - 1], fill=color)
        cx += (gw + 1) * scale


# =============================================================================
# Load REAL Extracted Pokemon Platinum ROM Textures (+ minimal custom accents!)
# =============================================================================
def load_plat_tex(rel_path, crop_box=None, alpha_bg=None):
    fp = os.path.join(PLAT_TEX_ROOT, rel_path)
    im = Image.open(fp).convert("RGBA")
    if crop_box is not None:
        im = im.crop(crop_box)
    arr = np.array(im)
    if alpha_bg is not None:
        # Composite transparent pixels cleanly onto solid backing color
        bg = np.array(alpha_bg, dtype=np.uint8)
        m = arr[:, :, 3] < 128
        arr[m, :3] = bg
        arr[:, :, 3] = 255
    return arr  # RGBA uint8


def build_platinum_texture_bank():
    t = {}
    # --- REAL Platinum Sinnoh Overworld Textures (map_06) ---
    t["grass"]       = load_plat_tex("map_06/lgreen.png")
    t["grass_worn"]  = load_plat_tex("map_06/hage.png")
    t["tall_grass"]  = load_plat_tex("map_06/nectgr.png")
    t["cobble"]      = load_plat_tex("map_06/blueglay.png")
    t["dirt"]        = load_plat_tex("map_06/nsand.png")
    t["cliff"]       = load_plat_tex("map_06/criffp.png")
    t["cliff_rock"]  = load_plat_tex("map_06/criff.png")
    t["stairs"]      = load_plat_tex("map_06/newstep.png")
    t["water"]       = load_plat_tex("bm_55/c1_fun2.png")       # Real Jubilife Fountain water!
    t["fount_stone"] = load_plat_tex("bm_55/c1_fun1.png")       # Real Jubilife Fountain stone!
    t["lunar_grass"] = load_plat_tex("map_06/shana.png")        # Real Platinum white flowers!
    t["gate_stone"]  = load_plat_tex("bm_55/kiganHead.png")     # Clean real Platinum ancient weathered stone (no UV atlas black corner)!
    t["gate_arch"]   = load_plat_tex("map_06/dhole.png")        # Real Platinum dark stone gate arch!
    # Real Platinum tree crown sprite (extracted cleanly from conttree_t top-left quadrant!)
    tree_sheet = Image.open(os.path.join(PLAT_TEX_ROOT, "map_06", "conttree_t.png")).convert("RGBA")
    tw, th = tree_sheet.size
    t["tree_spr"]    = tree_sheet.crop((0, th // 2, tw // 2, th))  # lush leafy Sinnoh tree crown!

    # Real Platinum terracotta brick wall (from map_34/troom_02 + bm_60/b_tower3 brick section!)
    bt3 = Image.open(os.path.join(PLAT_TEX_ROOT, "bm_60", "b_tower3.png")).convert("RGBA")
    bw, bh = bt3.size
    # Middle terracotta masonry strip of b_tower3 tiled into crisp 16x16 real Platinum brick!
    brick_strip = bt3.crop((int(bw * 0.25), 0, int(bw * 0.56), bh)).resize((16, 16), Image.Resampling.NEAREST)
    t["brick"]       = np.array(brick_strip)
    t["roof"]        = load_plat_tex("map_34/rich_04.png")      # Real Platinum dark timber roof!
    t["big_door"]    = load_plat_tex("bm_00/t1_door1.png")      # Real Platinum wooden door!
    t["lib_ext_win"] = load_plat_tex("map_34/hotel_14.png", alpha_bg=(136, 78, 56))  # Real arched window!

    # --- REAL Platinum Interior Textures: Rina's Room (map_03 + bm_16 + bm_17) ---
    t["wood_floor"]  = load_plat_tex("map_03/floor01.png")      # Real Sinnoh bedroom hardwood!
    t["rina_wall"]   = load_plat_tex("map_03/wall01.png")       # Real Sinnoh lavender/blue bedroom wall!
    t["desk"]        = load_plat_tex("bm_16/counter_pc04.png")  # Real Platinum PC counter/desk!
    t["monitor"]     = load_plat_tex("bm_16/pc_moni_4.png")     # Real glowing cyan Platinum PC screen!
    t["tv_screen"]   = load_plat_tex("bm_16/tv01_1.png")        # Real Platinum TV/monitor unit!
    t["server"]      = load_plat_tex("bm_16/ma_l01_1.png")      # Real Platinum glowing server rack!
    t["oscillo"]     = load_plat_tex("bm_16/ma_l03_2.png")      # Real Platinum lab screen!
    t["bed"]         = load_plat_tex("bm_16/bed_h01.png")       # Real Platinum bedroom bed!
    t["warp_mat"]    = load_plat_tex("bm_16/d_mat01.png")       # Real Platinum red welcome mat!
    t["home_win"]    = load_plat_tex("bm_16/window01.png")      # Real Platinum curtained window!
    t["plant_spr"]   = Image.open(os.path.join(PLAT_TEX_ROOT, "bm_16", "plant01.png")).convert("RGBA").crop((0, 0, 16, 32))

    # Small custom accent #1: Rina's signature cyan/pink tech center rug (only custom texture in Rina's Room!)
    rug = np.full((16, 16, 4), (236, 242, 248, 255), dtype=np.uint8)
    rug[0:2, :, :3] = (88, 200, 232); rug[14:16, :, :3] = (88, 200, 232)
    rug[:, 0:2, :3] = (88, 200, 232); rug[:, 14:16, :3] = (88, 200, 232)
    rug[2:3, 2:14, :3] = (232, 92, 160); rug[13:14, 2:14, :3] = (232, 92, 160)
    rug[2:14, 2:3, :3] = (232, 92, 160); rug[2:14, 13:14, :3] = (232, 92, 160)
    t["rina_rug"] = rug

    # --- REAL Platinum Library / Mansion Interior Textures (map_34 + bm_16) ---
    t["lib_floor"]   = load_plat_tex("map_34/rich_06.png")      # Real Platinum dark antique parquet wood!
    t["lib_floor2"]  = load_plat_tex("map_34/rich_01.png")      # Real Platinum checkered upper wood!
    t["lib_wall"]    = load_plat_tex("map_34/hotel_03.png")     # Real Platinum cream cathedral wall w/ wainscot!
    t["lib_carpet"]  = load_plat_tex("map_34/rich_08.png")      # Real Platinum gold-bordered crimson carpet!
    t["bookshelf"]   = load_plat_tex("bm_16/shelf02.png")       # Real Platinum wooden bookshelf!
    t["bookshelf2"]  = load_plat_tex("bm_16/shelf03.png")       # Real Platinum second bookshelf variant!
    t["lib_desk"]    = load_plat_tex("bm_16/table_l01.png")     # Real Platinum book-strewn study desk!
    t["lib_rail"]    = load_plat_tex("map_34/temp_11.png", alpha_bg=(98, 66, 44))  # Real Platinum dark wood railing!
    t["sun_window"]  = load_plat_tex("map_34/temp_01.png", alpha_bg=(214, 202, 180))  # Real cathedral window!
    t["lib_stairs"]  = load_plat_tex("map_06/newstep.png")      # Clean horizontal real Platinum stone/wood steps!
    t["trophy_case"] = load_plat_tex("bm_16/shelf06.png")       # Real Platinum display cabinet!
    t["book_lect"]   = load_plat_tex("bm_16/book02.png", alpha_bg=(110, 76, 52))   # Real Platinum open book!

    return t


# =============================================================================
# Perspective 3D Renderer + Native OBJ/MTL/PER Exporter
# =============================================================================
class Scene3D:
    def __init__(self, textures):
        self.tex = textures
        self.quads = []
        self.sprites = []

    def add_quad(self, p0, p1, p2, p3, tex_name, u_rep=1.0, v_rep=1.0, shade=1.0):
        self.quads.append((np.array(p0, float), np.array(p1, float), np.array(p2, float), np.array(p3, float),
                           tex_name, float(u_rep), float(v_rep), float(shade)))

    def add_box(self, x0, y0, z0, x1, y1, z1, tex_top, tex_side=None, tex_front=None, uv_scale=1.0):
        if tex_side is None: tex_side = tex_top
        if tex_front is None: tex_front = tex_side
        w, h, d = abs(x1 - x0), abs(y1 - y0), abs(z1 - z0)
        self.add_quad((x0, y1, z0), (x1, y1, z0), (x1, y1, z1), (x0, y1, z1), tex_top, max(1, w * uv_scale), max(1, d * uv_scale), 1.04)
        self.add_quad((x0, y1, z1), (x1, y1, z1), (x1, y0, z1), (x0, y0, z1), tex_front, max(1, w * uv_scale), max(1, h * uv_scale), 0.90)
        self.add_quad((x0, y1, z0), (x0, y1, z1), (x0, y0, z1), (x0, y0, z0), tex_side, max(1, d * uv_scale), max(1, h * uv_scale), 0.80)
        self.add_quad((x1, y1, z1), (x1, y1, z0), (x1, y0, z0), (x1, y0, z1), tex_side, max(1, d * uv_scale), max(1, h * uv_scale), 0.94)
        self.add_quad((x1, y1, z0), (x0, y1, z0), (x0, y0, z0), (x1, y0, z0), tex_side, max(1, w * uv_scale), max(1, h * uv_scale), 0.74)

    def add_billboard(self, x, y, z, pil_rgba, world_w=1.45, world_h=1.45, z_bias=0.35):
        self.sprites.append((float(x), float(y), float(z), pil_rgba, float(world_w), float(world_h), float(z_bias)))

    def export_obj(self, out_dir, map_name):
        os.makedirs(out_dir, exist_ok=True)
        tex_dir = os.path.join(out_dir, "textures")
        os.makedirs(tex_dir, exist_ok=True)
        used_tex = sorted(set(q[4] for q in self.quads))
        mtl_path = os.path.join(out_dir, f"{map_name}.mtl")
        with open(mtl_path, "w") as mf:
            for tn in used_tex:
                Image.fromarray(self.tex[tn], mode="RGBA").save(os.path.join(tex_dir, f"{tn}.png"))
                mf.write(f"newmtl {tn}\nKd 1.0 1.0 1.0\nmap_Kd textures/{tn}.png\n\n")
        obj_path = os.path.join(out_dir, f"{map_name}.obj")
        with open(obj_path, "w") as of:
            of.write(f"# Project VITAnum Native Platinum 3D Map (Real Platinum ROM Textures): {map_name}\n")
            of.write(f"mtllib {map_name}.mtl\n")
            vi = 1; vti = 1
            for p0, p1, p2, p3, tn, ur, vr, _ in self.quads:
                for p in (p0, p1, p2, p3):
                    of.write(f"v {p[0]*16.0:.3f} {p[1]*16.0:.3f} {p[2]*16.0:.3f}\n")
                of.write(f"vt 0.0 {vr:.3f}\nvt {ur:.3f} {vr:.3f}\nvt {ur:.3f} 0.0\nvt 0.0 0.0\n")
                of.write(f"usemtl {tn}\nf {vi}/{vti} {vi+1}/{vti+1} {vi+2}/{vti+2} {vi+3}/{vti+3}\n")
                vi += 4; vti += 4
        return obj_path

    def render(self, width, height, cam_pos, target, fov_deg=34.0, bg_top=(112, 178, 232), bg_bot=(186, 224, 246)):
        cam_pos = np.array(cam_pos, float)
        target = np.array(target, float)
        fwd = target - cam_pos
        fwd /= np.linalg.norm(fwd)
        right = np.cross(fwd, np.array([0.0, 1.0, 0.0]))
        right /= np.linalg.norm(right)
        up = np.cross(right, fwd)

        f = 0.5 * height / math.tan(math.radians(fov_deg * 0.5))
        cx, cy = width * 0.5, height * 0.5
        t_row = np.linspace(0.0, 1.0, height)[:, None, None]
        color_buf = np.broadcast_to((np.array(bg_top) * (1.0 - t_row) + np.array(bg_bot) * t_row).astype(np.uint8), (height, width, 3)).copy()
        zbuf = np.full((height, width), 1e9, dtype=np.float32)

        def project(pt):
            rel = pt - cam_pos
            cz = float(np.dot(rel, fwd))
            if cz <= 0.15: return None
            return (cx + (float(np.dot(rel, right)) / cz) * f, cy - (float(np.dot(rel, up)) / cz) * f, cz)

        def raster_tri(v0, v1, v2, uv0, uv1, uv2, tex_arr, shade):
            x0, y0, z0 = v0; x1, y1, z1 = v1; x2, y2, z2 = v2
            minx = max(0, int(math.floor(min(x0, x1, x2))))
            maxx = min(width - 1, int(math.ceil(max(x0, x1, x2))))
            miny = max(0, int(math.floor(min(y0, y1, y2))))
            maxy = min(height - 1, int(math.ceil(max(y0, y1, y2))))
            if minx > maxx or miny > maxy: return
            area = (x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0)
            if abs(area) < 1e-4: return
            inv_area = 1.0 / area
            gx, gy = np.meshgrid(np.arange(minx, maxx + 1, dtype=np.float32) + 0.5,
                                 np.arange(miny, maxy + 1, dtype=np.float32) + 0.5)
            w0 = ((x1 - gx) * (y2 - gy) - (x2 - gx) * (y1 - gy)) * inv_area
            w1 = ((x2 - gx) * (y0 - gy) - (x0 - gx) * (y2 - gy)) * inv_area
            w2 = 1.0 - w0 - w1
            inside = (w0 >= -1e-4) & (w1 >= -1e-4) & (w2 >= -1e-4)
            if not np.any(inside): return
            iz0, iz1, iz2 = 1.0 / z0, 1.0 / z1, 1.0 / z2
            iz = w0 * iz0 + w1 * iz1 + w2 * iz2
            z = 1.0 / np.maximum(iz, 1e-6)
            sub_z = zbuf[miny:maxy+1, minx:maxx+1]
            vis = inside & (z < sub_z)
            if not np.any(vis): return
            u = (w0 * uv0[0] * iz0 + w1 * uv1[0] * iz1 + w2 * uv2[0] * iz2) * z
            v = (w0 * uv0[1] * iz0 + w1 * uv1[1] * iz1 + w2 * uv2[1] * iz2) * z
            th, tw = tex_arr.shape[:2]
            tx = np.floor(u * tw).astype(np.int32) % tw
            ty = np.floor(v * th).astype(np.int32) % th
            rgba_s = tex_arr[ty[vis], tx[vis]]
            op = rgba_s[:, 3] > 128
            if not np.any(op): return
            vis_idx = np.where(vis)
            oy_i, ox_i = vis_idx[0][op], vis_idx[1][op]
            rgb = np.clip(rgba_s[op, :3].astype(np.float32) * shade, 0, 255).astype(np.uint8)
            sub_z[oy_i, ox_i] = z[vis][op]
            color_buf[miny:maxy+1, minx:maxx+1][oy_i, ox_i] = rgb

        for p0, p1, p2, p3, tn, ur, vr, shade in self.quads:
            v0, v1, v2, v3 = project(p0), project(p1), project(p2), project(p3)
            if v0 is None or v1 is None or v2 is None or v3 is None: continue
            ta = self.tex[tn]
            raster_tri(v0, v1, v2, (0, 0), (ur, 0), (ur, vr), ta, shade)
            raster_tri(v0, v2, v3, (0, 0), (ur, vr), (0, vr), ta, shade)

        # Billboard sprites (real Platinum trees + real 32x32 NPC sprites) sorted back-to-front
        spr_list = []
        for x, y, z, pil_rgba, ww, wh, zb in self.sprites:
            bot = project(np.array([x, y, z]))
            top = project(np.array([x, y + wh, z]))
            if bot is None or top is None: continue
            spr_list.append((bot[2], bot, top, pil_rgba, ww, wh, zb))
        spr_list.sort(key=lambda s: -s[0])

        for cz, bot, top, pil_rgba, ww, wh, zb in spr_list:
            ph = max(4, int(round(bot[1] - top[1])))
            pw = max(4, int(round(ph * (ww / wh))))
            sx0 = int(round(bot[0] - pw * 0.5))
            sy0 = int(round(bot[1] - ph))
            spr_res = np.array(pil_rgba.resize((pw, ph), Image.Resampling.NEAREST))
            for py in range(ph):
                iy = sy0 + py
                if iy < 0 or iy >= height: continue
                for px in range(pw):
                    ix = sx0 + px
                    if ix < 0 or ix >= width: continue
                    if spr_res[py, px, 3] > 128 and (cz - zb) < zbuf[iy, ix]:
                        color_buf[iy, ix] = spr_res[py, px, :3]
                        zbuf[iy, ix] = cz - zb

        return Image.fromarray(color_buf, mode="RGB")


def load_npc_idle_down(sheet_path):
    return Image.open(sheet_path).convert("RGBA").crop((32, 0, 64, 32))


def write_per_binary(per_32x32, out_path):
    assert per_32x32.shape == (32, 32)
    with open(out_path, "wb") as f:
        for z in range(32):
            for x in range(32):
                f.write(struct.pack("<H", int(per_32x32[z, x]) & 0xFFFF))


def draw_blueprint(grid_types, per_grid, markers, size=448):
    gh, gw = grid_types.shape
    cell = size // max(gw, gh)
    im = Image.new("RGB", (gw * cell, gh * cell), (18, 20, 28))
    dr = ImageDraw.Draw(im)
    COLORS = {
        "grass": (124, 188, 102), "grass_worn": (150, 198, 114), "tall_grass": (52, 134, 48),
        "cobble": (166, 174, 186), "dirt": (212, 188, 128), "brick": (156, 86, 66),
        "cliff": (118, 96, 84), "stairs": (196, 200, 184), "water": (68, 152, 204),
        "lunar_grass": (220, 240, 224), "wood_floor": (210, 168, 114), "rina_rug": (104, 204, 232),
        "rina_wall": (164, 166, 190), "desk": (224, 198, 148), "server": (74, 82, 98),
        "warp_mat": (224, 68, 96), "bed": (168, 172, 212), "tree": (42, 96, 46),
        "big_door": (132, 84, 52), "lib_floor": (126, 82, 46), "lib_floor2": (150, 108, 66),
        "lib_carpet": (188, 36, 44), "bookshelf": (102, 66, 42), "lib_wall": (194, 184, 160),
        "lib_rail": (118, 82, 54), "gate_stone": (172, 164, 140), "trophy_case": (124, 96, 114),
    }
    for z in range(gh):
        for x in range(gw):
            t = grid_types[z, x]
            col = COLORS.get(t, (120, 120, 120))
            x0, y0 = x * cell, z * cell
            dr.rectangle([x0, y0, x0 + cell - 1, y0 + cell - 1], fill=col, outline=(28, 32, 42))
            attr = int(per_grid[z, x])
            if attr == ATTR_GRASS:
                dr.ellipse([x0 + 3, y0 + 3, x0 + cell - 4, y0 + cell - 4], fill=(30, 88, 30))
            elif attr == ATTR_WARP_MAT:
                dr.rectangle([x0 + 2, y0 + 2, x0 + cell - 3, y0 + cell - 3], outline=(255, 255, 255), width=2)
            elif (attr & 0x8000):
                dr.line([(x0 + 2, y0 + 2), (x0 + cell - 3, y0 + cell - 3)], fill=(20, 20, 26))

    for nx, nz, label, color in markers:
        cx, cy = int(nx * cell), int(nz * cell)
        r = max(5, cell // 2)
        dr.ellipse([cx - r, cy - r, cx + r, cy + r], fill=color, outline=(255, 255, 255), width=2)
    return im


def compose_overview_board(title, subtitle, hero, gameplay, bp, legend_lines, out_brain, out_repo):
    W, H = 1320, 790
    board = Image.new("RGB", (W, H), (18, 20, 28))
    dr = ImageDraw.Draw(board)
    dr.rectangle([0, 0, W, 52], fill=(28, 30, 44))
    dr.line([(0, 52), (W, 52)], fill=(96, 200, 236), width=2)
    draw_pixel_text(board, 20, 12, title, scale=2, color=(236, 242, 255))
    draw_pixel_text(board, 20, 34, subtitle, scale=1, color=(156, 174, 210))

    dr.rectangle([18, 68, 18 + 772, 68 + 436], outline=(92, 98, 134), width=2)
    board.paste(hero, (20, 70))
    dr.rectangle([20, 70, 310, 90], fill=(18, 20, 30))
    draw_pixel_text(board, 26, 76, "WIDE 3D PLATINUM OVERVIEW (REAL ROM TEX)", scale=1, color=(232, 240, 255))

    dr.rectangle([18, 514, 18 + 484, 514 + 274], outline=(92, 98, 134), width=2)
    board.paste(gameplay, (20, 516))
    dr.rectangle([20, 516, 268, 536], fill=(18, 20, 30))
    draw_pixel_text(board, 26, 522, "VITA 16:9 CAMERA PREVIEW", scale=1, color=(232, 240, 255))

    dr.rectangle([514, 514, 790, 788], fill=(26, 28, 42), outline=(74, 80, 112), width=2)
    draw_pixel_text(board, 526, 526, "PLATINUM ASSETS / SPEC", scale=1, color=(130, 216, 244))
    dr.line([(526, 540), (778, 540)], fill=(64, 70, 98), width=1)
    for i, line in enumerate(legend_lines):
        draw_pixel_text(board, 526, 552 + i * 20, line, scale=1, color=(216, 224, 244))

    bp_box = 492; bx = 808
    dr.rectangle([bx, 68, bx + bp_box, 68 + 720], fill=(24, 26, 38), outline=(92, 98, 134), width=2)
    draw_pixel_text(board, bx + 14, 80, "TOP-DOWN COLLISION / EVENT BLUEPRINT", scale=1, color=(232, 240, 255))
    bp_w, bp_h = bp.size
    board.paste(bp, (bx + (bp_box - bp_w) // 2, 112))
    ly = 112 + bp_h + 24
    items = [
        ((52, 134, 48), "WILD GRASS (LV50)"),
        ((224, 68, 96), "WARP / DOOR TRIGGER"),
        ((118, 96, 84), "SOLID COLLISION (X)"),
        ((240, 96, 144), "NPC / BOSS MARKER"),
    ]
    for i, (col, txt) in enumerate(items):
        ix = bx + 20 + (i % 2) * 232; iy = ly + (i // 2) * 26
        dr.rectangle([ix, iy, ix + 14, iy + 14], fill=col, outline=(220, 225, 240))
        draw_pixel_text(board, ix + 22, iy + 3, txt, scale=1, color=(210, 218, 240))

    board.save(out_brain)
    board.save(out_repo)
    print(f"Saved Platinum-asset map board -> {out_brain}")


# =============================================================================
# MAP 1: RINA'S ROOM (Cozy 10x9 Real Platinum House/Tech Assets + Custom Rug)
# =============================================================================
def build_rinas_room(tex):
    name = "rinas_room"
    out_dir = os.path.join(OUT_MAPS, name)
    os.makedirs(out_dir, exist_ok=True)

    W, H = 10, 9
    grid = np.full((H, W), "wood_floor", dtype=object)
    per = np.full((H, W), ATTR_WALK, dtype=np.uint16)

    grid[0, :] = "rina_wall"; per[0, :] = ATTR_SOLID
    grid[:, 0] = "rina_wall"; per[:, 0] = ATTR_SOLID
    grid[:, W - 1] = "rina_wall"; per[:, W - 1] = ATTR_SOLID
    grid[H - 1, :] = "rina_wall"; per[H - 1, :] = ATTR_SOLID

    grid[H - 2, 4:6] = "warp_mat"; per[H - 2, 4:6] = ATTR_WARP_MAT
    grid[4:7, 3:7] = "rina_rug"

    grid[1:3, 1] = "server"; per[1:3, 1] = ATTR_SOLID
    grid[1:3, 3:7] = "desk"; per[1:3, 3:7] = ATTR_PC_DESK
    grid[1:3, 8] = "desk"; per[1:3, 8] = ATTR_SOLID
    grid[4:7, 1] = "bed"; per[4:7, 1] = ATTR_SOLID
    grid[4:6, 8] = "server"; per[4:6, 8] = ATTR_SOLID

    per32 = np.full((32, 32), ATTR_SOLID, dtype=np.uint16)
    per32[11:11+H, 11:11+W] = per
    write_per_binary(per32, os.path.join(out_dir, f"{name}.per"))

    sc = Scene3D(tex)
    for z in range(1, H - 1):
        for x in range(1, W - 1):
            sc.add_quad((x, 0, z), (x + 1, 0, z), (x + 1, 0, z + 1), (x, 0, z + 1), "wood_floor", 1, 1, 1.0)
    sc.add_quad((3.0, 0.02, 4.0), (7.0, 0.02, 4.0), (7.0, 0.02, 6.8), (3.0, 0.02, 6.8), "rina_rug", 1, 1, 1.0)
    sc.add_quad((4.0, 0.02, 7.0), (6.0, 0.02, 7.0), (6.0, 0.02, 8.0), (4.0, 0.02, 8.0), "warp_mat", 1, 1, 1.0)

    # Real Platinum bedroom walls (map_03/wall01.png) + curtained Platinum window (bm_16/window01.png)!
    sc.add_box(0, 0, 0, W, 2.9, 1, "roof", "rina_wall", "rina_wall", uv_scale=0.5)
    sc.add_box(0, 0, 1, 1, 2.9, H - 1, "roof", "rina_wall", "rina_wall", uv_scale=0.5)
    sc.add_box(W - 1, 0, 1, W, 2.9, H - 1, "roof", "rina_wall", "rina_wall", uv_scale=0.5)
    sc.add_quad((7.4, 2.55, 1.03), (8.7, 2.55, 1.03), (8.7, 1.45, 1.03), (7.4, 1.45, 1.03), "home_win", 1, 1, 1.05)

    # Real Platinum glowing server rack (bm_16/ma_l01_1.png) in NW corner
    sc.add_box(1.08, 0, 1.08, 2.08, 2.05, 2.3, "roof", "server", "server", uv_scale=0.8)

    # Main desk (bm_16/counter_pc0.png) + 3 real Platinum glowing cyan monitors (pc_moni_4) + wall widescreen display!
    sc.add_box(2.8, 0, 1.15, 7.2, 0.85, 2.35, "desk", "desk", "desk")
    for mx in (3.1, 4.45, 5.8):
        sc.add_box(mx, 0.85, 1.35, mx + 1.05, 1.72, 1.62, "roof", "server", "monitor")
    sc.add_box(3.75, 1.85, 1.02, 6.25, 2.75, 1.18, "roof", "server", "monitor", uv_scale=0.35)

    # NE tech bench + Platinum oscilloscope screen (ma_l03_2)
    sc.add_box(7.85, 0, 1.15, 8.92, 0.85, 2.5, "desk", "desk", "desk")
    sc.add_box(7.98, 0.85, 1.32, 8.85, 1.6, 2.05, "roof", "server", "oscillo")

    # Real Platinum bedroom bed (bm_16/bed_h01.png) on SW wall (exact 1x1 UV fit, no wrap!)
    sc.add_box(1.08, 0, 4.2, 2.3, 0.68, 6.4, "bed", "roof", "roof", uv_scale=0.35)

    # SE Platinum server rack + real Platinum potted plant!
    sc.add_box(7.9, 0, 4.1, 8.92, 1.5, 5.7, "roof", "server", "server", uv_scale=0.8)
    sc.add_billboard(8.35, 0.0, 6.75, tex["plant_spr"], world_w=0.95, world_h=1.75)

    rina_spr = load_npc_idle_down(os.path.join(CUSTOM_SPRITES, "rina", "rina_shy_overworld_sheet_32x32.png"))
    sc.add_billboard(5.0, 0.0, 3.25, rina_spr, world_w=1.45, world_h=1.45)

    sc.export_obj(out_dir, name)
    hero = sc.render(768, 432, cam_pos=(5.0, 7.6, 13.8), target=(5.0, 0.7, 3.8), fov_deg=35,
                     bg_top=(20, 22, 34), bg_bot=(34, 38, 56))
    gameplay = sc.render(480, 270, cam_pos=(5.0, 5.5, 11.4), target=(5.0, 0.7, 3.8), fov_deg=34,
                         bg_top=(20, 22, 34), bg_bot=(34, 38, 56))
    bp = draw_blueprint(grid, per, [(5.0, 3.25, "Rina", (240, 72, 152))], size=380)
    return hero, gameplay, bp, out_dir


# =============================================================================
# MAP 2: REPLICANT VILLAGE (Canonical Entrance at NW Northern Plains Gate + Real Platinum Assets!)
# =============================================================================
def build_replicant_village(tex):
    name = "replicant_village"
    out_dir = os.path.join(OUT_MAPS, name)
    os.makedirs(out_dir, exist_ok=True)

    W, H = 32, 32
    grid = np.full((H, W), "grass", dtype=object)
    per = np.full((H, W), ATTR_WALK, dtype=np.uint16)
    elev = np.zeros((H, W), dtype=np.float32)

    # Natural sunlit worn-grass variation across the village hills
    for z in range(H):
        for x in range(W):
            if (x * 7 + z * 11) % 9 == 0:
                grid[z, x] = "grass_worn"

    # Outer rocky cliffs (real Platinum criffp)
    grid[0:2, :] = "cliff"; per[0:2, :] = ATTR_SOLID; elev[0:2, :] = 3.0
    grid[:, 0:2] = "cliff"; per[:, 0:2] = ATTR_SOLID; elev[:, 0:2] = 2.0
    grid[:, W-2:] = "cliff"; per[:, W-2:] = ATTR_SOLID; elev[:, W-2:] = 2.0
    grid[H-2:, :] = "cliff"; per[H-2:, :] = ATTR_SOLID; elev[H-2:, :] = 1.5

    # === 1. CANONICAL VILLAGE ENTRANCE: NORTH-WEST NORTHERN PLAINS GATE (x=4..7, z=0..5)! ===
    elev[0:6, 3:9] = 0.0
    grid[2:6, 4:8] = "cobble"; per[2:6, 4:8] = ATTR_WALK
    grid[0:2, 3:9] = "gate_stone"; per[0:2, 3:9] = ATTR_SOLID  # Stone fortress wall framing the NW gate!
    grid[2, 5:7] = "cobble"; per[2, 5:7] = ATTR_WARP_MAT       # Active entrance/exit gate warp!

    # Winding cobblestone street from NW Northern Plains Gate -> Fountain Plaza!
    grid[6:12, 5:9] = "cobble"
    grid[11:22, 4:15] = "cobble"  # West-Center Fountain Plaza (matches Sophie's screenshot!)

    # === 2. WEST-CENTER FOUNTAIN PLAZA + RUINED TERRACOTTA ARCHES (matching NieR screenshot!) ===
    grid[14:18, 6:10] = "water"; per[14:18, 6:10] = ATTR_SOLID
    for px, pz in ((4, 12), (4, 15), (4, 18), (7, 11), (10, 11)):
        grid[pz, px] = "brick"; per[pz, px] = ATTR_SOLID

    # === 3. NORTH-EAST ELEVATED HILL (+2Y): VILLAGE LIBRARY WITH BIG DOUBLE DOOR! ===
    elev[2:11, 15:29] = 2.0
    grid[2:6, 17:27] = "brick"; per[2:6, 17:27] = ATTR_SOLID
    grid[5, 20:24] = "big_door"; per[5, 20:24] = ATTR_SOLID     # BIG 4-tile stone-framed double door!
    grid[6:11, 16:28] = "cobble"
    per[6, 21:23] = ATTR_WARP_MAT                               # Seamless stone warp into Replicant Library!
    # Cliff face along south & west edges of Library hill + grand Platinum stone stairs (x=19..22, z=11..13)!
    grid[11, 15:29] = "cliff"; per[11, 15:29] = ATTR_SOLID; elev[11, 15:29] = 2.0
    grid[2:12, 14] = "cliff"; per[2:12, 14] = ATTR_SOLID; elev[2:12, 14] = 2.0
    grid[11:14, 19:22] = "stairs"; per[11:14, 19:22] = ATTR_WALK
    elev[11, 19:22] = 1.6; elev[12, 19:22] = 1.0; elev[13, 19:22] = 0.4

    # Dirt hill paths connecting Fountain Plaza -> Library Stairs -> East/South Meadows
    grid[14:18, 15:22] = "dirt"
    grid[18:22, 14:19] = "dirt"
    grid[22:25, 11:23] = "dirt"

    # === 4. TWO REAL PLATINUM TALL-GRASS MEADOWS (Lv. 50 Shade Shuppet & Lunar Tear Roselia) ===
    grid[24:29, 4:11] = "tall_grass"; per[24:29, 4:11] = ATTR_GRASS    # SW meadow below fountain
    grid[16:22, 23:29] = "tall_grass"; per[16:22, 23:29] = ATTR_GRASS  # East meadow below Library ridge

    # === 5. SOUTH-EAST SECLUDED LUNAR TEAR SHRINE (+1Y, white Platinum flowers -> Lv. 70 Chlorinated Gallade!) ===
    elev[24:30, 23:30] = 1.0
    grid[24:30, 23:30] = "lunar_grass"
    grid[23, 23:30] = "cliff"; per[23, 23:30] = ATTR_SOLID; elev[23, 23:30] = 1.0
    grid[25:27, 22] = "stairs"; per[25:27, 22] = ATTR_WALK; elev[25:27, 22] = 0.5

    TREES = [(3, 8), (11, 6), (12, 9), (16, 13), (28, 13), (27, 4), (3, 21), (13, 27), (18, 28), (21, 19)]
    for tx, tz in TREES:
        per[tz, tx] = ATTR_SOLID

    write_per_binary(per, os.path.join(out_dir, f"{name}.per"))

    # Build 3D Geometry with REAL Platinum textures
    sc = Scene3D(tex)
    for z in range(H):
        for x in range(W):
            t = grid[z, x]
            h0 = float(elev[z, x])
            ft = t if t in tex else "grass"
            if t == "water":
                sc.add_quad((x, h0 + 0.42, z), (x + 1, h0 + 0.42, z), (x + 1, h0 + 0.42, z + 1), (x, h0 + 0.42, z + 1), "water", 1, 1, 1.08)
            else:
                sc.add_quad((x, h0, z), (x + 1, h0, z), (x + 1, h0, z + 1), (x, h0, z + 1), ft, 1, 1, 1.0)
            for dx, dz, side in ((0, 1, "S"), (1, 0, "E"), (-1, 0, "W")):
                nx, nz = x + dx, z + dz
                if 0 <= nx < W and 0 <= nz < H:
                    nh = float(elev[nz, nx])
                    if h0 > nh + 0.05:
                        st = "stairs" if (t == "stairs" or grid[nz, nx] == "stairs") else "cliff"
                        if side == "S":
                            sc.add_quad((x, h0, z + 1), (x + 1, h0, z + 1), (x + 1, nh, z + 1), (x, nh, z + 1), st, 1, max(1, h0 - nh), 0.85)
                        elif side == "E":
                            sc.add_quad((x + 1, h0, z + 1), (x + 1, h0, z), (x + 1, nh, z), (x + 1, nh, z + 1), st, 1, max(1, h0 - nh), 0.92)
                        elif side == "W":
                            sc.add_quad((x, h0, z), (x, h0, z + 1), (x, nh, z + 1), (x, nh, z), st, 1, max(1, h0 - nh), 0.76)

    # NW Northern Plains Stone Fortress Gate Archway!
    sc.add_box(2.5, 0.0, 0.4, 9.5, 4.2, 2.0, "gate_stone", "gate_stone", "gate_stone", uv_scale=0.6)
    sc.add_quad((4.5, 3.2, 2.04), (7.5, 3.2, 2.04), (7.5, 0.0, 2.04), (4.5, 0.0, 2.04), "gate_arch", 1, 1, 1.0)

    # NE Elevated Village Library Building + BIG Grand Stone-Framed Double Doors!
    sc.add_box(17.0, 2.0, 2.0, 27.0, 6.2, 5.8, "roof", "brick", "brick", uv_scale=0.55)
    sc.add_box(19.4, 6.2, 2.3, 24.6, 7.8, 5.5, "roof", "brick", "brick", uv_scale=0.55)
    # Projecting stone portico + BIG Double Door (x=20.2..23.8, y=2.0..5.4!)
    sc.add_box(19.7, 2.0, 5.72, 20.2, 5.6, 6.2, "gate_stone", "gate_stone", "gate_stone", uv_scale=0.6)
    sc.add_box(23.8, 2.0, 5.72, 24.3, 5.6, 6.2, "gate_stone", "gate_stone", "gate_stone", uv_scale=0.6)
    sc.add_box(19.6, 5.4, 5.72, 24.4, 6.05, 6.28, "gate_stone", "gate_stone", "gate_stone", uv_scale=0.6)
    sc.add_quad((20.2, 5.4, 5.86), (22.0, 5.4, 5.86), (22.0, 2.0, 5.86), (20.2, 2.0, 5.86), "big_door", 1, 1, 1.0)
    sc.add_quad((22.0, 5.4, 5.86), (23.8, 5.4, 5.86), (23.8, 2.0, 5.86), (22.0, 2.0, 5.86), "big_door", 1, 1, 1.0)
    for ax in (17.9, 25.2):
        sc.add_quad((ax, 4.4, 5.84), (ax + 1.0, 4.4, 5.84), (ax + 1.0, 2.4, 5.84), (ax, 2.4, 5.84), "lib_ext_win", 1, 1, 1.0)

    # Ruined Terracotta Brick Archway Colonnade around Fountain
    for px, pz, ph in ((4.0, 12.0, 4.4), (4.0, 15.0, 4.4), (4.0, 18.0, 3.6), (7.0, 11.0, 3.8), (10.0, 11.0, 3.2)):
        sc.add_box(px, 0.0, pz, px + 0.95, ph, pz + 0.95, "brick", "brick", "brick", uv_scale=0.6)
    sc.add_box(4.0, 3.85, 12.0, 4.95, 4.65, 16.0, "brick", "brick", "brick", uv_scale=0.6)
    sc.add_box(4.0, 3.25, 15.8, 4.95, 3.9, 18.95, "brick", "brick", "brick", uv_scale=0.6)
    sc.add_box(4.0, 3.3, 11.0, 10.95, 4.05, 11.95, "brick", "brick", "brick", uv_scale=0.6)

    # Real Platinum Stone Fountain (bm_55/c1_fun1 & c1_fun2!)
    sc.add_box(5.8, 0.0, 13.8, 10.2, 0.58, 14.2, "fount_stone", "fount_stone", "fount_stone")
    sc.add_box(5.8, 0.0, 17.8, 10.2, 0.58, 18.2, "fount_stone", "fount_stone", "fount_stone")
    sc.add_box(5.8, 0.0, 14.2, 6.2, 0.58, 17.8, "fount_stone", "fount_stone", "fount_stone")
    sc.add_box(9.8, 0.0, 14.2, 10.2, 0.58, 17.8, "fount_stone", "fount_stone", "fount_stone")
    sc.add_box(7.5, 0.4, 15.5, 8.5, 1.9, 16.5, "fount_stone", "fount_stone", "fount_stone")
    sc.add_box(7.1, 1.4, 15.1, 8.9, 1.65, 16.9, "fount_stone", "fount_stone", "fount_stone")
    sc.add_box(7.7, 1.9, 15.7, 8.3, 2.5, 16.3, "water", "water", "water")

    # Lunar Tear Stone Pedestal in SE Shrine
    sc.add_box(26.2, 1.0, 26.2, 27.6, 1.65, 27.6, "gate_stone", "gate_stone", "gate_stone")

    # Real Platinum Sinnoh Trees (map_06/conttree_t billboarded crowns on dark trunks!)
    for tx, tz in TREES:
        th = float(elev[tz, tx])
        sc.add_billboard(tx + 0.5, th, tz + 0.5, tex["tree_spr"], world_w=2.1, world_h=2.5, z_bias=0.2)

    # Devola beside the Fountain Plaza (and Popola in her 2F Library Office — canonical NieR: Replicant!)
    dev_spr = load_npc_idle_down(os.path.join(CUSTOM_SPRITES, "devola_popola", "devola_overworld_sheet_32x32.png"))
    sc.add_billboard(11.6, 0.0, 16.2, dev_spr, world_w=1.55, world_h=1.55)

    sc.export_obj(out_dir, name)
    with open(os.path.join(out_dir, f"{name}_spec.json"), "w") as jf:
        json.dump({
            "name": "Replicant Village",
            "entrance": {"name": "Northern Plains Gate (NW)", "tiles": [[5, 2], [6, 2]]},
            "library_warp": {"tiles": [[21, 6], [22, 6]], "dest": "replicant_library"},
            "npcs": [{"id": "devola", "tile": [11, 16], "note": "Singing/waiting by fountain plaza; Popola is in 2F Library Office"}],
            "static_encounters": [{"id": "chlorinated_gallade", "tile": [27, 27], "level": 70}],
        }, jf, indent=2)

    hero = sc.render(768, 432, cam_pos=(16.0, 23.0, 42.5), target=(15.5, 1.5, 14.8), fov_deg=35,
                     bg_top=(86, 152, 224), bg_bot=(186, 222, 246))
    gameplay = sc.render(480, 270, cam_pos=(11.8, 9.2, 26.8), target=(12.2, 1.2, 14.5), fov_deg=34,
                         bg_top=(86, 152, 224), bg_bot=(186, 222, 246))
    bp = draw_blueprint(grid, per, [
        (6.0, 2.5, "Gate", (255, 210, 80)),
        (11.6, 16.2, "Devola", (196, 68, 86)),
        (26.9, 26.9, "Gallade", (248, 248, 255)),
    ], size=448)
    return hero, gameplay, bp, out_dir


# =============================================================================
# MAP 3: REPLICANT LIBRARY (Canonical NieR: Replicant Floor Plan + Real Platinum Assets!)
#   1F: Open grand hall, bookshelves on W/E walls, heavy rear basement double doors at North!
#   Stairs: Twin symmetrical stairwells (W & E) climbing to wraparound 2F Mezzanine Balcony!
#   2F: Popola's Office on the RIGHT (NE), Trophy/Archive Room on the LEFT (NW)!
# =============================================================================
def build_replicant_library(tex):
    name = "replicant_library"
    out_dir = os.path.join(OUT_MAPS, name)
    os.makedirs(out_dir, exist_ok=True)

    W, H = 18, 16
    grid = np.full((H, W), "lib_floor", dtype=object)
    per = np.full((H, W), ATTR_WALK, dtype=np.uint16)
    elev = np.zeros((H, W), dtype=np.float32)

    grid[0, :] = "lib_wall"; per[0, :] = ATTR_SOLID
    grid[:, 0] = "lib_wall"; per[:, 0] = ATTR_SOLID
    grid[:, W - 1] = "lib_wall"; per[:, W - 1] = ATTR_SOLID
    grid[H - 1, :] = "lib_wall"; per[H - 1, :] = ATTR_SOLID

    # === 1F GROUND FLOOR (OPEN GRAND HALL — NO FRONT DESK BLOCKING CENTER!) ===
    grid[H - 2, 8:10] = "warp_mat"; per[H - 2, 8:10] = ATTR_WARP_MAT   # Big south front doors exit!
    grid[5:14, 8:10] = "lib_carpet"                                     # Crimson carpet runner straight to rear basement doors!
    grid[4, 8:10] = "big_door"; per[4, 8:10] = ATTR_SOLID              # Heavy Rear Basement Double Doors (1F North wall under balcony!)

    # 1F West & East wall bookshelves + open reading rows
    grid[8:14, 1] = "bookshelf"; per[8:14, 1] = ATTR_SOLID
    grid[8:14, 16] = "bookshelf"; per[8:14, 16] = ATTR_SOLID
    grid[10:12, 4] = "bookshelf"; per[10:12, 4] = ATTR_SOLID
    grid[10:12, 13] = "bookshelf"; per[10:12, 13] = ATTR_SOLID

    # === TWIN SYMMETRICAL STAIRWELLS (West x=2..3, East x=14..15, climbing from z=8 up to 2F balcony at z=4!) ===
    for sx in (2, 3, 14, 15):
        grid[4:8, sx] = "stairs"; per[4:8, sx] = ATTR_WALK
        elev[4, sx] = 1.8; elev[5, sx] = 1.3; elev[6, sx] = 0.8; elev[7, sx] = 0.3

    # === 2F WRAPAROUND MEZZANINE BALCONY (+2.2Y): NW Trophy Room | Central Walkway | NE Popola's Office ===
    elev[1:5, 1:17] = 2.2
    grid[1:5, 1:17] = "lib_floor2"
    grid[4, 4:14] = "lib_rail"; per[4, 4:14] = ATTR_SOLID              # Open mezzanine railing overlooking 1F!
    # Partition walls creating distinct NW Trophy Room (x=1..5) and NE Popola's Office (x=12..16)!
    grid[1:3, 6] = "lib_wall"; per[1:3, 6] = ATTR_SOLID                # Trophy Room inner divider (doorway open at z=3!)
    grid[1:3, 11] = "lib_wall"; per[1:3, 11] = ATTR_SOLID              # Popola's Office inner divider (doorway open at z=3!)
    # NW Trophy / Archive Room (left side across hall from Popola's Office!): display cabinets + records lectern!
    grid[1, 1:5] = "trophy_case"; per[1, 1:5] = ATTR_SOLID
    grid[2, 2] = "desk"; per[2, 2] = ATTR_PC_DESK                      # Ancient Records Lectern (Chlorinated Gallade clue!)
    # Central 2F Mezzanine bookshelves along north wall
    grid[1, 7:11] = "bookshelf"; per[1, 7:11] = ATTR_SOLID
    # NE Popola's Office (RIGHT side off the stairs — canonical NieR: Replicant!): Popola's study desk + bookshelves!
    grid[1, 12:17] = "bookshelf"; per[1, 12:17] = ATTR_SOLID
    grid[2, 13:16] = "desk"; per[2, 13:16] = ATTR_PC_DESK              # Popola's study desk!

    per32 = np.full((32, 32), ATTR_SOLID, dtype=np.uint16)
    per32[8:8+H, 7:7+W] = per
    write_per_binary(per32, os.path.join(out_dir, f"{name}.per"))

    sc = Scene3D(tex)
    for z in range(1, H - 1):
        for x in range(1, W - 1):
            h0 = float(elev[z, x])
            t = grid[z, x]
            ft = t if t in ("lib_carpet", "lib_floor2", "warp_mat") else ("lib_stairs" if t == "stairs" else "lib_floor")
            sc.add_quad((x, h0, z), (x + 1, h0, z), (x + 1, h0, z + 1), (x, h0, z + 1), ft, 1, 1, 1.0)
            if t == "stairs" and z + 1 < H:
                nh = float(elev[z + 1, x])
                if h0 > nh + 0.05:
                    sc.add_quad((x, h0, z + 1), (x + 1, h0, z + 1), (x + 1, nh, z + 1), (x, nh, z + 1), "lib_stairs", 1, 1, 0.80)

    # Tall Cathedral Library Walls (real Platinum map_34/hotel_03.png!)
    sc.add_box(0, 0, 0, W, 5.8, 1, "roof", "lib_wall", "lib_wall", uv_scale=0.5)
    sc.add_box(0, 0, 1, 1, 5.8, H - 1, "roof", "lib_wall", "lib_wall", uv_scale=0.5)
    sc.add_box(W - 1, 0, 1, W, 5.8, H - 1, "roof", "lib_wall", "lib_wall", uv_scale=0.5)

    # Tall Sunlit Platinum Cathedral Arched Windows (map_34/temp_01.png!) along upper north wall
    for wx in (2.5, 8.2, 14.0):
        sc.add_quad((wx, 5.4, 1.04), (wx + 1.5, 5.4, 1.04), (wx + 1.5, 2.7, 1.04), (wx, 2.7, 1.04), "sun_window", 1, 1, 1.08)

    # Under-Balcony 1F Rear Wall (z=4..5, y=0..2.2) + side landing backfills so zero black void peeks behind twin stairs!
    sc.add_box(4.0, 0.0, 4.0, 14.0, 2.2, 4.88, "lib_floor2", "lib_wall", "lib_wall", uv_scale=0.6)
    sc.add_box(1.0, 0.0, 4.0, 4.0, 2.2, 4.88, "lib_floor2", "lib_wall", "lib_wall", uv_scale=0.6)
    sc.add_box(14.0, 0.0, 4.0, 17.0, 2.2, 4.88, "lib_floor2", "lib_wall", "lib_wall", uv_scale=0.6)
    sc.add_quad((7.6, 2.05, 4.92), (9.0, 2.05, 4.92), (9.0, 0.0, 4.92), (7.6, 0.0, 4.92), "big_door", 1, 1, 0.92)
    sc.add_quad((9.0, 2.05, 4.92), (10.4, 2.05, 4.92), (10.4, 0.0, 4.92), (9.0, 0.0, 4.92), "big_door", 1, 1, 0.92)
    # 2F Wooden Balcony Railing (real Platinum map_34/temp_11.png!)
    sc.add_box(4.0, 2.2, 4.65, 14.0, 3.0, 4.9, "lib_rail", "lib_rail", "lib_rail", uv_scale=0.8)

    # 2F Office/Trophy Room Partial Partition Walls (leaves open doorways at z=3!)
    sc.add_box(6.0, 2.2, 1.0, 6.45, 4.6, 2.95, "roof", "lib_wall", "lib_wall", uv_scale=0.6)
    sc.add_box(11.55, 2.2, 1.0, 12.0, 4.6, 2.95, "roof", "lib_wall", "lib_wall", uv_scale=0.6)

    # 2F NW Trophy / Archive Room: Platinum display cases (shelf06) + ancient book lectern (book02)!
    sc.add_box(1.1, 2.2, 1.08, 5.5, 4.2, 1.85, "roof", "trophy_case", "trophy_case", uv_scale=0.7)
    sc.add_box(2.0, 2.2, 2.3, 3.2, 3.1, 3.0, "book_lect", "lib_rail", "lib_rail")

    # 2F Center North Wall Bookshelves
    sc.add_box(6.7, 2.2, 1.08, 11.3, 4.3, 1.85, "roof", "bookshelf2", "bookshelf2", uv_scale=0.7)

    # 2F NE Popola's Office (RIGHT side off stairs!): Tall shelves + Popola's book-strewn desk (table_l01) + Popola!
    sc.add_box(12.2, 2.2, 1.08, 16.9, 4.2, 1.85, "roof", "bookshelf", "bookshelf", uv_scale=0.7)
    sc.add_box(13.0, 2.2, 2.55, 15.8, 2.82, 3.25, "lib_desk", "lib_rail", "lib_rail")

    # 1F Towering Wall Bookshelves (West & East) + 2 freestanding lower aisle shelves!
    sc.add_box(1.05, 0.0, 8.2, 2.0, 3.4, 14.2, "roof", "bookshelf", "bookshelf", uv_scale=0.6)
    sc.add_box(16.0, 0.0, 8.2, 16.95, 3.4, 14.2, "roof", "bookshelf2", "bookshelf2", uv_scale=0.6)
    sc.add_box(4.0, 0.0, 10.0, 5.2, 2.6, 12.2, "roof", "bookshelf", "bookshelf", uv_scale=0.7)
    sc.add_box(12.8, 0.0, 10.0, 14.0, 2.6, 12.2, "roof", "bookshelf2", "bookshelf2", uv_scale=0.7)

    # Place Popola in her canonical 2F RIGHT-SIDE OFFICE behind her desk!
    pop_spr = load_npc_idle_down(os.path.join(CUSTOM_SPRITES, "devola_popola", "popola_overworld_sheet_32x32.png"))
    sc.add_billboard(14.4, 2.2, 2.15, pop_spr, world_w=1.55, world_h=1.55)

    sc.export_obj(out_dir, name)
    with open(os.path.join(out_dir, f"{name}_spec.json"), "w") as jf:
        json.dump({
            "name": "Replicant Library",
            "layout": "Canonical NieR: Replicant 2-story hall: 1F open hall + rear basement doors; twin stairs to 2F balcony; NE Popola's Office; NW Trophy/Archive Room",
            "npcs": [{"id": "popola", "tile": [21, 10], "floor": "2F_NE_OFFICE"}],
            "warps": [{"tiles": [[15, 22], [16, 22]], "dest": "replicant_village", "dest_tile": [21, 7]}],
        }, jf, indent=2)

    hero = sc.render(768, 432, cam_pos=(9.0, 12.4, 23.0), target=(9.0, 1.6, 6.0), fov_deg=36,
                     bg_top=(26, 22, 24), bg_bot=(46, 38, 36))
    # Vita 16:9 camera focused on Popola's 2F Office + Balcony!
    gameplay = sc.render(480, 270, cam_pos=(12.2, 7.6, 12.6), target=(12.8, 2.6, 2.6), fov_deg=35,
                         bg_top=(26, 22, 24), bg_bot=(46, 38, 36))
    bp = draw_blueprint(grid, per, [
        (14.4, 2.15, "Popola", (224, 96, 112)),
        (2.6, 2.6, "Trophy", (248, 224, 128)),
    ], size=432)
    return hero, gameplay, bp, out_dir


def main():
    tex = build_platinum_texture_bank()

    h1, g1, bp1, d1 = build_rinas_room(tex)
    compose_overview_board(
        "RINA'S ROOM (COZY 10X9 - REAL PLATINUM ASSETS)",
        "REAL PLATINUM FLOOR01, WALL01, PC_MONI_4, TV01, MA_L01, BED_H01, PLANT01 + CUSTOM RUG",
        h1, g1, bp1,
        [
            "100% REAL PLATINUM FURNITURE",
            "+ 1 SMALL CUSTOM TECH RUG",
            "COZY 10X9 SINNOH ROOM SCALE",
            "RINA: CENTER WORKSTATION",
            "PRE-E4: GIFTS LV35 PORYGON",
            "8TH GYM: IDOL BATTLE REMATCH",
            "REWARD: DUBIOUS DISC",
            "EXIT: PLATINUM D_MAT01",
        ],
        os.path.join(BRAIN, "map_overview_rinas_room.png"),
        os.path.join(d1, "map_overview_rinas_room.png"),
    )

    h2, g2, bp2, d2 = build_replicant_village(tex)
    compose_overview_board(
        "REPLICANT VILLAGE (CANONICAL NW GATE - REAL PLATINUM ASSETS)",
        "REAL PLATINUM LGREEN, NECTGR, BLUEGLAY, NEWSTEP, CRIFFP, C1_FUN, SHANA, CONTTREE_T",
        h2, g2, bp2,
        [
            "NW GATE: NORTHERN PLAINS ENTRY",
            "WEST PLAZA: FOUNTAIN + ARCHES",
            "FOUNTAIN NPC: DEVOLA",
            "NE HILL (+2Y): BIG LIB DOOR",
            "-> ENTERS REPLICANT LIBRARY",
            "2 MEADOWS: PLATINUM NECTGR",
            "- SHADE SHUPPET / LUNAR ROSELIA",
            "SE SHRINE: SHANA FLOWERS/GALLADE",
        ],
        os.path.join(BRAIN, "map_overview_replicant_village.png"),
        os.path.join(d2, "map_overview_replicant_village.png"),
    )

    h3, g3, bp3, d3 = build_replicant_library(tex)
    compose_overview_board(
        "REPLICANT LIBRARY (CANONICAL 2F OFFICE - REAL PLATINUM ASSETS)",
        "REAL PLATINUM RICH_06, HOTEL_03, RICH_08, SHELF02/03, TEMP_01, TABLE_L01, STAIR01",
        h3, g3, bp3,
        [
            "1F: OPEN GRAND HALL + SHELVES",
            "1F NORTH: SEALED BASEMENT DOOR",
            "W & E: TWIN STAIRS TO 2F",
            "2F RIGHT (NE): POPOLA'S OFFICE",
            "2F LEFT (NW): TROPHY ROOM",
            "+ ANCIENT RECORDS LECTERN",
            "SOUTH: BIG DOUBLE-DOOR EXIT",
            "100% REAL PLATINUM TEXTURES",
        ],
        os.path.join(BRAIN, "map_overview_replicant_library.png"),
        os.path.join(d3, "map_overview_replicant_library.png"),
    )


if __name__ == "__main__":
    main()
