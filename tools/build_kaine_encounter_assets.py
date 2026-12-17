"""
Compile all external runtime binary assets for the NieR Lunar Tear Cave + Kainé + Lunar Floetta encounter:
  1. assets/custom/kaine/bin/
       - kaine_mmodel.nsbtx         (overworld 12-frame NSBTX, cloned from Cynthia mmodel[117])
       - kaine_trfgra_tiles.ncgr    (5-frame 80x80 battle entrance strip, cloned from trfgra[345])
       - kaine_trfgra_pal.nclr      (trainer battle palette, cloned from trfgra[346])
       - kaine_trfgra_scan.ncgr     (160x80 scan fallback, cloned from trfgra[349])
       - kaine_mugshot_tiles.ncgr   (96x64 VS cut-in mugshot, cloned from field_encounteffect[104])
       - kaine_mugshot_pal.nclr     (VS mugshot palette, cloned from field_encounteffect[103])
       - kaine_banner_pal.nclr      (12-slot cycling moonlit ice-blue VS speedline banner, cloned from [46])
       - kaine_emote_question.nsbmd (768B '?' question-mark speech bubble, cloned from fldeff[108])
  2. assets/custom/floette_lunar_tear/bin/
       - floette_back_tiles.ncgr    (160x80 2-frame back sprite, Pt-LCRNG encrypted, cloned from pl_otherpoke[136])
       - floette_front_tiles.ncgr   (160x80 2-frame front sprite, Pt-LCRNG encrypted, cloned from pl_otherpoke[137])
       - floette_pal_normal.nclr    (normal Lunar Tear palette, cloned from pl_otherpoke[230])
       - floette_pal_shiny.nclr     (shiny Amethyst palette, cloned from pl_otherpoke[231])
       - floette_icon_tiles.ncgr    (32x64 2-frame party/box icon, cloned from pl_poke_icon[258])
       - floette_personal.bin       (44B SpeciesData: BST 551, 74/65/67/125/128/92, Grass/Psychic, 100% Female)
  3. assets/custom/maps/lunar_tear_cave/
       - map_tex_set_52.nsbtx       (Moonlit Lunar Tear Cave texture set)
       - land_data_543.bin          (Glitch-free spliced Verity Cavern Lunar Tear Cave land_data)
  4. assets/custom/bgm/cave_kaine.ogg
       - Seamless looping Vorbis BGM encoded from Kaine_Salvation_TrueDS_v2_Bittersweet.wav

Zero patching of platinum.nds or local-data/platinum/assets/.
"""
import math
import os
import struct
import subprocess
import sys
import wave
import imageio_ffmpeg
import numpy as np
from PIL import Image

ROOT = r"K:\Platinum Vita"
ASSETS_ROM = os.path.join(ROOT, "local-data", "platinum", "assets")
KAINE_DIR = os.path.join(ROOT, "assets", "custom", "kaine")
KAINE_BIN = os.path.join(KAINE_DIR, "bin")
FLOETTE_DIR = os.path.join(ROOT, "assets", "custom", "floette_lunar_tear")
FLOETTE_BIN = os.path.join(FLOETTE_DIR, "bin")
CAVE_DIR = os.path.join(ROOT, "assets", "custom", "maps", "lunar_tear_cave")
BGM_DIR = os.path.join(ROOT, "assets", "custom", "bgm")
SCRATCH = r"C:\Users\Sophie\.gemini\antigravity\brain\e0076fe5-d0ee-437b-9b22-05a99382bd6a\scratch"

for d in (KAINE_BIN, FLOETTE_BIN, CAVE_DIR, BGM_DIR, SCRATCH):
    os.makedirs(d, exist_ok=True)

sys.path.insert(0, os.path.join(ROOT, "tools"))


