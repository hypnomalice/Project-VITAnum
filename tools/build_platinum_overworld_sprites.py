"""
Project VITAnum — Native Gen 4 Pokemon Platinum Overworld Sprite Builder (v5)
Built on Game Freak's cleanest anime-bob template (106_leader2 / Gardenia — zero mushroom
dome, zero egg head, zero Maylene UFO spikes!):
  - Rina Tennoji (NO BOARD — shy pre-battle look):
      Soft pastel sakura-pink chin-length bob with neat layered bangs framing her cute shy
      face (pale slate-blue Platinum eyes + tiny pink cheek blush, NO white mask/board!),
      delicate single-pixel curved ahoge, warm beige Nijigasaki cardigan, blue pleated skirt!
  - Devola & Popola (NieR: Replicant Dark Robes):
      Sculpted shoulder-length wavy/layered hair falling cleanly past their cheeks onto their
      black bolero capelet & back (zero round helmet/bell!), in true NieR: Replicant rich
      muted crimson-auburn / rose-chestnut hair — Devola with wispy parted bangs & looser
      wavy locks, Popola with neat straight full fringe & smooth shoulder-length ends!
"""
import os
import numpy as np
from PIL import Image, ImageDraw

REFS_DIR  = r"C:\Users\Sophie\.gemini\antigravity\brain\e0076fe5-d0ee-437b-9b22-05a99382bd6a\scratch\plat_npc_refs"
NAMED_DIR = r"C:\Users\Sophie\.gemini\antigravity\brain\e0076fe5-d0ee-437b-9b22-05a99382bd6a\scratch\plat_named_refs"
SCRATCH   = r"C:\Users\Sophie\.gemini\antigravity\brain\e0076fe5-d0ee-437b-9b22-05a99382bd6a\scratch"
CUSTOM    = r"K:\Platinum Vita\assets\custom"


def snap_rgb555(rgb):
    return tuple((c & 0xF8) | ((c & 0xF8) >> 5) for c in rgb)


def save_4bpp_sheet(idx_sheet: np.ndarray, pal_rgb16: list, out_path: str):
    assert idx_sheet.shape == (128, 96), f"Bad shape {idx_sheet.shape}"
    assert int(idx_sheet.max()) < 16
    im = Image.fromarray(idx_sheet.astype(np.uint8), mode="P")
    flat_pal = []
    for i in range(16):
        rgb = snap_rgb555(pal_rgb16[i]) if i < len(pal_rgb16) else (0, 0, 0)
        flat_pal.extend(rgb)
    flat_pal.extend([0] * (768 - len(flat_pal)))
    im.putpalette(flat_pal)
    im.info["transparency"] = 0
    os.makedirs(os.path.dirname(out_path), exist_ok=True)
    im.save(out_path, transparency=0)
    return im


def load_rgba(directory, name):
    return np.array(Image.open(os.path.join(directory, name)).convert("RGBA"))


def paint_grid_patch(tile, y0, x0, lines, char_to_idx):
    for dy, row in enumerate(lines):
        for dx, ch in enumerate(row):
            if ch == ".":
                continue
            yy, xx = y0 + dy, x0 + dx
            if 0 <= yy < 32 and 0 <= xx < 32:
                tile[yy, xx] = 0 if ch == "_" else char_to_idx[ch]


# Exact 12 RGB colors of 106_leader2.png (Gardenia):
# (0,0,0)=black outline/pupil, (57,49,49)=dark inner/hair shadow, (90,74,49)=hair crown outline,
# (65,90,49)=outfit dark green, (123,65,65)=skin border/shoes, (156,106,49)=hair shadow,
# (82,148,49)=outfit bright green, (222,139,49)=hair main mid/hi, (222,156,115)=skin shade,
# (172,172,222)=eye sclera, (255,213,189)=skin light, (238,238,255)=eye glint


