r"""
Compile external runtime assets for Zero's Mikhail Dragon Line (SPECIES_BAGON, SPECIES_SHELGON, SPECIES_SALAMENCE, form == 1):
  - Keeps 100% official Game Freak Platinum sprites/animations (pl_pokegra.narc tiles untouched!)
  - Custom 16-color RGB555 Mikhail palettes (Drakengard 3 snowy white dragon with warm champagne-ivory
    wings/crests, platinum-silver belly plates, and golden-amber eyes; plus Shiny Angelus crimson-gold!).
  - Custom recolored 32x64 party/PC icons quantized directly to Platinum's shared icon palette 0!

Outputs under K:\Platinum Vita\assets\custom\mikhail\bin\:
  - bagon_pal_normal.nclr,     bagon_pal_shiny.nclr,     bagon_icon_tiles.ncgr
  - shelgon_pal_normal.nclr,   shelgon_pal_shiny.nclr,   shelgon_icon_tiles.ncgr
  - salamence_pal_normal.nclr, salamence_pal_shiny.nclr, salamence_icon_tiles.ncgr
"""
import os
import struct
import numpy as np
from PIL import Image, ImageDraw

ROOT = r"K:\Platinum Vita"
ASSETS_ROM = os.path.join(ROOT, "local-data", "platinum", "assets")
OUT_BIN = os.path.join(ROOT, "assets", "custom", "mikhail", "bin")
BRAIN = r"C:\Users\Sophie\.gemini\antigravity\brain\e0076fe5-d0ee-437b-9b22-05a99382bd6a"
os.makedirs(OUT_BIN, exist_ok=True)


def read_narc(path):
    with open(path, "rb") as f:
        data = f.read()
    pos = 16
    fatb = []
    fimg = 0
    while pos < len(data):
        tag = data[pos : pos + 4]
        sz = struct.unpack_from("<I", data, pos + 4)[0]
        if tag == b"BTAF":
            cnt = struct.unpack_from("<I", data, pos + 8)[0]
            fatb = [struct.unpack_from("<II", data, pos + 12 + i * 8) for i in range(cnt)]
        elif tag == b"GMIF":
            fimg = pos + 8
        pos += sz
    return [data[fimg + s : fimg + e] for s, e in fatb]


def rgb_to_rgb555(r, g, b):
    return ((r >> 3) & 31) | (((g >> 3) & 31) << 5) | (((b >> 3) & 31) << 10)