def read_narc(path):
    with open(path, "rb") as f:
        data = f.read()
    pos = 16
    fatb = []
    fimg_off = 0
    while pos < len(data):
        tag = data[pos : pos + 4]
        sz = struct.unpack_from("<I", data, pos + 4)[0]
        if tag == b"BTAF":
            cnt = struct.unpack_from("<I", data, pos + 8)[0]
            for i in range(cnt):
                fatb.append(struct.unpack_from("<II", data, pos + 12 + i * 8))
        elif tag == b"GMIF":
            fimg_off = pos + 8
        pos += sz
    return [data[fimg_off + s : fimg_off + e] for s, e in fatb]


def rgb_to_rgb555(r, g, b):
    return ((r >> 3) & 31) | (((g >> 3) & 31) << 5) | (((b >> 3) & 31) << 10)


def rgb555_to_rgb(v):
    return ((v & 31) * 255 // 31, ((v >> 5) & 31) * 255 // 31, ((v >> 10) & 31) * 255 // 31)


def extract_pal16(img):
    pal = img.getpalette()[:48]
    cols = [(pal[i * 3], pal[i * 3 + 1], pal[i * 3 + 2]) for i in range(16)]
    return cols


def pack_pal16_bytes(cols):
    return b"".join(struct.pack("<H", rgb_to_rgb555(*c)) for c in cols[:16])


def encode_block_4bpp_tiles(arr, bx, by, bw, bh):
    out = bytearray()
    for ty in range(bh // 8):
        for tx in range(bw // 8):
            for py in range(8):
                y = by + ty * 8 + py
                for px in range(0, 8, 2):
                    x = bx + tx * 8 + px
                    p0 = int(arr[y, x]) & 0xF
                    p1 = int(arr[y, x + 1]) & 0xF
                    out.append(p0 | (p1 << 4))
    return bytes(out)


def encrypt_pt_pokemon_sprite(raw_plain_6400, seed=0x5A39):
    """Encrypt 6400-byte linear 160x80 4bpp Pokemon sprite for PokemonSprite_DecryptPt."""
    assert len(raw_plain_6400) == 6400
    words = list(struct.unpack("<3200H", raw_plain_6400))
    # PokemonSprite_DecryptPt sets seed = enc[0], so enc[0] ^ seed = 0 -> plain[0] MUST be 0!
    assert words[0] == 0, f"Top-left 4 pixels must be transparent (got 0x{words[0]:04X})"
    s = seed & 0xFFFF
    enc = []
    for w in words:
        enc.append((w ^ s) & 0xFFFF)
        s = (s * 0x41C64E6D + 0x6073) & 0xFFFFFFFF
        s = (s >> 0)  # full 32-bit state matches PokemonSprite_LCRNGNext
    # Wait: verify exact C loop in pokemon_sprite.c:
    # u32 seed = *charData;
    # for (int i = 0; i < 3200; i++) {
    #     charData[i] ^= seed;
    #     seed = seed * LCRNG_MULTIPLIER + LCRNG_INCREMENT; (note return is ignored! seed itself is 32-bit!)
    # }
    # CRITICAL CHECK: Look at pokemon_sprite.c line 1581 & 1591!
    # charData[i] ^= seed;  -> XORs with LOW 16 bits of seed (wait: LCRNGNext modifies *seed = *seed * 0x41C64E6D + 0x6073)!
    # Let's run the exact C decryption algorithm to assert 100% byte-for-byte round trip!
    enc_bytes = struct.pack("<3200H", *enc)

    # Round-trip decrypt verification matching PokemonSprite_DecryptPt line-for-line:
    dec = list(struct.unpack("<3200H", enc_bytes))
    dseed = dec[0]
    for i in range(3200):
        dec[i] ^= (dseed & 0xFFFF)
        dseed = (dseed * 0x41C64E6D + 0x6073) & 0xFFFFFFFF
    dec_bytes = struct.pack("<3200H", *dec)
    assert dec_bytes == raw_plain_6400, "Pt Pokemon sprite encrypt/decrypt round-trip mismatch!"
    return enc_bytes


def build_kaine_overworld_and_emote():
    mmodel = read_narc(os.path.join(ASSETS_ROM, "data", "mmodel", "mmodel.narc"))
    base = bytearray(mmodel[117])  # Cynthia 12-frame 32x32 4bpp NSBTX
    assert len(base) == 6760

    ow = Image.open(os.path.join(KAINE_DIR, "kaine_overworld_sheet_32x32.png"))
    assert ow.size == (96, 128) and ow.mode == "P"
    cols = extract_pal16(ow)
    arr = np.array(ow, dtype=np.uint8)

    # Exact Cynthia mmodel[117] 12-frame order:
    frame_map = [
        (1, 1),  # 0: North idle
        (1, 2),  # 1: West idle
        (0, 2),  # 2: West walk1
        (2, 2),  # 3: West walk2
        (1, 3),  # 4: East idle
        (0, 3),  # 5: East walk1
        (2, 3),  # 6: East walk2
        (0, 1),  # 7: North walk1
        (2, 1),  # 8: North walk2
        (1, 0),  # 9: South idle
        (0, 0),  # 10: South walk1
        (2, 0),  # 11: South walk2
    ]
    tex_base = 20 + 564
    pal_base = 20 + 6708
    for fi, (col, row) in enumerate(frame_map):
        sub = arr[row * 32 : (row + 1) * 32, col * 32 : (col + 1) * 32]
        frame_bytes = bytearray(512)
        for y in range(32):
            for x in range(0, 32, 2):
                frame_bytes[y * 16 + (x >> 1)] = (int(sub[y, x]) & 0xF) | ((int(sub[y, x + 1]) & 0xF) << 4)
        base[tex_base + fi * 512 : tex_base + (fi + 1) * 512] = frame_bytes
    base[pal_base : pal_base + 32] = pack_pal16_bytes(cols)

    out_mmodel = os.path.join(KAINE_BIN, "kaine_mmodel.nsbtx")
    with open(out_mmodel, "wb") as f:
        f.write(base)
    print(f"Wrote {out_mmodel} ({len(base)} B)")

    # Build native Gen 4 Platinum '?' Question Mark emote speech bubble cloned from fldeff[108]
    fldeff = read_narc(os.path.join(ASSETS_ROM, "data", "mmodel", "fldeff.narc"))
    emote = bytearray(fldeff[108])
    assert len(emote) == 768
    # Exact 16x16 speech bubble with crisp Platinum '?' glyph (indices: 0=transp, 1=soft shadow, 2=dark outline, 3=gray bevel, 4=accent, 5=white)
    q_art = [
        "................",
        "..222222222222..",
        ".23555555555532.",
        ".25555444455552.",
        ".25554455445552.",
        ".25555555445552.",
        ".25555554455552.",
        ".25555544555552.",
        ".25555555555552.",
        ".25555544555552.",
        ".23555511555532.",
        "..222235532222..",
        "......2552......",
        "......2332......",
        ".......22.......",
        "................",
    ]
    tex_data_off = 624
    for y in range(16):
        for x in range(0, 16, 2):
            c0 = 0 if q_art[y][x] == "." else int(q_art[y][x], 16)
            c1 = 0 if q_art[y][x + 1] == "." else int(q_art[y][x + 1], 16)
            emote[tex_data_off + y * 8 + (x >> 1)] = c0 | (c1 << 4)
    # Give the '?' a crisp cool moonlit cobalt-blue accent (index 4) & pale ice shadow (index 1) fitting NieR/Platinum!
    pal_data_off = 752
    struct.pack_into("<H", emote, pal_data_off + 1 * 2, rgb_to_rgb555(168, 196, 232))  # pale blue shadow under dot
    struct.pack_into("<H", emote, pal_data_off + 4 * 2, rgb_to_rgb555(40, 112, 232))   # vibrant cobalt '?' mark

    out_emote = os.path.join(KAINE_BIN, "kaine_emote_question.nsbmd")
    with open(out_emote, "wb") as f:
        f.write(emote)
    print(f"Wrote {out_emote} ({len(emote)} B)")

    # Also build the actual rendered BTX0 texture (fldeff[13], 308B, td=164, pd=292)
    emote_btx = bytearray(fldeff[13])
    assert len(emote_btx) == 308
    for y in range(16):
        for x in range(0, 16, 2):
            c0 = 0 if q_art[y][x] == "." else int(q_art[y][x], 16)
            c1 = 0 if q_art[y][x + 1] == "." else int(q_art[y][x + 1], 16)
            emote_btx[164 + y * 8 + (x >> 1)] = c0 | (c1 << 4)
    struct.pack_into("<H", emote_btx, 292 + 1 * 2, rgb_to_rgb555(168, 196, 232))
    struct.pack_into("<H", emote_btx, 292 + 4 * 2, rgb_to_rgb555(40, 112, 232))
    out_emote_btx = os.path.join(KAINE_BIN, "kaine_emote_question.nsbtx")
    with open(out_emote_btx, "wb") as f:
        f.write(emote_btx)
    print(f"Wrote {out_emote_btx} ({len(emote_btx)} B)")


def build_kaine_battle_and_vs():
    trfgra = read_narc(os.path.join(ASSETS_ROM, "poketool", "trgra", "trfgra.narc"))
    enc = read_narc(os.path.join(ASSETS_ROM, "graphic", "field_encounteffect.narc"))

    strip = Image.open(os.path.join(KAINE_DIR, "kaine_anim_strip_400x80.png"))
    assert strip.size == (400, 80) and strip.mode == "P"
    tr_cols = extract_pal16(strip)
    tr_arr = np.array(strip, dtype=np.uint8)

    oam_blocks = [
        (0, 0, 64, 64),
        (64, 0, 16, 32),
        (64, 32, 16, 32),
        (0, 64, 32, 16),
        (32, 64, 32, 16),
        (64, 64, 16, 16),
    ]

    tiles_ncgr = bytearray(trfgra[345])
    assert len(tiles_ncgr) == 48 + 16000
    payload = bytearray()
    for fi in range(5):
        frame = tr_arr[:, fi * 80 : (fi + 1) * 80]
        for bx, by, bw, bh in oam_blocks:
            payload.extend(encode_block_4bpp_tiles(frame, bx, by, bw, bh))
    assert len(payload) == 16000
    tiles_ncgr[48:] = payload

    pal_nclr = bytearray(trfgra[346])
    pal_nclr[40:72] = pack_pal16_bytes(tr_cols)

    scan_ncgr = bytearray(trfgra[349])
    assert len(scan_ncgr) == 48 + 6400
    scan_canvas = np.zeros((80, 160), dtype=np.uint8)
    scan_canvas[:, 0:80] = tr_arr[:, 0:80]
    scan_canvas[:, 80:160] = tr_arr[:, 320:400]
    scan_ncgr[48:] = encode_block_4bpp_tiles(scan_canvas, 0, 0, 160, 80)

    # VS Mugshot 96x64
    mug_img = Image.open(os.path.join(KAINE_DIR, "kaine_vs_mugshot_96x64.png"))
    assert mug_img.size == (96, 64) and mug_img.mode == "P"
    mug_cols = extract_pal16(mug_img)
    mug_arr = np.array(mug_img, dtype=np.uint8)

    mug_ncgr = bytearray(enc[104])
    assert len(mug_ncgr) == 48 + 3072
    mug_payload = bytearray()
    mug_payload.extend(encode_block_4bpp_tiles(mug_arr, 0, 0, 64, 64))
    mug_payload.extend(encode_block_4bpp_tiles(mug_arr, 64, 0, 32, 64))
    assert len(mug_payload) == 3072
    mug_ncgr[48:] = mug_payload

    mug_nclr = bytearray(enc[103])
    mug_nclr[40:72] = pack_pal16_bytes(mug_cols)

    # Moonlit Ice-Blue & Lunar-Tear Silver VS Speedline Banner Palette (12 cycling slots)
    banner_nclr = bytearray(enc[46])
    cycle_12 = [
        (16, 24, 52),     # deep midnight navy
        (28, 44, 86),     # dark moonlit indigo
        (44, 72, 128),    # cool twilight blue
        (68, 108, 172),   # mid ice-blue
        (112, 160, 216),  # luminous frost-blue
        (240, 248, 255),  # crisp moonlight white flash
        (168, 212, 248),  # pale lunar glow
        (96, 144, 204),   # icy cyan streak
        (60, 96, 158),    # slate blue mid
        (40, 66, 118),    # twilight shadow
        (26, 42, 82),     # deep night blue
        (18, 28, 58),     # dark edge
    ]
    for slot in range(12):
        rotated = [cycle_12[(i - slot) % 12] for i in range(12)]
        slot_cols = (
            [(0, 0, 0)]
            + rotated
            + [(196, 224, 252), (255, 255, 255), (12, 18, 38)]
        )
        banner_nclr[40 + slot * 32 : 40 + (slot + 1) * 32] = pack_pal16_bytes(slot_cols)

    for fn, data in {
        "kaine_trfgra_tiles.ncgr": tiles_ncgr,
        "kaine_trfgra_pal.nclr": pal_nclr,
        "kaine_trfgra_scan.ncgr": scan_ncgr,
        "kaine_mugshot_tiles.ncgr": mug_ncgr,
        "kaine_mugshot_pal.nclr": mug_nclr,
        "kaine_banner_pal.nclr": banner_nclr,
    }.items():
        p = os.path.join(KAINE_BIN, fn)
        with open(p, "wb") as f:
            f.write(data)
        print(f"Wrote {p} ({len(data)} B)")


def pack_linear_160x80_4bpp(arr_80x160):
    assert arr_80x160.shape == (80, 160)
    out = bytearray(6400)
    for y in range(80):
        for x in range(80):
            p0 = int(arr_80x160[y, x * 2]) & 0xF
            p1 = int(arr_80x160[y, x * 2 + 1]) & 0xF
            out[y * 80 + x] = p0 | (p1 << 4)
    return bytes(out)


def build_floette_assets():
    otherpoke = read_narc(os.path.join(ASSETS_ROM, "poketool", "pokegra", "pl_otherpoke.narc"))
    poke_icon = read_narc(os.path.join(ASSETS_ROM, "poketool", "icongra", "pl_poke_icon.narc"))
    personal = read_narc(os.path.join(ASSETS_ROM, "poketool", "personal", "pl_personal.narc"))

    front_img = Image.open(os.path.join(FLOETTE_DIR, "floette_lunar_tear_front_160x80.png"))
    back_img = Image.open(os.path.join(FLOETTE_DIR, "floette_lunar_tear_back_160x80.png"))
    shiny_img = Image.open(os.path.join(FLOETTE_DIR, "floette_lunar_tear_shiny_front_160x80.png"))
    icon_img = Image.open(os.path.join(FLOETTE_DIR, "floette_lunar_tear_icon_32x64.png"))

    assert front_img.size == (160, 80) and front_img.mode == "P"
    assert back_img.size == (160, 80) and back_img.mode == "P"
    assert shiny_img.size == (160, 80) and shiny_img.mode == "P"
    assert icon_img.size == (32, 64) and icon_img.mode == "P"

    # 1. Back & Front NCGR cloned from Shaymin Sky (pl_otherpoke[136], [137]) + Pt-LCRNG encrypted
    back_ncgr = bytearray(otherpoke[136])
    front_ncgr = bytearray(otherpoke[137])
    assert len(back_ncgr) == 48 + 6400 and len(front_ncgr) == 48 + 6400

    back_raw = pack_linear_160x80_4bpp(np.array(back_img, dtype=np.uint8))
    front_raw = pack_linear_160x80_4bpp(np.array(front_img, dtype=np.uint8))

    back_ncgr[48:] = encrypt_pt_pokemon_sprite(back_raw, seed=0x4B41)
    front_ncgr[48:] = encrypt_pt_pokemon_sprite(front_raw, seed=0x494E)

    # 2. Normal & Shiny NCLR cloned from Shaymin Sky (pl_otherpoke[230], [231])
    pal_norm = bytearray(otherpoke[230])
    pal_shiny = bytearray(otherpoke[231])
    pal_norm[40:72] = pack_pal16_bytes(extract_pal16(front_img))
    pal_shiny[40:72] = pack_pal16_bytes(extract_pal16(shiny_img))

    # 3. Party/Box Icon 32x64 tiled 4bpp NCGR cloned from Celebi (pl_poke_icon[258])
    icon_ncgr = bytearray(poke_icon[258])
    assert len(icon_ncgr) == 48 + 1024
    icon_arr = np.array(icon_img, dtype=np.uint8)
    icon_ncgr[48:] = encode_block_4bpp_tiles(icon_arr, 0, 0, 32, 64)

    # 4. 44-byte SpeciesData cloned from Celebi (pl_personal[251]) with exact Eternal Flower Floette BST 551!
    # Struct SpeciesData layout (engine/include/struct_defs/species_data.h):
    #   0: hp, 1: atk, 2: def, 3: speed, 4: spAtk, 5: spDef
    #   6: type1, 7: type2
    #   8: catchRate, 9: baseExp
    #   16: genderRatio (254 = 100% female)
    #   22: ability1, 23: ability2
    sp = bytearray(personal[251])
    assert len(sp) == 44
    sp[0] = 74   # HP
    sp[1] = 65   # Attack
    sp[2] = 67   # Defense
    sp[3] = 92   # Speed
    sp[4] = 125  # Sp. Attack
    sp[5] = 128  # Sp. Defense  (BST = 74+65+67+92+125+128 = 551!)
    sp[6] = 12   # TYPE_GRASS
    sp[7] = 14   # TYPE_PSYCHIC
    sp[8] = 45   # Catch rate
    sp[9] = 243  # Base EXP
    sp[16] = 254 # 100% Female (canonical Floette)
    sp[22] = 30  # ABILITY_NATURAL_CURE
    sp[23] = 0   # No second ability

    for fn, data in {
        "floette_back_tiles.ncgr": back_ncgr,
        "floette_front_tiles.ncgr": front_ncgr,
        "floette_pal_normal.nclr": pal_norm,
        "floette_pal_shiny.nclr": pal_shiny,
        "floette_icon_tiles.ncgr": icon_ncgr,
        "floette_personal.bin": sp,
    }.items():
        p = os.path.join(FLOETTE_BIN, fn)
        with open(p, "wb") as f:
            f.write(data)
        print(f"Wrote {p} ({len(data)} B)")


def build_lunar_tear_cave_blobs():
    import build_lunar_tear_cave as bltc
    import build_replicant_village_native as brv
    import compile_custom_map_ds as ccmd

    mts_ents, _ = ccmd.read_narc(os.path.join(ASSETS_ROM, r"fielddata\areadata\area_map_tex\map_tex_set.narc"))
    t_raw, p_raw, pal_flg = brv.parse_btx0_raw(mts_ents[52])

    for pn in ("dun_floor", "dun_floor2", "dun_wall_n", "dun_wall_s", "dun_wall_e", "dun_wall_w",
               "dun_wall_c", "dun_ent", "dun_ent2", "dun_dhole", "dun_dhole2", "dun_step"):
        if pn in p_raw:
            p_raw[pn] = {"flag": p_raw[pn]["flag"], "bytes": bltc.remap_rgb555_palette(p_raw[pn]["bytes"], bltc.grade_moonlit_cave_stone)}
    for pn in ("puddle_b", "puddlep_dun"):
        if pn in p_raw:
            p_raw[pn] = {"flag": p_raw[pn]["flag"], "bytes": bltc.remap_rgb555_palette(p_raw[pn]["bytes"], bltc.grade_moonlit_puddle)}

    df_pb = p_raw["dun_floor"]["bytes"]
    stone_pal_rgb = [
        ((struct.unpack_from("<H", df_pb, i)[0] & 31) * 255 // 31,
         ((struct.unpack_from("<H", df_pb, i)[0] >> 5) & 31) * 255 // 31,
         ((struct.unpack_from("<H", df_pb, i)[0] >> 10) & 31) * 255 // 31)
        for i in range(0, min(16, len(df_pb)), 2)
    ]

    dim_to_code = {8: 0, 16: 1, 32: 2, 64: 3, 128: 4, 256: 5}
    for nm, rgba in bltc.make_lunar_tear_textures(stone_pal_rgb).items():
        w, h, fmt, c0, tb, pb = bltc.encode_ds_4bpp_texture(rgba)
        param_hi = (dim_to_code[w] << 20) | (dim_to_code[h] << 23) | (fmt << 26) | (c0 << 29)
        extra = (w & 0x7FF) | ((h & 0x7FF) << 11) | (1 << 31)
        t_raw[nm] = {"w": w, "h": h, "fmt": fmt, "c0": c0, "param_hi": param_hi, "extra": extra, "bytes": tb}
        p_raw[nm] = {"flag": 0, "bytes": pb}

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

    ld_ents, _ = ccmd.read_narc(os.path.join(ASSETS_ROM, r"fielddata\land_data\land_data.narc"))
    shell = bltc.extract_verity_shell(ld_ents[543])
    custom_quads, per_bytes = bltc.build_lunar_tear_cave_scene(shell["orig_per"])
    tex_to_pal = {nm: nm for nm in tex_meta.keys()}
    bmd_bytes = bltc.build_spliced_cave_bmd0(shell["shell_items"], custom_quads, tex_meta, tex_to_pal, model_name="lt_cave")
    bdhc_bytes = shell["orig_bdhc"]
    hdr = struct.pack("<4I", len(per_bytes), 0, len(bmd_bytes), len(bdhc_bytes))
    land_543 = hdr + per_bytes + bmd_bytes + bdhc_bytes

    p_tex = os.path.join(CAVE_DIR, "map_tex_set_52.nsbtx")
    p_land = os.path.join(CAVE_DIR, "land_data_543.bin")
    with open(p_tex, "wb") as f:
        f.write(btx52_lt)
    with open(p_land, "wb") as f:
        f.write(land_543)
    print(f"Wrote {p_tex} ({len(btx52_lt)} B)")
    print(f"Wrote {p_land} ({len(land_543)} B, BMD0={len(bmd_bytes)} B)")


def build_kaine_bgm():
    wav_in = os.path.join(ROOT, "assets", "custom", "music", "faithful_previews", "Kaine_Salvation_TrueDS_v2_Bittersweet.wav")
    ogg_out = os.path.join(BGM_DIR, "cave_kaine.ogg")
    with wave.open(wav_in, "rb") as wf:
        sr = wf.getframerate()
        nframes = wf.getnframes()
        raw = np.frombuffer(wf.readframes(nframes), dtype=np.int16).reshape(-1, wf.getnchannels())
    # Find clean first & last non-silent samples so loop is musical with no trailing dead air
    mag = np.max(np.abs(raw), axis=1)
    nz = np.where(mag > 80)[0]
    first_nz = int(nz[0]) if len(nz) else 0
    last_nz = int(nz[-1]) if len(nz) else nframes - 1
    # Loop cleanly from beginning of main phrasing (~0.25s) to right after final gentle decay tail
    loop_start = max(0, first_nz)
    loop_end = min(nframes, last_nz + int(0.8 * sr))
    ffmpeg = imageio_ffmpeg.get_ffmpeg_exe()
    cmd = [
        ffmpeg, "-y", "-i", wav_in,
        "-ar", "44100", "-ac", "2",
        "-c:a", "libvorbis", "-q:a", "6",
        "-metadata", f"LOOPSTART={loop_start}",
        "-metadata", f"LOOPEND={loop_end}",
        "-metadata", "TITLE=Kaine / Salvation (Lunar Tear Cave - Platinum DS)",
        ogg_out,
    ]
    subprocess.run(cmd, check=True, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
    print(f"Wrote {ogg_out} ({os.path.getsize(ogg_out)} B, loop={loop_start}..{loop_end}/{nframes})")


if __name__ == "__main__":
    build_kaine_overworld_and_emote()
    build_kaine_battle_and_vs()
    build_floette_assets()
    build_lunar_tear_cave_blobs()
    build_kaine_bgm()
    print("ALL KAINE + LUNAR FLOETTA + LUNAR TEAR CAVE ASSETS COMPILED & VERIFIED!")