# =============================================================================
# 1. RINA TENNOJI (Pre-Battle Shy, NO BOARD) — Clean Pastel-Pink Chin Bob!
# =============================================================================
def build_rina():
    ref = load_rgba(NAMED_DIR, "106_leader2.png")
    pal = [
        (0, 0, 0),        # 0: transparent
        (16, 16, 24),     # 1: crisp Platinum near-black outline
        (132, 68, 96),    # 2: soft rose-plum hair crown outline
        (196, 114, 148),  # 3: Rina pastel pink hair shadow
        (240, 164, 194),  # 4: Rina true soft pastel sakura-pink base!
        (255, 214, 232),  # 5: airy pastel cotton-candy pink crown highlight!
        (255, 222, 206),  # 6: fair skin light
        (220, 162, 136),  # 7: fair skin shade
        (244, 244, 252),  # 8: eye glint & white inner shirt collar
        (140, 164, 204),  # 9: Rina's pale cool slate-blue eyes!
        (132, 96, 64),    # 10 (A): Nijigasaki beige cardigan dark & brown loafers
        (204, 168, 126),  # 11 (B): Nijigasaki warm beige cardigan mid
        (240, 214, 172),  # 12 (C): beige cardigan highlight
        (68, 108, 184),   # 13 (D): Nijigasaki blue pleated skirt mid
        (40, 66, 124),    # 14 (E): blue pleated skirt dark pleats / navy socks
        (248, 148, 176),  # 15 (F): subtle shy rosy cheek blush!
    ]

    head_cmap = {
        (0, 0, 0): 1,
        (90, 74, 49): 2,      # hair crown outline
        (57, 49, 49): 3,      # lower hair/bang dark shadow
        (156, 106, 49): 3,    # hair shadow
        (222, 139, 49): 4,    # hair base (crown shine band added below!)
        (123, 65, 65): 7,     # face/chin outline
        (222, 156, 115): 7,   # skin shade
        (255, 213, 189): 6,   # skin light
        (172, 172, 222): 9,   # Rina's pale gray-blue eyes!
        (238, 238, 255): 8,   # eye white glint
        (65, 90, 49): 3,
        (82, 148, 49): 4,
    }
    body_cmap = {
        (0, 0, 0): 1,
        (90, 74, 49): 10,     # cardigan shadow
        (57, 49, 49): 10,     # dark folds
        (156, 106, 49): 11,   # cardigan mid
        (222, 139, 49): 12,   # cardigan highlight
        (65, 90, 49): 14,     # blue skirt dark
        (82, 148, 49): 13,    # blue skirt mid
        (123, 65, 65): 10,    # brown loafers / warm dark contour
        (222, 156, 115): 7,   # skin shade (hands)
        (255, 213, 189): 6,   # skin light (hands)
        (172, 172, 222): 13,  # pleated skirt accent
        (238, 238, 255): 8,   # white shirt collar
    }

    sheet = np.zeros((128, 96), dtype=np.uint8)
    for row in range(4):
        for col in range(3):
            bob = -1 if col != 1 else 0
            tr = ref[row*32:(row+1)*32, col*32:(col+1)*32]
            t = sheet[row*32:(row+1)*32, col*32:(col+1)*32]
            for y in range(32):
                cm = head_cmap if y <= 21 + bob else body_cmap
                for x in range(32):
                    if tr[y, x, 3] < 128:
                        continue
                    rgb = (int(tr[y, x, 0]), int(tr[y, x, 1]), int(tr[y, x, 2]))
                    t[y, x] = cm.get(rgb, 1)

            # Add silky pastel-pink Platinum highlight band across crown (y=9..11)!
            for y, xs in [(9 + bob, range(11, 21)), (10 + bob, [10, 11, 12, 13, 18, 19, 20, 21]), (11 + bob, [10, 11, 20, 21])]:
                for x in xs:
                    if 0 <= y < 32 and t[y, x] == 4:
                        t[y, x] = 5

            # Delicate, thin curved Rina ahoge (NOT a round cherry — crisp thin curving strand!)
            paint_grid_patch(t, 4 + bob, 14, [
                "..22.",
                ".254_",
                "..2__",
            ], {"2":2, "4":4, "5":5})

            if row == 0:  # DOWN: Cute shy Rina face (NO BOARD!) + clean pastel-pink bob + cardigan + blue skirt!
                # Clean neat straight-ish bangs skimming softly over her brow (y=15..17)
                paint_grid_patch(t, 15 + bob, 10, [
                    ".4444444444.",
                    ".3444344443.",
                    ".3336336333.",
                ], {"3":3, "4":4, "6":6})
                # Soft shy blush pixels under her pale gray-blue Platinum eyes (y=20)!
                t[20 + bob, 12] = 15
                t[20 + bob, 19] = 15
                # Soft chin-length bob side framing hanging cleanly to jaw (y=18..20)
                t[19 + bob, 8] = 1; t[19 + bob, 9] = 3; t[19 + bob, 22] = 3; t[19 + bob, 23] = 1
                t[20 + bob, 9] = 1; t[20 + bob, 10] = 3; t[20 + bob, 21] = 3; t[20 + bob, 22] = 1
                # Warm Nijigasaki beige cardigan + white shirt collar (center torso only so walk limbs stay animated!)
                paint_grid_patch(t, 22 + bob, 10, [
                    ".1AB8888BA1.",
                    ".1CBB88BBC1.",
                    ".1CBBAABBC1.",
                    "..1ABBBBA1..",
                ], {"1":1, "8":8, "A":10, "B":11, "C":12})
                # Crisp pleated Nijigasaki blue skirt (y=26..27)!
                for y in range(26 + bob, 28 + bob):
                    for x in range(10, 22):
                        if t[y, x] not in (0, 1, 6, 7):
                            t[y, x] = 13 if ((x % 2) == 0) else 14

            elif row == 1:  # UP: Clean pastel-pink bob back + warm beige cardigan + pleated blue skirt!
                for y in range(22 + bob, 26 + bob):
                    for x in range(9, 23):
                        if t[y, x] not in (0, 1, 2, 3, 4, 5, 6, 7):
                            t[y, x] = 12 if y <= 23 + bob else 11
                for y in range(25 + bob, 28 + bob):
                    for x in range(10, 22):
                        if t[y, x] not in (0, 1, 6, 7):
                            t[y, x] = 13 if ((x % 2) == 0) else 14

            else:  # LEFT & RIGHT: Clean bob profile (NO board!) + shy cheek + cardigan + pleated skirt!
                for y in range(22 + bob, 26 + bob):
                    for x in range(10, 22):
                        if t[y, x] not in (0, 1, 2, 3, 4, 5, 6, 7):
                            t[y, x] = 12 if y <= 23 + bob else 11
                for y in range(25 + bob, 28 + bob):
                    for x in range(10, 22):
                        if t[y, x] not in (0, 1, 6, 7):
                            t[y, x] = 13 if ((x % 2) == 0) else 14

    out_path = os.path.join(CUSTOM, "rina", "rina_shy_overworld_sheet_32x32.png")
    save_4bpp_sheet(sheet, pal, out_path)
    return sheet, pal, out_path