def rgb555_to_rgb(v):
    return ((v & 31) * 255 // 31, ((v >> 5) & 31) * 255 // 31, ((v >> 10) & 31) * 255 // 31)


def pack_pal16(cols):
    return b"".join(struct.pack("<H", rgb_to_rgb555(*c)) for c in cols[:16])


def decrypt_pt(raw):
    arr = list(struct.unpack("<3200H", raw))
    seed = arr[0]
    for i in range(3200):
        arr[i] ^= seed & 0xFFFF
        seed = (seed * 0x41C64E6D + 0x6073) & 0xFFFFFFFF
    return struct.pack("<3200H", *arr)


def decode_sprite_rgba(ncgr, pal_cols):
    raw = decrypt_pt(ncgr[48 : 48 + 6400])
    im = Image.new("RGBA", (80, 80), (0, 0, 0, 0))
    for y in range(80):
        for x in range(40):
            b = raw[y * 80 + x]
            i0, i1 = b & 0xF, (b >> 4) & 0xF
            if i0:
                im.putpixel((x * 2, y), pal_cols[i0] + (255,))
            if i1:
                im.putpixel((x * 2 + 1, y), pal_cols[i1] + (255,))
    return im


def decode_icon_4bpp(ncgr):
    arr = np.zeros((64, 32), dtype=np.uint8)
    off = 48
    for ty in range(8):
        for tx in range(4):
            for py in range(8):
                for px in range(0, 8, 2):
                    b = ncgr[off + py * 4 + (px >> 1)]
                    arr[ty * 8 + py, tx * 8 + px] = b & 0xF
                    arr[ty * 8 + py, tx * 8 + px + 1] = (b >> 4) & 0xF
            off += 32
    return arr


def encode_icon_4bpp(arr):
    out = bytearray()
    for ty in range(8):
        for tx in range(4):
            for py in range(8):
                for px in range(0, 8, 2):
                    p0 = int(arr[ty * 8 + py, tx * 8 + px]) & 0xF
                    p1 = int(arr[ty * 8 + py, tx * 8 + px + 1]) & 0xF
                    out.append(p0 | (p1 << 4))
    return bytes(out)


# =============================================================================
# Hand-tuned 16-color RGB555 Palettes — Drakengard 3 Mikhail (Snow-White Dragon)
# =============================================================================
# Bagon (#371) original layout:
#   [1..4]:  blue body scales -> Pure snow-white / cool pearl scales
#   [5..7]:  yellow belly/jaw -> Warm champagne-ivory belly plates
#   [8..9]:  orange eyes/mouth -> Luminous Mikhail golden-amber eyes
#   [10..14]: gray head ridge -> Soft warm alabaster / pale-gold horn plates
#   [15]:    dark outline -> Crisp deep slate-black
PAL_BAGON_MIKHAIL = [
    (200, 232, 160),  # 0: transparent
    (96, 104, 124),   # 1: cool pearl deep crease/outline
    (184, 192, 208),  # 2: silver-white shadow (brightened so back sprite stays crisp snow-white!)
    (224, 232, 240),  # 3: snow-white mid body
    (248, 248, 255),  # 4: pure snow-white highlight
    (144, 120, 80),   # 5: warm champagne belly dark
    (200, 176, 128),  # 6: warm champagne belly mid
    (240, 224, 176),  # 7: pale ivory-gold belly light
    (184, 120, 24),   # 8: Mikhail golden-amber eye shadow
    (248, 200, 48),   # 9: Mikhail bright gold eye
    (136, 120, 96),   # 10: alabaster-gold horn ridge dark
    (192, 176, 144),  # 11: alabaster-gold horn ridge shadow
    (224, 212, 184),  # 12: alabaster-gold horn ridge mid
    (248, 240, 216),  # 13: alabaster-gold horn ridge light
    (255, 255, 255),  # 14: crisp specular white
    (24, 24, 32),     # 15: crisp Gen 4 dark outline
]

# Shiny Bagon: Drakengard 1 Angelus (Crimson-Red scales + obsidian-gold ridge)
PAL_BAGON_SHINY = [
    (200, 232, 160),
    (72, 16, 24),
    (128, 24, 40),
    (184, 40, 56),
    (232, 72, 80),
    (136, 96, 40),
    (192, 144, 64),
    (240, 200, 96),
    (184, 136, 24),
    (248, 216, 64),
    (48, 40, 48),
    (80, 72, 80),
    (120, 112, 120),
    (160, 152, 160),
    (248, 240, 224),
    (24, 16, 24),
]

# Shelgon (#372) original layout:
#   [1..3]:  dark brown inner legs/body -> Soft silver-slate inner body
#   [5..7]:  orange inner accents -> Warm antique gold accents
#   [8..12]: gray outer shell -> Pure snow-white & warm alabaster dragon shell
#   [13]:    black outline
#   [14..15]: yellow eyes -> Mikhail glowing golden-amber eyes
PAL_SHELGON_MIKHAIL = [
    (184, 216, 144),  # 0: transparent
    (72, 72, 88),     # 1: inner body dark
    (112, 112, 128),  # 2: inner body mid
    (152, 152, 168),  # 3: inner body light
    (248, 0, 248),    # 4: unused
    (144, 112, 64),   # 5: warm gold accent dark
    (200, 168, 104),  # 6: warm gold accent mid
    (240, 216, 152),  # 7: warm gold accent light
    (96, 104, 120),   # 8: pearl shell deepest crease
    (144, 152, 168),  # 9: pearl shell shadow
    (192, 200, 216),  # 10: pearl shell mid-shadow
    (224, 232, 240),  # 11: snow-white shell mid
    (248, 248, 255),  # 12: snow-white shell highlight
    (24, 24, 32),     # 13: dark outline
    (208, 152, 32),   # 14: Mikhail gold eye shadow
    (255, 224, 64),   # 15: Mikhail bright gold eye
]

PAL_SHELGON_SHINY = [
    (184, 216, 144),
    (40, 24, 32),
    (72, 48, 56),
    (104, 72, 80),
    (248, 0, 248),
    (128, 88, 32),
    (192, 144, 56),
    (240, 200, 96),
    (64, 16, 24),
    (112, 24, 36),
    (160, 36, 48),
    (208, 56, 68),
    (240, 96, 104),
    (24, 16, 24),
    (208, 160, 32),
    (255, 224, 72),
]

# Salamence (#373) original layout:
#   [1..4]:  blue scales (head, neck, body, tail, legs) -> Pure Snow-White / Cool Pearl scales!
#   [5..9]:  red wings, brow crests, belly/chest bands -> Warm Ivory / Champagne-Gold Mikhail wings & horns!
#   [10..13]: gray/white armored belly plates & sclera -> Soft Platinum-Silver belly & pure white highlight
#   [14]:    unused yellow
#   [15]:    dark outline
PAL_SALAMENCE_MIKHAIL = [
    (176, 224, 96),   # 0: transparent
    (80, 88, 112),    # 1: cool pearl scale deep outline/crease
    (136, 144, 168),  # 2: silver-pearl scale shadow
    (208, 216, 232),  # 3: snow-white scale mid
    (248, 248, 255),  # 4: pure snow-white scale highlight
    (120, 96, 64),    # 5: warm antique-gold wing/crest outline
    (168, 136, 88),   # 6: warm champagne-gold wing deep shadow
    (208, 176, 112),  # 7: champagne-gold wing mid (gives Mikhail's golden glow & eye pop!)
    (232, 208, 152),  # 8: pale ivory-gold wing light
    (255, 240, 200),  # 9: luminous warm white-gold highlight
    (112, 120, 136),  # 10: platinum belly plate shadow
    (168, 176, 192),  # 11: platinum belly plate mid
    (216, 224, 232),  # 12: platinum belly plate light
    (255, 255, 255),  # 13: pure white fangs/claws/eye highlight
    (248, 216, 48),   # 14: gold
    (24, 24, 32),     # 15: crisp dark outline
]

# Shiny Salamence: Drakengard 1 Angelus (Deep Crimson-Red scales, Obsidian-Charcoal wings, Gold trim)
PAL_SALAMENCE_SHINY = [
    (176, 224, 96),
    (72, 16, 24),
    (128, 24, 36),
    (184, 40, 52),
    (232, 72, 80),
    (40, 32, 48),
    (72, 64, 80),
    (112, 96, 112),
    (152, 128, 136),
    (216, 184, 136),
    (120, 96, 48),
    (176, 144, 72),
    (224, 192, 104),
    (255, 248, 224),
    (248, 216, 48),
    (24, 16, 24),
]

# Shared Platinum Icon Palette 0 (pl_poke_icon[0]):
#  2=(189,189,189) silver, 3=(255,255,255) white, 4=(189,164,65) gold-dark, 5=(246,246,41) gold-bright,
#  12=(164,197,255) ice-pearl, 14=(98,98,90) dark-gray, 15=(65,65,65) outline
def recolor_icon_to_mikhail(icon_ncgr_orig, src_pal_rgb, pal0_rgb):
    arr = decode_icon_4bpp(icon_ncgr_orig)
    out = np.zeros_like(arr)
    for y in range(64):
        for x in range(32):
            v = int(arr[y, x])
            if v == 0:
                continue
            r, g, b = src_pal_rgb[v]
            # Preserve dark outlines (very low luminance) -> pal0[15] (65,65,65)
            lum = 0.299 * r + 0.587 * g + 0.114 * b
            if lum < 75:
                out[y, x] = 15
            elif lum < 110 and abs(r - b) < 25:
                out[y, x] = 14
            # Red/Orange wings or eyes -> warm champagne/gold (pal0[4] or pal0[5])
            elif r > g + 35 and r > b + 35:
                out[y, x] = 4 if lum < 150 else 5
            # Yellow belly/eyes -> pal0[4]/pal0[5]
            elif r > 170 and g > 150 and b < 110:
                out[y, x] = 5 if lum > 190 else 4
            # Blue scales -> crisp snow-white / pearl-silver (pal0[3] highlight, pal0[2] mid, pal0[12] cool tint)
            elif b > r + 20:
                if lum > 155:
                    out[y, x] = 3
                elif lum > 115:
                    out[y, x] = 2
                else:
                    out[y, x] = 14
            # Neutral grays/whites -> bright white/silver
            else:
                if lum > 195:
                    out[y, x] = 3
                elif lum > 140:
                    out[y, x] = 2
                else:
                    out[y, x] = 14
    res = bytearray(icon_ncgr_orig)
    res[48:] = encode_icon_4bpp(out)
    return bytes(res), out


def main():
    pokegra = read_narc(os.path.join(ASSETS_ROM, "poketool", "pokegra", "pl_pokegra.narc"))
    poke_icon = read_narc(os.path.join(ASSETS_ROM, "poketool", "icongra", "pl_poke_icon.narc"))
    shared_pals = [
        [rgb555_to_rgb(struct.unpack_from("<H", poke_icon[0], 40 + p * 32 + i * 2)[0]) for i in range(16)]
        for p in range(3)
    ]

    # Icon palette index for Bagon(371)=2, Shelgon(372)=2, Salamence(373)=0 in vanilla Platinum
    specs = [
        (371, "bagon",     PAL_BAGON_MIKHAIL,     PAL_BAGON_SHINY,     2),
        (372, "shelgon",   PAL_SHELGON_MIKHAIL,   PAL_SHELGON_SHINY,   2),
        (373, "salamence", PAL_SALAMENCE_MIKHAIL, PAL_SALAMENCE_SHINY, 0),
    ]

    # Build visual comparison showcase: Vanilla | Mikhail (Normal) | Shiny (Angelus) + Back + Icon!
    canvas = Image.new("RGBA", (1180, 620), (24, 28, 40, 255))
    draw = ImageDraw.Draw(canvas)
    draw.text((20, 14), "MIKHAIL DRAGON LINE (Drakengard 3 Colorway — 100% Native Platinum Tiles + Custom Palettes & Icons)", fill=(230, 240, 255, 255))

    headers = ["Vanilla Platinum", "Mikhail (Front)", "Mikhail (Back)", "Shiny (Angelus)", "Party Icon"]
    col_xs = [140, 340, 540, 740, 960]
    for hx, htxt in zip(col_xs, headers):
        draw.text((hx + 16, 44), htxt, fill=(175, 205, 245, 255))

    for row_i, (sp, slug, pal_m, pal_s, orig_ico_pal) in enumerate(specs):
        base = sp * 6
        nclr_norm = bytearray(pokegra[base + 4])
        nclr_shiny = bytearray(pokegra[base + 5])
        orig_pal = [rgb555_to_rgb(struct.unpack_from("<H", nclr_norm, 40 + i * 2)[0]) for i in range(16)]

        nclr_norm[40:72] = pack_pal16(pal_m)
        nclr_shiny[40:72] = pack_pal16(pal_s)

        ico_bytes, ico_arr = recolor_icon_to_mikhail(poke_icon[sp + 7], shared_pals[orig_ico_pal], shared_pals[0])

        for fn, data in {
            f"{slug}_pal_normal.nclr": bytes(nclr_norm),
            f"{slug}_pal_shiny.nclr": bytes(nclr_shiny),
            f"{slug}_icon_tiles.ncgr": ico_bytes,
        }.items():
            p = os.path.join(OUT_BIN, fn)
            with open(p, "wb") as f:
                f.write(data)
            print(f"Wrote {p} ({len(data)} B)")

        # Render showcase row (2x nearest)
        y = 74 + row_i * 176
        draw.text((20, y + 72), f"{slug.title()} (#{sp})", fill=(235, 242, 255, 255))
        front_ncgr = pokegra[base + 3]
        back_ncgr = pokegra[base + 1]

        im_van = decode_sprite_rgba(front_ncgr, orig_pal)
        im_mf = decode_sprite_rgba(front_ncgr, pal_m)
        im_mb = decode_sprite_rgba(back_ncgr, pal_m)
        im_sh = decode_sprite_rgba(front_ncgr, pal_s)

        # Render icon frame 0 using Platinum shared pal 0
        im_ico = Image.new("RGBA", (32, 32), (0, 0, 0, 0))
        for iy in range(32):
            for ix in range(32):
                v = int(ico_arr[iy, ix])
                if v:
                    im_ico.putpixel((ix, iy), shared_pals[0][v] + (255,))

        for ci, im in enumerate([im_van, im_mf, im_mb, im_sh]):
            px = col_xs[ci]
            bg_c = (232, 238, 248, 255) if ci in (1, 2) else (44, 52, 68, 255)
            draw.rectangle([px, y, px + 168, y + 164], fill=bg_c, outline=(85, 108, 144, 255), width=2 if ci == 1 else 1)
            canvas.alpha_composite(im.resize((160, 160), Image.NEAREST), (px + 4, y + 2))

        ix0 = col_xs[4]
        draw.rectangle([ix0, y + 24, ix0 + 112, y + 136], fill=(232, 238, 248, 255), outline=(85, 108, 144, 255))
        canvas.alpha_composite(im_ico.resize((96, 96), Image.NEAREST), (ix0 + 8, y + 32))

    out_prev = os.path.join(BRAIN, "mikhail_dragon_line_preview_v2.png")
    canvas.save(out_prev)
    print("Saved preview:", out_prev)


if __name__ == "__main__":
    main()