# =============================================================================
# 2 & 3. DEVOLA & POPOLA — Sculpted Wavy Shoulder-Length Layered NieR Hair!
#        Built on 106_leader2 (zero egg/bell dome!) with custom shoulder-draped
#        layered locks falling to y=23 in true NieR: Replicant crimson-auburn!
# =============================================================================
def build_nier_twin(is_devola: bool):
    ref = load_rgba(NAMED_DIR, "106_leader2.png")
    if is_devola:
        # Devola: iconic NieR: Replicant warm deep rose-auburn / crimson-chestnut red (not dull mud, not bright orange!)
        pal = [
            (0, 0, 0),        # 0: transparent
            (16, 16, 24),     # 1: crisp Platinum near-black outer outline & pupil
            (74, 24, 34),     # 2: deep crimson-auburn crown outline
            (122, 42, 52),    # 3: NieR rose-auburn hair shadow
            (166, 68, 76),    # 4: Devola signature deep rose-red/auburn hair mid!
            (208, 108, 114),  # 5: soft rose-auburn silky crown highlight!
            (255, 222, 206),  # 6: pale NieR skin light
            (216, 158, 138),  # 7: pale skin shade
            (244, 244, 252),  # 8: eye glint & ivory bodice trim
            (144, 154, 180),  # 9: soft Platinum eye sclera tint
            (34, 34, 44),     # 10 (A): charcoal-black bolero capelet & sleeves dark
            (72, 72, 90),     # 11 (B): charcoal capelet fold highlight
            (76, 18, 32),     # 12 (C): deep burgundy Replicant robe dark
            (136, 36, 54),    # 13 (D): burgundy Replicant robe mid
            (176, 58, 78),    # 14 (E): burgundy robe highlight
            (188, 172, 150),  # 15 (F): warm ivory/gold clasp & trim
        ]
    else:
        # Popola: matching rich deep wine-auburn / rose-chestnut (slightly deeper & calmer than Devola)
        pal = [
            (0, 0, 0),        # 0: transparent
            (16, 16, 24),     # 1: crisp Platinum near-black outer outline & pupil
            (64, 20, 32),     # 2: deep wine-auburn crown outline
            (110, 36, 48),    # 3: Popola auburn hair shadow
            (152, 60, 70),    # 4: Popola signature deep crimson-auburn hair mid!
            (194, 98, 106),   # 5: smooth rose-auburn crown highlight!
            (255, 222, 206),  # 6: pale NieR skin light
            (216, 158, 138),  # 7: pale skin shade
            (244, 244, 252),  # 8: eye glint & ivory bodice trim
            (144, 154, 180),  # 9: soft Platinum eye sclera tint
            (32, 32, 42),     # 10 (A): charcoal-black bolero capelet dark
            (68, 68, 86),     # 11 (B): charcoal capelet fold highlight
            (72, 16, 30),     # 12 (C): deep wine-burgundy robe dark
            (128, 32, 50),    # 13 (D): wine-burgundy robe mid
            (168, 54, 74),    # 14 (E): wine-burgundy robe highlight
            (188, 172, 150),  # 15 (F): warm ivory/gold clasp & trim
        ]

    head_cmap = {
        (0, 0, 0): 1,
        (90, 74, 49): 2,      # hair crown outline
        (57, 49, 49): 3,      # hair dark/shadow
        (156, 106, 49): 3,    # hair shadow
        (222, 139, 49): 4,    # hair mid
        (123, 65, 65): 7,     # chin/skin border
        (222, 156, 115): 7,   # skin shade
        (255, 213, 189): 6,   # skin light
        (172, 172, 222): 9,   # eye sclera
        (238, 238, 255): 8,   # eye glint
        (65, 90, 49): 3,
        (82, 148, 49): 4,
    }
    body_cmap = {
        (0, 0, 0): 1,
        (90, 74, 49): 10,     # charcoal capelet dark
        (57, 49, 49): 10,     # charcoal capelet dark
        (156, 106, 49): 11,   # charcoal capelet highlight
        (222, 139, 49): 13,   # burgundy robe mid
        (65, 90, 49): 12,     # burgundy robe dark
        (82, 148, 49): 13,    # burgundy robe mid
        (123, 65, 65): 10,    # dark boots/sleeve contour
        (222, 156, 115): 7,   # arms -> turned into dark sleeves below
        (255, 213, 189): 6,   # hands
        (172, 172, 222): 15,  # trim
        (238, 238, 255): 8,
    }

    sheet = np.zeros((128, 96), dtype=np.uint8)
    for row in range(4):
        for col in range(3):
            bob = -1 if col != 1 else 0
            tr = ref[row*32:(row+1)*32, col*32:(col+1)*32]
            t = sheet[row*32:(row+1)*32, col*32:(col+1)*32]
            for y in range(32):
                cm = head_cmap if y <= 21 + bob else body_cmap
                for x in range(32):
                    if tr[y, x, 3] < 128:
                        continue
                    rgb = (int(tr[y, x, 0]), int(tr[y, x, 1]), int(tr[y, x, 2]))
                    t[y, x] = cm.get(rgb, 1)

            # Silky Platinum highlight band across hair crown (y=9..11) + gentle lower hair sheen!
            for y, xs in [(9 + bob, range(11, 21)), (10 + bob, [10, 11, 12, 13, 18, 19, 20, 21]), (11 + bob, [10, 11, 20, 21])]:
                for x in xs:
                    if 0 <= y < 32 and t[y, x] == 4:
                        t[y, x] = 5

            # Dark boots at y=28
            for y in range(27, 30):
                for x in range(8, 24):
                    if t[y, x] in (6, 7):
                        t[y, x] = 10

            if row == 0:  # DOWN: Wavy shoulder-length NieR hair falling cleanly past cheeks to y=23!
                # First paint clean black bolero capelet & crimson-burgundy bodice underneath!
                for y in range(22 + bob, 26 + bob):
                    for x in range(7, 25):
                        if t[y, x] in (6, 7):
                            if y >= 24 + bob and x in (8, 9, 22, 23):
                                t[y, x] = 6  # tiny fair hand
                            elif y <= 22 + bob:
                                t[y, x] = 11
                            else:
                                t[y, x] = 10
                paint_grid_patch(t, 22 + bob, 11, [
                    ".1BA666AB1.",
                    ".1BA686AB1.",
                    "..ACEDECCA.",
                    "..ACDFDCCA.",
                    "..1CDEDEC1.",
                ], {"1":1, "6":6, "8":8, "A":10, "B":11, "C":12, "D":13, "E":14, "F":15})

                # NOW drape Devola's or Popola's iconic medium-long layered hair locks OVER the shoulders!
                if is_devola:
                    # Devola: choppy wispy parted bangs + messy wavy layered locks falling to shoulders (y=18..23)!
                    paint_grid_patch(t, 15 + bob, 10, [
                        ".4434434434.",
                        ".3443634433.",
                        ".3366666333.",
                    ], {"3":3, "4":4, "6":6})
                    # Left & right tousled shoulder-length locks cascading over her black capelet!
                    paint_grid_patch(t, 18 + bob, 6, [
                        "1343",
                        "1453",
                        "1341",
                        ".143",
                        ".131",
                        "..1.",
                    ], {"1":1, "3":3, "4":4, "5":5})
                    paint_grid_patch(t, 18 + bob, 22, [
                        "3431",
                        "3541",
                        "1431",
                        "341.",
                        "131.",
                        ".1..",
                    ], {"1":1, "3":3, "4":4, "5":5})
                else:
                    # Popola: neat straight full brow-skimming bangs + smooth wavy shoulder-length hair (y=18..23)!
                    paint_grid_patch(t, 15 + bob, 10, [
                        ".4444444444.",
                        ".3444444443.",
                        ".3333333333.",
                    ], {"3":3, "4":4})
                    # Smooth shoulder-length locks gently curving inward onto her black capelet!
                    paint_grid_patch(t, 18 + bob, 7, [
                        "1443",
                        "1453",
                        "1343",
                        "1341",
                        ".131",
                        "..1.",
                    ], {"1":1, "3":3, "4":4, "5":5})
                    paint_grid_patch(t, 18 + bob, 21, [
                        "3441",
                        "3541",
                        "3431",
                        "1431",
                        "131.",
                        ".1..",
                    ], {"1":1, "3":3, "4":4, "5":5})

            elif row == 1:  # UP: Lush wavy shoulder-length hair cascading down the back to y=24!
                if is_devola:
                    paint_grid_patch(t, 18 + bob, 7, [
                        "134444444444444431",
                        "134544444444445431",
                        "134443444444344431",
                        ".1344344444434431.",
                        ".1334334444334331.",
                        "..11333333333311..",
                    ], {"1":1, "3":3, "4":4, "5":5})
                else:
                    paint_grid_patch(t, 18 + bob, 7, [
                        "134444444444444431",
                        "134544444444445431",
                        "134444444444444431",
                        ".1344444444444431.",
                        ".1334444444444331.",
                        "..11333333333311..",
                    ], {"1":1, "3":3, "4":4, "5":5})
                # Burgundy lower robe visible below shoulder-length hair!
                for y in range(24 + bob, 28 + bob):
                    for x in range(10, 22):
                        if t[y, x] not in (0, 1, 6, 7):
                            t[y, x] = 14 if x in range(14, 18) else (13 if x in range(12, 20) else 12)

            elif row == 2:  # LEFT: Flowing shoulder-length back hair down to y=23 + black capelet + burgundy robe!
                paint_grid_patch(t, 18 + bob, 16, [
                    "344431",
                    "345431",
                    "34431.",
                    "13431.",
                    ".131..",
                ], {"1":1, "3":3, "4":4, "5":5})
                for y in range(22 + bob, 25 + bob):
                    for x in range(9, 17):
                        if t[y, x] in (6, 7):
                            t[y, x] = 10
                for y in range(25 + bob, 28 + bob):
                    for x in range(10, 22):
                        if t[y, x] not in (0, 1, 6, 7):
                            t[y, x] = 13 if y == 25 + bob else 12

            elif row == 3:  # RIGHT: Clean mirror of LEFT!
                paint_grid_patch(t, 18 + bob, 10, [
                    "134443",
                    "134543",
                    ".13443",
                    ".13431",
                    "..131.",
                ], {"1":1, "3":3, "4":4, "5":5})
                for y in range(22 + bob, 25 + bob):
                    for x in range(15, 23):
                        if t[y, x] in (6, 7):
                            t[y, x] = 10
                for y in range(25 + bob, 28 + bob):
                    for x in range(10, 22):
                        if t[y, x] not in (0, 1, 6, 7):
                            t[y, x] = 13 if y == 25 + bob else 12

    fname = "devola_overworld_sheet_32x32.png" if is_devola else "popola_overworld_sheet_32x32.png"
    out_path = os.path.join(CUSTOM, "devola_popola", fname)
    save_4bpp_sheet(sheet, pal, out_path)
    return sheet, pal, out_path


def make_comparison_board():
    rows = [
        ("REAL: Lucas",    Image.open(os.path.join(REFS_DIR,  "90_pl_boy01c.png")).convert("RGBA")),
        ("REAL: Dawn",     Image.open(os.path.join(REFS_DIR,  "91_pl_girl01c.png")).convert("RGBA")),
        ("NEW:  Rina",     Image.open(os.path.join(CUSTOM, "rina", "rina_shy_overworld_sheet_32x32.png")).convert("RGBA")),
        ("NEW:  Devola",   Image.open(os.path.join(CUSTOM, "devola_popola", "devola_overworld_sheet_32x32.png")).convert("RGBA")),
        ("NEW:  Popola",   Image.open(os.path.join(CUSTOM, "devola_popola", "popola_overworld_sheet_32x32.png")).convert("RGBA")),
        ("REAL: Gardenia", Image.open(os.path.join(NAMED_DIR, "106_leader2.png")).convert("RGBA")),
    ]
    scale = 4
    picks = [(0,1),(0,0),(1,1),(1,0),(2,1),(2,0),(3,1),(3,0)]
    W = 130 + len(picks) * 32 * scale
    H = 28 + len(rows) * 32 * scale
    board = Image.new("RGBA", (W, H), (44, 52, 62, 255))
    draw = ImageDraw.Draw(board)
    labels = ["D-Idle", "D-Walk", "U-Idle", "U-Walk", "L-Idle", "L-Walk", "R-Idle", "R-Walk"]
    for i, lb in enumerate(labels):
        draw.text((130 + i*32*scale + 36, 8), lb, fill=(210, 220, 235, 255))
    for r, (title, sheet) in enumerate(rows):
        y0 = 28 + r * 32 * scale
        col_txt = (120, 235, 180, 255) if title.startswith("NEW") else (225, 225, 235, 255)
        draw.text((10, y0 + 50), title, fill=col_txt)
        for c, (sr, sc) in enumerate(picks):
            x0 = 130 + c * 32 * scale
            bg_c = (120, 214, 124, 255) if c < 4 else (176, 134, 92, 255)
            draw.rectangle([x0+2, y0+2, x0+32*scale-3, y0+32*scale-3], fill=bg_c)
            draw.line([x0+2, y0+29*scale, x0+32*scale-3, y0+29*scale], fill=(96, 160, 100, 255))
            crop = sheet.crop((sc*32, sr*32, (sc+1)*32, (sr+1)*32)).resize((32*scale, 32*scale), Image.Resampling.NEAREST)
            board.paste(crop, (x0, y0), crop)
    out = os.path.join(SCRATCH, "platinum_npc_comparison_v5.png")
    board.save(out)
    print("Saved comparison board:", out)
    return out


if __name__ == "__main__":
    _, _, p1 = build_rina()
    _, _, p2 = build_nier_twin(is_devola=True)
    _, _, p3 = build_nier_twin(is_devola=False)
    print("Built v5:", p1, p2, p3)
    make_comparison_board()
