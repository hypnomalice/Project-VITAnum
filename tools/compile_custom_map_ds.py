"""
Project VITAnum — Native Nintendo DS Map & Custom NPC Binary Compiler
Compiles Rina's Room, Replicant Library, and Replicant Village (from vitanum_map_builder.py)
into 100% native Nintendo DS Platinum binary assets:
  - BMD0 (.nsbmd: MDL0 + SBC + MAT0 + SHP0 GX display lists)
  - BTX0 (.nsbtx: TEX0 4bpp/8bpp textures + RGB555 palettes + verified Patricia trees)
  - BDHC (multi-elevation collision height plates & scanline strips)
  - land_data.narc members (16B header + 2048B .per + 0B props + BMD0 + BDHC)
  - mmodel.narc patched 4bpp 32x32 NPC sprites (Rina, Devola, Popola)
  - zone_event.narc patched NPC placements (zero cutscenes in preview sandbox)

STRICT SAFETY: Only writes into an isolated target assets directory (never touches
local-data/platinum/assets/, platinum.nds, or any physical PS Vita / personal save).
"""
import os, sys, struct, math, shutil
import numpy as np
from PIL import Image

TOOLS_DIR = os.path.dirname(os.path.abspath(__file__))
if TOOLS_DIR not in sys.path:
    sys.path.insert(0, TOOLS_DIR)

import vitanum_map_builder as vmb


# =============================================================================
# 1. NARC Reader & Writer
# =============================================================================
def read_narc(path):
    with open(path, "rb") as f:
        data = f.read()
    assert data[:4] == b"NARC", f"Not a NARC: {path}"
    pos = 16
    fatb = fntb = fimg = None
    fatb_sz = fntb_sz = fimg_sz = 0
    while pos < len(data):
        mg = data[pos:pos+4]
        sz = struct.unpack_from("<I", data, pos+4)[0]
        if mg == b"BTAF": fatb, fatb_sz = pos, sz
        elif mg == b"BTNF": fntb, fntb_sz = pos, sz
        elif mg == b"GMIF": fimg, fimg_sz = pos, sz
        pos += sz
    cnt = struct.unpack_from("<H", data, fatb + 8)[0]
    entries = []
    for i in range(cnt):
        s, e = struct.unpack_from("<II", data, fatb + 12 + i * 8)
        entries.append(data[fimg + 8 + s : fimg + 8 + e])
    fntb_raw = data[fntb : fntb + fntb_sz]
    return entries, fntb_raw


def write_narc(path, entries, fntb_raw=None):
    if fntb_raw is None:
        fntb_raw = b"BTNF" + struct.pack("<IIHH", 16, 4, 0, 1)
    fatb_body = bytearray()
    fimg_body = bytearray()
    for ent in entries:
        while len(fimg_body) % 4 != 0:
            fimg_body.append(0xFF)
        s = len(fimg_body)
        fimg_body.extend(ent)
        e = len(fimg_body)
        fatb_body.extend(struct.pack("<II", s, e))
    while len(fimg_body) % 4 != 0:
        fimg_body.append(0xFF)
    fatb_chunk = b"BTAF" + struct.pack("<IHH", 12 + len(fatb_body), len(entries), 0) + bytes(fatb_body)
    fimg_chunk = b"GMIF" + struct.pack("<I", 8 + len(fimg_body)) + bytes(fimg_body)
    total = 16 + len(fatb_chunk) + len(fntb_raw) + len(fimg_chunk)
    hdr = b"NARC" + struct.pack("<HHIHH", 0xFFFE, 0x0100, total, 16, 3)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    # Unlink first so we NEVER overwrite through a hardlink to shared assets!
    if os.path.exists(path):
        os.remove(path)
    with open(path, "wb") as f:
        f.write(hdr + fatb_chunk + fntb_raw + fimg_chunk)


# =============================================================================
# 2. NNSG3dResDict Builder (with Verified Patricia Tree matching res_struct_accessor.c)
# =============================================================================
def pack_res_name(name: str) -> bytes:
    b = name.encode("ascii")[:16]
    return b + b"\x00" * (16 - len(b))


def _name_bit(name16: bytes, bit: int) -> int:
    vals = struct.unpack("<4I", name16)
    return (vals[bit >> 5] >> (bit & 31)) & 1


def _highest_diff_bit(a: bytes, b: bytes) -> int:
    va = struct.unpack("<4I", a)
    vb = struct.unpack("<4I", b)
    for w in (3, 2, 1, 0):
        diff = va[w] ^ vb[w]
        if diff:
            return w * 32 + (diff.bit_length() - 1)
    return -1


def build_res_dict(entries):
    """
    entries: list of (name_str, data_bytes) where all data_bytes have equal length.
    Returns exact binary NNSG3dResDict with valid Patricia tree verified against
    the exact C algorithm in libntrsystem res_struct_accessor.c.
    """
    n = len(entries)
    assert n >= 1, "Empty NNSG3dResDict not allowed"
    esz = len(entries[0][1])
    names = [pack_res_name(name) for name, _ in entries]
    assert len(set(names)) == n, f"Duplicate names in NNSG3dResDict: {[x[0] for x in entries]}"

    # Patricia trie nodes: [refBit, idxLeft, idxRight, idxEntry]
    # Node 0 is root sentinel: refBit=127, idxLeft=1, idxRight=0, idxEntry=0
    nodes = [[127, 1, 0, 0]]
    # Node 1 is first entry (idxEntry=0): refBit starts at highest differing bit or 0
    # Standard NNS G3D Patricia insertion (descending refBit from 127 -> 0):
    nodes.append([0, 1, 1, 0])  # temporary refBit=0 for single entry

    for idx in range(1, n):
        key = names[idx]
        # Walk tree as in NNS_G3dGetResDataByName to find closest leaf
        p = 0
        x = nodes[0][1]
        while nodes[p][0] > nodes[x][0]:
            p = x
            b = _name_bit(key, nodes[x][0])
            x = nodes[x][1 + b]
        # Find highest bit where key differs from leaf's key
        diff_bit = _highest_diff_bit(key, names[nodes[x][3]])
        assert diff_bit >= 0 and diff_bit < 127, f"Key collision or invalid bit {diff_bit}"

        # Re-walk from root to find insertion point where parent.refBit > diff_bit >= child.refBit
        p = 0
        x = nodes[0][1]
        while nodes[p][0] > nodes[x][0] and nodes[x][0] > diff_bit:
            p = x
            b = _name_bit(key, nodes[x][0])
            x = nodes[x][1 + b]

        new_node_idx = len(nodes)
        if _name_bit(key, diff_bit) == 0:
            # key goes left (self-loop), existing subtree x goes right
            nodes.append([diff_bit, new_node_idx, x, idx])
        else:
            # existing subtree x goes left, key goes right (self-loop)
            nodes.append([diff_bit, x, new_node_idx, idx])

        if p == 0:
            nodes[0][1] = new_node_idx
        else:
            pb = _name_bit(key, nodes[p][0])
            nodes[p][1 + pb] = new_node_idx

    # Fix node 1's refBit if n == 1 (stays 0, self-loop left=1 right=1)
    # Build binary structure:
    # Header (8 bytes): revision(u8=0), numEntry(u8=n), sizeDictBlk(u16), ofsTree(u16=8), ofsEntry(u16)
    ofs_tree = 8
    ofs_entry = ofs_tree + (n + 1) * 4
    size_dict = ofs_entry + 4 + n * esz + n * 16

    out = bytearray()
    out.extend(struct.pack("<BBHHH", 0, n, size_dict, ofs_tree, ofs_entry))
    for nd in nodes:
        out.extend(struct.pack("<BBBB", nd[0], nd[1], nd[2], nd[3]))
    # NNSG3dResDictDataHeader: sizeUnit(u16), ofsName(u16)
    out.extend(struct.pack("<HH", esz, 4 + n * esz))
    for _, dat in entries:
        assert len(dat) == esz
        out.extend(dat)
    for nm in names:
        out.extend(nm)
    assert len(out) == size_dict

    # === EXACT C-ALGORITHM SELF-VERIFICATION (res_struct_accessor.c) ===
    for expect_idx, (name_str, _) in enumerate(entries):
        q = pack_res_name(name_str)
        qv = struct.unpack("<4I", q)
        p_idx = 0
        x_idx = nodes[0][1]
        steps = 0
        while nodes[p_idx][0] > nodes[x_idx][0]:
            p_idx = x_idx
            rb = nodes[x_idx][0]
            bit = (qv[rb >> 5] >> (rb & 31)) & 1
            x_idx = nodes[x_idx][1 + bit]
            steps += 1
            assert steps < 256, "Infinite loop in Patricia tree!"
        found = nodes[x_idx][3]
        assert found == expect_idx, f"Patricia lookup failed for {name_str!r}: got {found}, expected {expect_idx}"
    return bytes(out)


# =============================================================================
# 3. Nintendo DS BTX0 (TEX0) Compiler (Real Platinum Textures -> Native VRAM Format)
# =============================================================================
def rgb888_to_rgb555(r, g, b):
    return ((int(r) >> 3) & 31) | (((int(g) >> 3) & 31) << 5) | (((int(b) >> 3) & 31) << 10)


def next_ds_dim(v):
    for d in (8, 16, 32, 64, 128, 256):
        if v <= d:
            return d
    return 256


def encode_ds_texture(rgba_arr):
    """
    Encode an RGBA uint8 numpy array into native Nintendo DS 4bpp (fmt=3) or 8bpp (fmt=4).
    Returns: (w, h, fmt, c0_transparent, tex_bytes, pal_bytes)
    """
    im = Image.fromarray(rgba_arr, mode="RGBA")
    ow, oh = im.size
    w, h = next_ds_dim(ow), next_ds_dim(oh)
    if (w, h) != (ow, oh):
        im = im.resize((w, h), Image.Resampling.NEAREST)
    arr = np.array(im, dtype=np.uint8)
    alpha = arr[:, :, 3]
    has_trans = bool(np.any(alpha < 128))

    # Collect unique opaque colors in RGB555 space
    opaque_mask = alpha >= 128
    rgb = arr[:, :, :3]
    # Snap RGB to 5-bit for exact palette count check
    r5 = (rgb[:, :, 0] >> 3).astype(np.uint16)
    g5 = (rgb[:, :, 1] >> 3).astype(np.uint16)
    b5 = (rgb[:, :, 2] >> 3).astype(np.uint16)
    c555 = r5 | (g5 << 5) | (b5 << 10)
    uniq = np.unique(c555[opaque_mask]) if np.any(opaque_mask) else np.array([0], dtype=np.uint16)

    max_4bpp = 15 if has_trans else 16
    if len(uniq) <= max_4bpp:
        fmt = 3  # 4bpp (16 colors)
        pal_size = 16
        start_idx = 1 if has_trans else 0
        pal_u16 = [0] * pal_size
        lut = {}
        for i, col in enumerate(uniq):
            pal_u16[start_idx + i] = int(col)
            lut[int(col)] = start_idx + i
        idx_map = np.zeros((h, w), dtype=np.uint8)
        for y in range(h):
            for x in range(w):
                if not has_trans or alpha[y, x] >= 128:
                    idx_map[y, x] = lut[int(c555[y, x])]
        # Pack 2 pixels per byte (low nibble = even x, high nibble = odd x)
        tex_bytes = bytearray((w * h) // 2)
        flat = idx_map.reshape(-1)
        tex_bytes = bytes((flat[0::2] & 0xF) | ((flat[1::2] & 0xF) << 4))
    else:
        # Quantize opaque pixels to <= 255 (or 256) colors using PIL median cut -> 8bpp (fmt=4)
        fmt = 4
        pal_size = 256
        max_cols = 255 if has_trans else 256
        rgb_im = Image.fromarray(rgb, mode="RGB").quantize(colors=max_cols, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
        q_pal = rgb_im.getpalette()[:max_cols * 3]
        q_idx = np.array(rgb_im, dtype=np.uint8)
        pal_u16 = [0] * pal_size
        offset = 1 if has_trans else 0
        for i in range(max_cols):
            r, g, b = q_pal[i*3], q_pal[i*3+1], q_pal[i*3+2]
            pal_u16[offset + i] = rgb888_to_rgb555(r, g, b)
        idx_map = np.where(opaque_mask, q_idx.astype(np.uint16) + offset, 0).astype(np.uint8)
        tex_bytes = idx_map.tobytes()

    pal_bytes = b"".join(struct.pack("<H", c) for c in pal_u16)
    return w, h, fmt, (1 if has_trans else 0), tex_bytes, pal_bytes


def build_btx0(tex_dict):
    """
    tex_dict: ordered dict {tex_name: rgba_uint8_array}
    Returns (btx0_bytes, meta_dict) where meta_dict[name] = (w, h, fmt, c0).
    """
    tex_blob = bytearray()
    pal_blob = bytearray()
    tex_entries = []
    pal_entries = []
    meta = {}

    dim_to_code = {8: 0, 16: 1, 32: 2, 64: 3, 128: 4, 256: 5}

    for name, rgba in tex_dict.items():
        w, h, fmt, c0, tbytes, pbytes = encode_ds_texture(rgba)
        meta[name] = (w, h, fmt, c0)

        while len(tex_blob) % 8 != 0:
            tex_blob.append(0)
        t_addr = len(tex_blob) // 8
        tex_blob.extend(tbytes)

        while len(pal_blob) % 8 != 0:
            pal_blob.append(0)
        p_addr = len(pal_blob) // 8
        pal_blob.extend(pbytes)

        param = (t_addr & 0xFFFF) | (dim_to_code[w] << 20) | (dim_to_code[h] << 23) | (fmt << 26) | (c0 << 29)
        extra = (w & 0x7FF) | ((h & 0x7FF) << 11) | (1 << 31)
        tex_entries.append((name, struct.pack("<II", param, extra)))
        pal_entries.append((name, struct.pack("<HH", p_addr, 0)))

    while len(tex_blob) % 16 != 0: tex_blob.append(0)
    while len(pal_blob) % 16 != 0: pal_blob.append(0)

    t_dict_bytes = build_res_dict(tex_entries)
    p_dict_bytes = build_res_dict(pal_entries)

    # TEX0 block header is 0x3C (60) bytes!
    # Layout inside TEX0:
    #   0x00..0x3C : TEX0 header
    #   0x3C       : texDict (t_dict_bytes)
    #   p_info_off : palDict (p_dict_bytes)
    #   t_data_off : tex_blob
    #   p_data_off : pal_blob
    t_info_off = 0x3C
    p_info_off = t_info_off + len(t_dict_bytes)
    while p_info_off % 4 != 0: p_info_off += 1
    pad1 = b"\x00" * (p_info_off - (t_info_off + len(t_dict_bytes)))

    t_data_off = p_info_off + len(p_dict_bytes)
    while t_data_off % 8 != 0: t_data_off += 1
    pad2 = b"\x00" * (t_data_off - (p_info_off + len(p_dict_bytes)))

    p_data_off = t_data_off + len(tex_blob)
    tex0_size = p_data_off + len(pal_blob)

    # Exact NNSG3dResTex header (0x3C = 60 bytes):
    # +0x00: "TEX0" (4), size (u32)
    # +0x08: texInfo (NNSG3dResTexInfo, 16 bytes):
    #   +0x08: vramKey(u32=0)
    #   +0x0C: sizeTex(u16 = len(tex_blob)>>3)
    #   +0x0E: ofsDict(u16 = 0x3C)
    #   +0x10: flag(u16=0), pad(u16=0)
    #   +0x14: ofsTex(u32 = t_data_off)
    # +0x18: tex4x4Info (NNSG3dResTex4x4Info, 20 bytes):
    #   +0x18: vramKey(u32=0), sizeTex(u16=0), ofsDict(u16=0x3C), flag(u16=0), pad(u16=0), ofsTex(u32=t_data_off), ofsTexPlttIdx(u32=t_data_off)
    # +0x2C: plttInfo (NNSG3dResPlttInfo, 16 bytes):
    #   +0x2C: vramKey(u32=0), sizePltt(u16 = len(pal_blob)>>3), flag(u16=0), ofsDict(u16 = p_info_off), pad(u16=0)?
    # WAIT: Let's verify exact +0x34 and +0x38 from real mmodel[0] header!
    # Earlier we verified: +0x0E u16 = 0x3C, +0x14 u32 = tData, +0x34 u32 = pInfo, +0x38 u32 = pData!
    # That means plttInfo is at +0x2C:
    #   +0x2C: vramKey(u32=0)
    #   +0x30: sizePltt(u16 = len(pal_blob)>>3), flag(u16=0)
    #   +0x34: ofsDict(u32 = p_info_off)
    #   +0x38: ofsPlttData(u32 = p_data_off)
    tex0_hdr = struct.pack(
        "<4sIIHHHHI IHHHHII IHHII",
        b"TEX0", tex0_size,
        0, len(tex_blob) >> 3, t_info_off, 0, 0, t_data_off,
        0, 0, t_info_off, 0, 0, t_data_off, t_data_off,
        0, len(pal_blob) >> 3, 0, p_info_off, p_data_off
    )
    assert len(tex0_hdr) == 0x3C, f"Bad tex0_hdr len {len(tex0_hdr)}"
    tex0_blk = tex0_hdr + t_dict_bytes + pad1 + p_dict_bytes + pad2 + bytes(tex_blob) + bytes(pal_blob)
    assert len(tex0_blk) == tex0_size

    # BTX0 file header (20 bytes = 16B NNSG3dResFileHeader + 4B block offset[0])
    total_sz = 20 + tex0_size
    btx0_hdr = b"BTX0" + struct.pack("<HHIHHI", 0xFEFF, 0x0001, total_sz, 16, 1, 20)
    return btx0_hdr + tex0_blk, meta


def merge_btx0_with_extras(orig_btx0: bytes, extra_tex_dict: dict):
    """
    Preserves ALL original textures & palettes from orig_btx0 (so neighboring Platinum chunks
    keep 100% of their original texture bindings!) and appends extra_tex_dict textures/palettes
    with a freshly built, self-verified Patricia tree.
    Returns (merged_btx0_bytes, extra_meta_dict).
    """
    blk0 = struct.unpack_from("<I", orig_btx0, 16)[0]
    t0 = orig_btx0[blk0:]
    orig_tex_sz = struct.unpack_from("<H", t0, 0x0C)[0] * 8
    orig_t_info = struct.unpack_from("<H", t0, 0x0E)[0]
    orig_t_data = struct.unpack_from("<I", t0, 0x14)[0]
    orig_4x4_sz = struct.unpack_from("<H", t0, 0x1C)[0] * 8
    assert orig_4x4_sz == 0, "Unexpected 4x4 textures in map_tex_set!"
    orig_pal_sz = struct.unpack_from("<H", t0, 0x30)[0] * 8
    orig_pal_flg = struct.unpack_from("<H", t0, 0x32)[0]
    orig_p_info = struct.unpack_from("<I", t0, 0x34)[0]
    orig_p_data = struct.unpack_from("<I", t0, 0x38)[0]

    def parse_raw_dict(buf, off):
        n = buf[off + 1]
        ofs_e = struct.unpack_from("<H", buf, off + 6)[0]
        esz = struct.unpack_from("<H", buf, off + ofs_e)[0]
        names_off = off + ofs_e + 4 + n * esz
        res = []
        for i in range(n):
            raw = buf[off + ofs_e + 4 + i * esz : off + ofs_e + 4 + (i + 1) * esz]
            name = buf[names_off + i * 16 : names_off + (i + 1) * 16].split(b"\x00")[0].decode("ascii")
            res.append((name, raw))
        return res

    tex_entries = parse_raw_dict(t0, orig_t_info)
    pal_entries = parse_raw_dict(t0, orig_p_info)
    existing_t = {nm for nm, _ in tex_entries}
    existing_p = {nm for nm, _ in pal_entries}

    tex_blob = bytearray(t0[orig_t_data : orig_t_data + orig_tex_sz])
    pal_blob = bytearray(t0[orig_p_data : orig_p_data + orig_pal_sz])

    dim_to_code = {8: 0, 16: 1, 32: 2, 64: 3, 128: 4, 256: 5}
    meta = {}

    for name, rgba in extra_tex_dict.items():
        # Prefix custom names with "v_" if colliding with an existing Platinum texture name
        safe_name = name
        assert safe_name not in existing_t and safe_name not in existing_p, f"Name collision in BTX0 merge: {safe_name}"
        w, h, fmt, c0, tbytes, pbytes = encode_ds_texture(rgba)
        meta[safe_name] = (w, h, fmt, c0)

        while len(tex_blob) % 8 != 0: tex_blob.append(0)
        t_addr = len(tex_blob) // 8
        tex_blob.extend(tbytes)

        while len(pal_blob) % 8 != 0: pal_blob.append(0)
        p_addr = len(pal_blob) // 8
        pal_blob.extend(pbytes)

        param = (t_addr & 0xFFFF) | (dim_to_code[w] << 20) | (dim_to_code[h] << 23) | (fmt << 26) | (c0 << 29)
        extra = (w & 0x7FF) | ((h & 0x7FF) << 11) | (1 << 31)
        tex_entries.append((safe_name, struct.pack("<II", param, extra)))
        pal_entries.append((safe_name, struct.pack("<HH", p_addr, 0)))

    while len(tex_blob) % 16 != 0: tex_blob.append(0)
    while len(pal_blob) % 16 != 0: pal_blob.append(0)

    t_dict_bytes = build_res_dict(tex_entries)
    p_dict_bytes = build_res_dict(pal_entries)

    t_info_off = 0x3C
    p_info_off = t_info_off + len(t_dict_bytes)
    while p_info_off % 4 != 0: p_info_off += 1
    pad1 = b"\x00" * (p_info_off - (t_info_off + len(t_dict_bytes)))

    t_data_off = p_info_off + len(p_dict_bytes)
    while t_data_off % 8 != 0: t_data_off += 1
    pad2 = b"\x00" * (t_data_off - (p_info_off + len(p_dict_bytes)))

    p_data_off = t_data_off + len(tex_blob)
    tex0_size = p_data_off + len(pal_blob)

    tex0_hdr = struct.pack(
        "<4sIIHHHHI IHHHHII IHHII",
        b"TEX0", tex0_size,
        0, len(tex_blob) >> 3, t_info_off, 0, 0, t_data_off,
        0, 0, t_info_off, 0, 0, t_data_off, t_data_off,
        0, len(pal_blob) >> 3, orig_pal_flg, p_info_off, p_data_off
    )
    assert len(tex0_hdr) == 0x3C
    tex0_blk = tex0_hdr + t_dict_bytes + pad1 + p_dict_bytes + pad2 + bytes(tex_blob) + bytes(pal_blob)
    total_sz = 20 + tex0_size
    btx0_hdr = b"BTX0" + struct.pack("<HHIHHI", 0xFEFF, 0x0001, total_sz, 16, 1, 20)
    return btx0_hdr + tex0_blk, meta


# =============================================================================
# 4. Nintendo DS BMD0 (MDL0) Compiler (Exact Platinum land_data 3D Model Format)
# =============================================================================
def pack_gx_commands(cmds):
    """
    cmds: list of (opcode_byte, list_of_u32_params)
    Packs into 4-opcode GX FIFO command words, padded with NOP (0x00).
    """
    out = bytearray()
    i = 0
    while i < len(cmds):
        chunk = cmds[i:i+4]
        i += 4
        op_word = 0
        params = []
        for slot, (op, args) in enumerate(chunk):
            op_word |= (op & 0xFF) << (slot * 8)
            params.extend(args)
        out.extend(struct.pack("<I", op_word))
        for p in params:
            out.extend(struct.pack("<I", p & 0xFFFFFFFF))
    return bytes(out)


def to_fx16_scaled(world_val, pos_scale=64.0):
    v = int(round((world_val / pos_scale) * 4096.0))
    return max(-32768, min(32767, v)) & 0xFFFF


def to_tcoord_12_4(texels):
    v = int(round(texels * 16.0))
    return max(-32768, min(32767, v)) & 0xFFFF


def build_bmd0(quads_world, tex_meta, is_outdoor=False, model_name="custom_map"):
    """
    quads_world: list of (p0, p1, p2, p3, tex_name, u_rep, v_rep, shade)
      where p0..p3 are (wx, wy, wz) in Platinum chunk world units ([-256, +256]).
    tex_meta: dict {tex_name: (w, h, fmt, c0)}
    Returns valid BMD0 bytes ready for Platinum land_data.narc!
    """
    pos_scale = 64.0
    inv_pos_scale = 1.0 / pos_scale

    # Group quads by material (tex_name)
    by_tex = {}
    all_pts = []
    for q in quads_world:
        tn = q[4]
        by_tex.setdefault(tn, []).append(q)
        for p in q[:4]:
            all_pts.append(p)

    mat_names = sorted(by_tex.keys())
    num_mats = len(mat_names)
    assert num_mats >= 1

    # Compute bounding box in world units -> scaled FX16
    xs = [p[0] for p in all_pts]; ys = [p[1] for p in all_pts]; zs = [p[2] for p in all_pts]
    min_x, max_x = min(xs), max(xs)
    min_y, max_y = min(ys), max(ys)
    min_z, max_z = min(zs), max(zs)
    box_x = to_fx16_scaled(min_x, pos_scale)
    box_y = to_fx16_scaled(min_y, pos_scale)
    box_z = to_fx16_scaled(min_z, pos_scale)
    box_w = to_fx16_scaled(max_x - min_x, pos_scale)
    box_h = to_fx16_scaled(max_y - min_y, pos_scale)
    box_d = to_fx16_scaled(max_z - min_z, pos_scale)

    total_quads = sum(len(v) for v in by_tex.values())
    total_verts = total_quads * 4

    # 1. Node section (single identity bone, exact match to land_data[187]!)
    # NNSG3dResNodeInfo: dict with 1 entry -> offset to NNSG3dResNodeData (4 bytes: flag=0x07, _00=0xF8? Wait: 07 f8 00 10 = flag(u16)=0xF807? Actually let's check!)
    # From land_data[187] Node section:
    # 00 01 28 00 08 00 10 00 | 7f 01 00 00 5d 00 01 00 | 04 00 08 00 28 00 00 00 | "polySurface2\0\0\0\0" | 07 f8 00 10
    # Wait: 0x0028 = 40 bytes dict, followed by 4 bytes NNSG3dResNodeData: flag = 0xF807? No: u16 flag=0xF807 (TRANS_ZERO=1, ROT_ZERO=2, SCALE_ONE=4, _00=0x1000 fx16 1.0)!
    node_data_off = 40  # size of 1-entry dict with 4-byte entry data = 8 + 8 + 4 + 4 + 16 = 40
    node_dict = build_res_dict([("map_root", struct.pack("<I", node_data_off))])
    assert len(node_dict) == 40
    node_section = node_dict + struct.pack("<HH", 0xF807, 0x1000)  # 44 bytes, exact match to land_data[187]!

    # 2. SBC bytecode (exact match to land_data[187]!)
    sbc = bytearray()
    sbc.extend(bytes([0x26, 0x00, 0x00, 0x00, 0x00]))  # NODEDESC(node=0, parent=0, dummy=0, mtx=0)
    sbc.extend(bytes([0x02, 0x00, 0x01]))              # NODE(node=0, visible=1)
    sbc.append(0x0B)                                   # SCALEDOWN (apply posScale)
    for idx in range(num_mats):
        sbc.extend(bytes([0x04, idx, 0x05, idx]))      # MAT(idx), SHP(idx)
    sbc.extend(bytes([0x2B, 0x01]))                    # SCALEUP, RET
    while len(sbc) % 4 != 0:
        sbc.append(0x00)

    # 3. MAT0 section:
    #   +0x00: ofsDictTexToMatList (u16), ofsDictPlttToMatList (u16)
    #   +0x04: matDict (offsets relative to MAT0 start to NNSG3dResMatData[i])
    #   +ofsTexToMat: texToMatDict (each entry: u16 ofsListFromMat0, u8 numMat=1, u8 flag=0)
    #   +ofsPalToMat: palToMatDict (each entry: u16 ofsListFromMat0, u8 numMat=1, u8 flag=0)
    #   +matIdxLists: [u8 matIdx] for texToMat (num_mats bytes), [u8 matIdx] for palToMat (num_mats bytes), padded to 4B
    #   +matData[0..num_mats-1]: 44 bytes each!
    dummy_mat_dict = build_res_dict([(tn, b"\x00\x00\x00\x00") for tn in mat_names])
    dummy_t2m_dict = build_res_dict([(tn, b"\x00\x00\x00\x00") for tn in mat_names])
    ofs_t2m = 4 + len(dummy_mat_dict)
    ofs_p2m = ofs_t2m + len(dummy_t2m_dict)
    ofs_lists = ofs_p2m + len(dummy_t2m_dict)
    ofs_mat_data = ofs_lists + num_mats * 2
    while ofs_mat_data % 4 != 0:
        ofs_mat_data += 1

    mat_dict_entries = [(tn, struct.pack("<I", ofs_mat_data + i * 44)) for i, tn in enumerate(mat_names)]
    t2m_entries = [(tn, struct.pack("<HBB", ofs_lists + i, 1, 0)) for i, tn in enumerate(mat_names)]
    p2m_entries = [(tn, struct.pack("<HBB", ofs_lists + num_mats + i, 1, 0)) for i, tn in enumerate(mat_names)]

    mat_dict_bytes = build_res_dict(mat_dict_entries)
    t2m_bytes = build_res_dict(t2m_entries)
    p2m_bytes = build_res_dict(p2m_entries)

    idx_lists = bytes(range(num_mats)) + bytes(range(num_mats))
    idx_lists += b"\x00" * (ofs_mat_data - (ofs_lists + len(idx_lists)))

    mat_data_blob = bytearray()
    for tn in mat_names:
        tw, th, fmt, c0 = tex_meta[tn]
        # Double-sided opaque (0x001f00c0) so no wall/arch/card ever backface-culls;
        # alpha=31, cullBack+cullFront both ON (0xC0), no directional light override (uses crisp baked vertex COLOR!).
        poly_attr = 0x001F00C0
        poly_attr_mask = 0x3F1FF8FF
        tex_img_param = 0x00030000  # Repeat S | Repeat T
        tex_img_mask = 0xFFFFFFFF
        # NNSG3dResMatData (44 bytes): exact match to land_data[187]!
        mat_data_blob.extend(struct.pack(
            "<2H6I4H2i",
            0, 44,                # itemTag=0, size=44
            0x7FFF8000,           # diffAmb (white diffuse + white ambient + set vtx color)
            0x00000000,           # specEmi
            poly_attr,            # polyAttr
            poly_attr_mask,       # polyAttrMask
            tex_img_param,        # texImageParam (repeat S/T; VRAM addr/fmt filled by Easy3D_BindTextureToResource)
            tex_img_mask,         # texImageParamMask
            0,                    # texPlttBase (filled by Easy3D_BindTextureToResource)
            0x1FCE,               # flag (TEXMTX_SCALEONE | ROTZERO | TRANSZERO, exact match to land_data[187])
            tw, th,               # origWidth, origHeight
            0x1000, 0x1000        # magW=1.0, magH=1.0
        ))
    mat_section = struct.pack("<HH", ofs_t2m, ofs_p2m) + mat_dict_bytes + t2m_bytes + p2m_bytes + idx_lists + bytes(mat_data_blob)

    # 4. SHP0 section:
    #   shpDict (offsets relative to SHP0 start to NNSG3dResShpData[i], 16B each)
    #   shpData[0..num_mats-1]: 16 bytes each (itemTag=0, size=16, flag=0x6 [COLOR|TEXCOORD], ofsDL from shpData[i], sizeDL)
    #   dl[0..num_mats-1]: GX command display lists!
    dls = []
    for tn in mat_names:
        tw, th, fmt, c0 = tex_meta[tn]
        cmds = [(0x40, [1])]  # BEGIN_VTXS(GL_QUADS = 1)
        for p0, p1, p2, p3, _, ur, vr, shade in by_tex[tn]:
            # Subtle warm/crisp directional vertex color from face shade (0.65..1.0)
            s = max(0.55, min(1.0, float(shade)))
            if is_outdoor:
                cr = int(round(31 * min(1.0, s * 1.00)))
                cg = int(round(31 * min(1.0, s * 0.99)))
                cb = int(round(31 * min(1.0, s * 0.96)))
            else:
                cr = int(round(31 * min(1.0, s * 1.00)))
                cg = int(round(31 * min(1.0, s * 0.98)))
                cb = int(round(31 * min(1.0, s * 0.95)))
            col555 = (cr & 31) | ((cg & 31) << 5) | ((cb & 31) << 10)
            cmds.append((0x20, [col555]))  # COLOR

            # Quad corners: p0=(0,0), p1=(ur*tw, 0), p2=(ur*tw, vr*th), p3=(0, vr*th)
            uvs = [(0.0, 0.0), (ur * tw, 0.0), (ur * tw, vr * th), (0.0, vr * th)]
            for pt, (su, tv) in zip((p0, p1, p2, p3), uvs):
                tc = (to_tcoord_12_4(tv) << 16) | to_tcoord_12_4(su)
                vx = to_fx16_scaled(pt[0], pos_scale)
                vy = to_fx16_scaled(pt[1], pos_scale)
                vz = to_fx16_scaled(pt[2], pos_scale)
                cmds.append((0x22, [tc]))                         # TEXCOORD
                cmds.append((0x23, [(vy << 16) | vx, vz]))        # VTX_16
        cmds.append((0x41, []))  # END_VTXS
        dls.append(pack_gx_commands(cmds))

    dummy_shp_dict = build_res_dict([(f"poly{i}", b"\x00\x00\x00\x00") for i in range(num_mats)])
    ofs_shp_data = len(dummy_shp_dict)
    ofs_dls_start = ofs_shp_data + num_mats * 16

    shp_dict_entries = [(f"poly{i}", struct.pack("<I", ofs_shp_data + i * 16)) for i in range(num_mats)]
    shp_dict_bytes = build_res_dict(shp_dict_entries)

    shp_data_blob = bytearray()
    cur_dl_off = ofs_dls_start
    for i, dl in enumerate(dls):
        this_shp_off = ofs_shp_data + i * 16
        ofs_dl_rel = cur_dl_off - this_shp_off
        shp_data_blob.extend(struct.pack("<2H3I", 0, 16, 0x06, ofs_dl_rel, len(dl)))
        cur_dl_off += len(dl)
    shp_section = shp_dict_bytes + bytes(shp_data_blob) + b"".join(dls)

    # Assemble Model 0:
    #   +0x00 (20B): size, ofsSbc, ofsMat, ofsShp, ofsEvpMtx
    #   +0x14 (44B): NNSG3dResMdlInfo
    #   +0x40 (44B): NodeInfo
    #   +ofsSbc: SBC
    #   +ofsMat: MAT0
    #   +ofsShp: SHP0
    ofs_sbc = 20 + 44 + len(node_section)
    ofs_mat = ofs_sbc + len(sbc)
    ofs_shp = ofs_mat + len(mat_section)
    ofs_evp = ofs_shp + len(shp_section)
    mdl_size = ofs_evp

    mdl_info = struct.pack(
        "<8B2i4H6H2i",
        0, 0, 0, 1, num_mats, num_mats, 1, 0,
        int(round(pos_scale * 4096)), int(round(inv_pos_scale * 4096)),
        min(65535, total_verts), min(65535, total_quads), 0, min(65535, total_quads),
        box_x, box_y, box_z, box_w, box_h, box_d,
        int(round(pos_scale * 4096)), int(round(inv_pos_scale * 4096)),
    )
    assert len(mdl_info) == 44
    model0 = struct.pack("<5I", mdl_size, ofs_sbc, ofs_mat, ofs_shp, ofs_evp) + mdl_info + node_section + bytes(sbc) + mat_section + shp_section
    assert len(model0) == mdl_size

    # Assemble MDL0 block:
    #   +0x00 (8B): "MDL0", blkSize
    #   +0x08 (40B): modelDict (1 entry -> offset 48)
    #   +0x30: model0
    mdl_dict = build_res_dict([(model_name, struct.pack("<I", 8 + 40))])
    assert len(mdl_dict) == 40
    mdl0_size = 8 + len(mdl_dict) + len(model0)
    mdl0_blk = b"MDL0" + struct.pack("<I", mdl0_size) + mdl_dict + model0

    # Assemble BMD0 file (20B header + MDL0 block)
    total_sz = 20 + mdl0_size
    assert total_sz < 0xE800, f"BMD0 {model_name} ({total_sz} B) exceeds Platinum MAP_MODEL_FILE_SIZE (0xF000 = 61440 B)!"
    bmd0_hdr = b"BMD0" + struct.pack("<HHIHHI", 0xFEFF, 0x0002, total_sz, 16, 1, 20)
    return bmd0_hdr + mdl0_blk


# =============================================================================
# 5. Nintendo DS BDHC Compiler (Multi-Elevation Plates + Self-Verification!)
# =============================================================================
def build_bdhc(plates_spec):
    """
    plates_spec: list of (x0, z0, x1, z1, nx, ny, nz, d_world)
      where (x0,z0)-(x1,z1) are world-unit bounding boxes in [-256, +256],
      (nx,ny,nz) is unit normal (e.g. (0,1,0) for flat floor),
      and plane equation is nx*x + ny*y + nz*z + d_world = 0 (so for flat floor at Y: d_world = -Y).
    """
    points = []
    pt_map = {}
    def add_pt(x, z):
        key = (int(round(x * 4096)), int(round(z * 4096)))
        if key not in pt_map:
            pt_map[key] = len(points)
            points.append(key)
        return pt_map[key]

    normals = []
    nrm_map = {}
    def add_nrm(nx, ny, nz):
        L = math.sqrt(nx*nx + ny*ny + nz*nz)
        key = (int(round((nx/L) * 4096)), int(round((ny/L) * 4096)), int(round((nz/L) * 4096)))
        if key not in nrm_map:
            nrm_map[key] = len(normals)
            normals.append(key)
        return nrm_map[key]

    consts = []
    cst_map = {}
    def add_cst(d):
        key = int(round(d * 4096))
        if key not in cst_map:
            cst_map[key] = len(consts)
            consts.append(key)
        return cst_map[key]

    plates = []
    for x0, z0, x1, z1, nx, ny, nz, d in plates_spec:
        p0 = add_pt(min(x0, x1), min(z0, z1))
        p1 = add_pt(max(x0, x1), max(z0, z1))
        ni = add_nrm(nx, ny, nz)
        ci = add_cst(d)
        plates.append((p0, p1, ni, ci))

    # Single scanline strip covering the entire map (+512.0) containing all plates!
    # Look at BDHC_FindStripIndexByScanline (bdhc.c:119):
    #   if (stripsCount == 1) { *stripIndex = 0; return TRUE; }
    # So 1 strip referencing all plates is 100% fast & exact for <= 20 plates!
    strips = [(int(512 * 4096), len(plates), 0)]
    access = list(range(len(plates)))

    out = bytearray()
    out.extend(b"BDHC")
    out.extend(struct.pack("<6H", len(points), len(normals), len(consts), len(plates), len(strips), len(access)))
    for x, z in points:
        out.extend(struct.pack("<ii", x, z))
    for nx, ny, nz in normals:
        out.extend(struct.pack("<iii", nx, ny, nz))
    for c in consts:
        out.extend(struct.pack("<i", c))
    for p0, p1, ni, ci in plates:
        out.extend(struct.pack("<4H", p0, p1, ni, ci))
    for sl, cnt, st in strips:
        out.extend(struct.pack("<iHH", sl, cnt, st))
    for a in access:
        out.extend(struct.pack("<H", a))
    return bytes(out)


def flat_plate(tx0, tz0, tx1, tz1, y_tiles):
    """Flat BDHC plate over tile range [tx0..tx1) x [tz0..tz1) at height y_tiles."""
    return (tx0 * 16.0 - 256.0, tz0 * 16.0 - 256.0,
            tx1 * 16.0 - 256.0, tz1 * 16.0 - 256.0,
            0.0, 1.0, 0.0, -(y_tiles * 16.0))


def slope_z_plate(tx0, tz0, tx1, tz1, y_at_tz0, y_at_tz1):
    """Sloped BDHC ramp along Z from (tz0, y_at_tz0) to (tz1, y_at_tz1)."""
    z0 = tz0 * 16.0 - 256.0
    z1 = tz1 * 16.0 - 256.0
    y0 = y_at_tz0 * 16.0
    y1 = y_at_tz1 * 16.0
    # Slope dy/dz = (y1 - y0) / (z1 - z0); plane: -(dy/dz)*z + y + ( (dy/dz)*z0 - y0 ) = 0
    dz = z1 - z0
    dy = y1 - y0
    L = math.sqrt(dy*dy + dz*dz)
    ny = dz / L
    nz = -dy / L
    d = -(ny * y0 + nz * z0)
    return (tx0 * 16.0 - 256.0, z0, tx1 * 16.0 - 256.0, z1, 0.0, ny, nz, d)


def slope_x_plate(tx0, tz0, tx1, tz1, y_at_tx0, y_at_tx1):
    """Sloped BDHC ramp along X from (tx0, y_at_tx0) to (tx1, y_at_tx1)."""
    x0 = tx0 * 16.0 - 256.0
    x1 = tx1 * 16.0 - 256.0
    y0 = y_at_tx0 * 16.0
    y1 = y_at_tx1 * 16.0
    dx = x1 - x0
    dy = y1 - y0
    L = math.sqrt(dy*dy + dx*dx)
    ny = dx / L
    nx = -dy / L
    d = -(ny * y0 + nx * x0)
    return (x0, tz0 * 16.0 - 256.0, x1, tz1 * 16.0 - 256.0, nx, ny, 0.0, d)


def verify_bdhc_height(bdhc_bytes, tile_x, tile_z, cur_y_tiles=0.0):
    """Exact port of bdhc.c CalculateObjectHeight for self-verification."""
    pts_n, nrm_n, cst_n, plt_n, str_n, acc_n = struct.unpack_from("<6H", bdhc_bytes, 4)
    p = 16
    pts = [struct.unpack_from("<2i", bdhc_bytes, p + i*8) for i in range(pts_n)]; p += pts_n*8
    nrms = [struct.unpack_from("<3i", bdhc_bytes, p + i*12) for i in range(nrm_n)]; p += nrm_n*12
    csts = [struct.unpack_from("<i", bdhc_bytes, p + i*4)[0] for i in range(cst_n)]; p += cst_n*4
    plts = [struct.unpack_from("<4H", bdhc_bytes, p + i*8) for i in range(plt_n)]; p += plt_n*8
    # Center of tile
    ox = int(round(((tile_x + 0.5) * 16.0 - 256.0) * 4096))
    oz = int(round(((tile_z + 0.5) * 16.0 - 256.0) * 4096))
    cur_h = int(round((cur_y_tiles * 16.0) * 4096))
    cands = []
    for p0, p1, ni, ci in plts:
        x0, z0 = pts[p0]; x1, z1 = pts[p1]
        if min(x0, x1) <= ox <= max(x0, x1) and min(z0, z1) <= oz <= max(z0, z1):
            nx, ny, nz = nrms[ni]
            c = csts[ci]
            num = -((nx * ox) // 4096 + (nz * oz) // 4096 + c)
            h = (num * 4096) // ny
            cands.append(h)
    assert cands, f"No BDHC plate at tile ({tile_x},{tile_z})"
    best = min(cands, key=lambda v: abs(v - cur_h))
    return best / (4096.0 * 16.0)


# =============================================================================
# 6. Custom 4bpp 32x32 Overworld NPC Injector (Patches mmodel.narc BTX0 In-Place!)
# =============================================================================
def patch_mmodel_btx0_inplace(orig_btx0: bytes, sheet_96x128_png: str) -> bytes:
    """
    Patches a standard 16-frame 32x32 4bpp Platinum human NPC BTX0 (mama/girl1/cowgirl)
    in-place with our approved 96x128 (3 cols x 4 rows) 4bpp indexed custom NPC sheet!
    Row 0 = DOWN (col0=step1, col1=idle, col2=step2)
    Row 1 = UP   (col0=step1, col1=idle, col2=step2)
    Row 2 = LEFT (col0=step1, col1=idle, col2=step2)
    Row 3 = RIGHT(col0=step1, col1=idle, col2=step2)
    """
    im = Image.open(sheet_96x128_png)
    assert im.size == (96, 128), f"Expected 96x128 sheet, got {im.size}"
    if im.mode != "P":
        raise ValueError(f"Expected 4bpp indexed 'P' PNG for {sheet_96x128_png}, got {im.mode}")
    pal_rgb = im.getpalette()[:48]
    idx_arr = np.array(im, dtype=np.uint8)
    assert int(idx_arr.max()) < 16, f"Sheet has >16 palette indices: {idx_arr.max()}"

    # Exact frame name suffix -> (row, col) in our 96x128 sheet (verified from mom_frames_debug.png!)
    suffix_to_rc = {
        "1":  (1, 1),  # UP idle
        "3":  (1, 1),  # UP idle
        "2":  (1, 0),  # UP step 1
        "4":  (1, 2),  # UP step 2
        "5":  (0, 1),  # DOWN idle
        "7":  (0, 1),  # DOWN idle
        "6":  (0, 0),  # DOWN step 1
        "8":  (0, 2),  # DOWN step 2
        "9":  (2, 1),  # LEFT idle
        "11": (2, 1),  # LEFT idle
        "10": (2, 0),  # LEFT step 1
        "12": (2, 2),  # LEFT step 2
        "13": (3, 1),  # RIGHT idle
        "15": (3, 1),  # RIGHT idle
        "14": (3, 0),  # RIGHT step 1
        "16": (3, 2),  # RIGHT step 2
    }

    buf = bytearray(orig_btx0)
    blk0 = struct.unpack_from("<I", buf, 16)[0]
    t_info_off = blk0 + struct.unpack_from("<H", buf, blk0 + 0x0E)[0]
    t_data_off = blk0 + struct.unpack_from("<I", buf, blk0 + 0x14)[0]
    p_info_off = blk0 + struct.unpack_from("<I", buf, blk0 + 0x34)[0]
    p_data_off = blk0 + struct.unpack_from("<I", buf, blk0 + 0x38)[0]

    # Parse texture dict entries
    n_tex = buf[t_info_off + 1]
    ofs_e = struct.unpack_from("<H", buf, t_info_off + 6)[0]
    esz = struct.unpack_from("<H", buf, t_info_off + ofs_e)[0]
    names_off = t_info_off + ofs_e + 4 + n_tex * esz

    for i in range(n_tex):
        param = struct.unpack_from("<I", buf, t_info_off + ofs_e + 4 + i * esz)[0]
        addr = (param & 0xFFFF) * 8
        name = bytes(buf[names_off + i*16 : names_off + (i+1)*16]).split(b"\x00")[0].decode("ascii")
        sfx = name.split(".")[-1]
        assert sfx in suffix_to_rc, f"Unexpected NPC frame name {name!r}"
        r, c = suffix_to_rc[sfx]
        tile = idx_arr[r*32:(r+1)*32, c*32:(c+1)*32].reshape(-1)
        packed = bytes((tile[0::2] & 0xF) | ((tile[1::2] & 0xF) << 4))
        assert len(packed) == 512
        buf[t_data_off + addr : t_data_off + addr + 512] = packed

    # Patch 16-color RGB555 palette
    p_ofs_e = struct.unpack_from("<H", buf, p_info_off + 6)[0]
    p_addr = struct.unpack_from("<H", buf, p_info_off + p_ofs_e + 4)[0] * 8
    pal16 = bytearray()
    for c in range(16):
        r, g, b = pal_rgb[c*3], pal_rgb[c*3+1], pal_rgb[c*3+2]
        pal16.extend(struct.pack("<H", rgb888_to_rgb555(r, g, b)))
    buf[p_data_off + p_addr : p_data_off + p_addr + 32] = pal16
    return bytes(buf)


# =============================================================================
# 7. zone_event.narc Builder (Clean ObjectEvents + Warps, Zero Blocking Cutscenes)
# =============================================================================
def build_zone_event(objects, warps):
    """
    objects: list of dicts {id, gfx, x, z, y_tiles=0.0, dir=1}
      Note Platinum dir constants: 0=UP, 1=DOWN, 2=LEFT, 3=RIGHT!
      movementType=14 (MOVEMENT_TYPE_LOOK_SOUTH) or 12..15 keeps NPC facing nicely!
    warps: list of (x, z, dest_hdr, dest_warp_id)
    """
    out = bytearray()
    out.extend(struct.pack("<I", 0))  # 0 bgEvents
    out.extend(struct.pack("<I", len(objects)))
    for o in objects:
        dir_val = o.get("dir", 1)
        # Movement type: 14=FACE_UP? Wait: earlier house_1f Mom had move=14, dir=0; twinleaf had move=0, dir=1.
        # MOVEMENT_TYPE_NONE = 0 stands still facing `dir`!
        move_type = o.get("move", 0)
        y_fx32 = int(round(o.get("y_tiles", 0.0) * 16.0 * 4096.0))
        out.extend(struct.pack(
            "<6Hh3H2h2Hi",
            o["id"], o["gfx"], move_type, 0,
            0,       # hiddenFlag = 0 (always visible!)
            0,       # script = 0
            dir_val, # dir: 0=UP, 1=DOWN, 2=LEFT, 3=RIGHT
            0, 0, 0, # data[3]
            0, 0,    # movementRangeX, movementRangeZ
            o["x"], o["z"], y_fx32
        ))
    out.extend(struct.pack("<I", len(warps)))
    for wx, wz, dhdr, dwarp in warps:
        out.extend(struct.pack("<4HI", wx, wz, dhdr, dwarp, 0))
    out.extend(struct.pack("<I", 0))  # 0 coordEvents (no story cutscenes!)
    return bytes(out)


# =============================================================================
# 8. Scene3D -> Platinum World Quads Converter (Includes 3D Trees & Potted Plants!)
# =============================================================================
def scene_to_world_quads(sc, offset_x=0.0, offset_z=0.0, extra_textures=None, tex_prefix="vc_"):
    """
    Converts vitanum_map_builder.Scene3D quads (+ non-NPC prop billboards like Sinnoh trees
    and Rina's potted plant) into Platinum world-space quads [-256, +256], applying greedy
    2D rectangle merging on unit-grid horizontal floor tiles so BMD0 stays well under
    Platinum's 0xF000 (61,440 B) MAP_MODEL_FILE_SIZE hard cap!
    """
    unit_floors = {}  # (y_round, tex_name, shade_round) -> set of (ix, iz)
    other_quads = []

    for p0, p1, p2, p3, tn, ur, vr, shade in sc.quads:
        mtn = tex_prefix + tn
        # Check if this is a unit 1x1 horizontal tile quad at integer (x, z)
        is_unit_floor = (
            abs(ur - 1.0) < 1e-4 and abs(vr - 1.0) < 1e-4
            and abs(p0[1] - p1[1]) < 1e-4 and abs(p0[1] - p2[1]) < 1e-4 and abs(p0[1] - p3[1]) < 1e-4
            and abs((p1[0] - p0[0]) - 1.0) < 1e-4 and abs((p2[2] - p0[2]) - 1.0) < 1e-4
            and abs(p0[0] - round(p0[0])) < 1e-4 and abs(p0[2] - round(p0[2])) < 1e-4
        )
        if is_unit_floor:
            key = (round(float(p0[1]), 3), mtn, round(float(shade), 3))
            unit_floors.setdefault(key, set()).add((int(round(p0[0])), int(round(p0[2]))))
        else:
            pts = [((p[0] + offset_x) * 16.0 - 256.0, p[1] * 16.0, (p[2] + offset_z) * 16.0 - 256.0) for p in (p0, p1, p2, p3)]
            other_quads.append((pts[0], pts[1], pts[2], pts[3], mtn, ur, vr, shade))

    quads = []
    # Greedy 2D rectangle merge on unit floor tiles!
    for (y_t, mtn, shade), cells in unit_floors.items():
        rem = set(cells)
        while rem:
            iz, ix = min((z, x) for (x, z) in rem)
            # Expand width along X
            w = 1
            while (ix + w, iz) in rem:
                w += 1
            # Expand height along Z while entire row [ix..ix+w) is present
            h = 1
            while all((ix + dx, iz + h) in rem for dx in range(w)):
                h += 1
            for dz in range(h):
                for dx in range(w):
                    rem.remove((ix + dx, iz + dz))
            x0 = (ix + offset_x) * 16.0 - 256.0
            x1 = (ix + w + offset_x) * 16.0 - 256.0
            z0 = (iz + offset_z) * 16.0 - 256.0
            z1 = (iz + h + offset_z) * 16.0 - 256.0
            wy = y_t * 16.0
            quads.append(((x0, wy, z0), (x1, wy, z0), (x1, wy, z1), (x0, wy, z1), mtn, float(w), float(h), shade))

    quads.extend(other_quads)

    # Convert prop billboards (trees / potted plants) into camera-tilted 3D alpha-cutout quads!
    # Skip character sprites (32x32) since real Platinum NPC billboards render them live!
    if extra_textures is not None:
        for bx, by, bz, pil_rgba, ww, wh, _ in sc.sprites:
            if pil_rgba.size == (32, 32):
                continue  # Character NPCs are spawned as real live ObjectEvents!
            tname = tex_prefix + ("plant_card" if pil_rgba.size == (16, 32) else "tree_card")
            if tname not in extra_textures:
                extra_textures[tname] = np.array(pil_rgba.convert("RGBA"), dtype=np.uint8)
            cx = (bx + offset_x) * 16.0 - 256.0
            cy = by * 16.0
            cz = (bz + offset_z) * 16.0 - 256.0
            hw = ww * 16.0 * 0.5
            hh = wh * 16.0
            tilt_z = hh * 0.28
            p0 = (cx - hw, cy + hh, cz - tilt_z)
            p1 = (cx + hw, cy + hh, cz - tilt_z)
            p2 = (cx + hw, cy,      cz + tilt_z * 0.25)
            p3 = (cx - hw, cy,      cz + tilt_z * 0.25)
            quads.append((p0, p1, p2, p3, tname, 1.0, 1.0, 1.0))
    return quads


def build_land_data_member(per_bytes, bmd0_bytes, bdhc_bytes):
    assert len(per_bytes) == 2048
    hdr = struct.pack("<4I", len(per_bytes), 0, len(bmd0_bytes), len(bdhc_bytes))
    return hdr + per_bytes + bmd0_bytes + bdhc_bytes


# =============================================================================
# 9. Build & Inject All 3 Maps + 3 Custom NPCs Into Isolated Target Assets Dir
# =============================================================================
def compile_and_inject(target_assets_dir):
    src_assets = r"K:\Platinum Vita\local-data\platinum\assets"
    assert os.path.abspath(target_assets_dir).lower() != os.path.abspath(src_assets).lower(), \
        "REFUSED: Never modify original extracted assets directory!"
    assert "vitanum-fast-workers" in os.path.abspath(target_assets_dir).lower(), \
        "REFUSED: Target must be inside local-data/vitanum-fast-workers/"

    print("1) Building 3D scenes using REAL Platinum ROM textures...")
    tex_bank = vmb.build_platinum_texture_bank()

    # Build the 3 scenes cleanly by calling helpers (intercepting Scene3D without rewriting overview PNGs)
    scenes = {}
    orig_export = vmb.Scene3D.export_obj
    orig_render = vmb.Scene3D.render
    captured = {}
    def cap_export(self, out_dir, map_name):
        captured[map_name] = self
        return ""
    def skip_render(self, *a, **kw):
        return Image.new("RGB", (8, 8))
    vmb.Scene3D.export_obj = cap_export
    vmb.Scene3D.render = skip_render
    try:
        vmb.build_rinas_room(tex_bank)
        vmb.build_replicant_library(tex_bank)
        vmb.build_replicant_village(tex_bank)
    finally:
        vmb.Scene3D.export_obj = orig_export
        vmb.Scene3D.render = orig_render

    sc_rina = captured["rinas_room"]
    sc_lib  = captured["replicant_library"]
    sc_vil  = captured["replicant_village"]

    # Convert to Platinum world quads (with exact per32 chunk offsets!)
    extra_indoor_tex = {}
    q_rina = scene_to_world_quads(sc_rina, offset_x=11.0, offset_z=11.0, extra_textures=extra_indoor_tex)
    q_lib  = scene_to_world_quads(sc_lib,  offset_x=7.0,  offset_z=8.0,  extra_textures=extra_indoor_tex)

    extra_outdoor_tex = {}
    q_vil  = scene_to_world_quads(sc_vil,  offset_x=0.0,  offset_z=0.0,  extra_textures=extra_outdoor_tex)

    # Read original map_tex_set.narc first so we MERGE our custom textures cleanly without breaking neighbor chunks!
    ts_path = os.path.join(target_assets_dir, r"fielddata\areadata\area_map_tex\map_tex_set.narc")
    ts_ents, ts_fntb = read_narc(os.path.join(src_assets, r"fielddata\areadata\area_map_tex\map_tex_set.narc"))

    # Collect textures for area_data[20] (Indoor: Rina's Room + Replicant Library, prefixed with "vc_")
    indoor_tex_names = sorted(set(q[4] for q in q_rina) | set(q[4] for q in q_lib))
    indoor_tex_dict = {}
    for mtn in indoor_tex_names:
        raw_name = mtn[3:] if mtn.startswith("vc_") else mtn
        indoor_tex_dict[mtn] = extra_indoor_tex[mtn] if mtn in extra_indoor_tex else tex_bank[raw_name]
    btx_indoor, meta_indoor = merge_btx0_with_extras(ts_ents[20], indoor_tex_dict)
    print(f"2) Merged Indoor BTX0 (map_tex_set[20]): +{len(indoor_tex_dict)} custom textures, total {len(btx_indoor)} bytes")

    # Collect textures for area_data[6] (Outdoor: Replicant Village, prefixed with "vc_")
    outdoor_tex_names = sorted(set(q[4] for q in q_vil))
    outdoor_tex_dict = {}
    for mtn in outdoor_tex_names:
        raw_name = mtn[3:] if mtn.startswith("vc_") else mtn
        outdoor_tex_dict[mtn] = extra_outdoor_tex[mtn] if mtn in extra_outdoor_tex else tex_bank[raw_name]
    btx_outdoor, meta_outdoor = merge_btx0_with_extras(ts_ents[6], outdoor_tex_dict)
    print(f"3) Merged Outdoor BTX0 (map_tex_set[6]): +{len(outdoor_tex_dict)} custom textures, total {len(btx_outdoor)} bytes")

    # Compile BMD0s
    bmd_rina = build_bmd0(q_rina, meta_indoor,  is_outdoor=False, model_name="rinas_room")
    bmd_lib  = build_bmd0(q_lib,  meta_indoor,  is_outdoor=False, model_name="replicant_lib")
    bmd_vil  = build_bmd0(q_vil,  meta_outdoor, is_outdoor=True,  model_name="replicant_vil")
    print(f"4) Compiled BMD0s: rina={len(bmd_rina)}B, lib={len(bmd_lib)}B, vil={len(bmd_vil)}B")

    # Compile BDHC elevation plates
    # Rina's Room: flat Y=0
    bdhc_rina = build_bdhc([flat_plate(0, 0, 32, 32, 0.0)])

    # Replicant Library (shifted by ox=7, oz=8):
    #   1F main hall (local z=5..16 -> chunk z=13..24): Y=0.0
    #   Twin stairs (local x=2..4 & 14..16, z=4..8 -> chunk x=9..11 & 21..23, z=12..16): ramp Y=2.2 at z=12 -> Y=0.0 at z=16
    #   2F balcony + NE Popola's Office + NW Trophy Room (local x=1..17, z=1..5 -> chunk x=8..24, z=9..13): Y=2.2
    bdhc_lib = build_bdhc([
        flat_plate(0, 16, 32, 32, 0.0),         # 1F south & main hall
        flat_plate(11, 13, 21, 16, 0.0),        # 1F center aisle between stairs
        slope_z_plate(9, 12, 11, 16, 2.2, 0.0), # West staircase
        slope_z_plate(21, 12, 23, 16, 2.2, 0.0),# East staircase
        flat_plate(7, 8, 25, 13, 2.2),          # 2F balcony + Popola's Office + Trophy Room
    ])
    assert abs(verify_bdhc_height(bdhc_lib, 16, 19, 0.0) - 0.0) < 0.05, "Library 1F height mismatch"
    assert abs(verify_bdhc_height(bdhc_lib, 21, 10, 2.2) - 2.2) < 0.05, "Library 2F Popola height mismatch"
    assert abs(verify_bdhc_height(bdhc_lib, 21, 11, 2.2) - 2.2) < 0.05, "Library 2F player height mismatch"

    # Replicant Village (ox=0, oz=0):
    #   Main village & Fountain Plaza: Y=0.0
    #   NE Library Hill Terrace (x=15..29, z=2..11): Y=2.0
    #   Library Grand Stairs (x=19..22, z=11..14): ramp Y=2.0 at z=11 -> Y=0.0 at z=14
    #   SE Lunar Tear Shrine (x=23..30, z=24..30): Y=1.0
    #   Lunar Shrine Stairs (x=22..23, z=25..27): ramp Y=0.0 at x=22 -> Y=1.0 at x=23
    bdhc_vil = build_bdhc([
        flat_plate(0, 0, 15, 32, 0.0),           # West half (NW Gate + Fountain Plaza + SW tall grass)
        flat_plate(15, 14, 22, 32, 0.0),         # South-center valley
        flat_plate(15, 14, 32, 24, 0.0),         # East valley meadow
        flat_plate(15, 2, 29, 11, 2.0),          # NE Library Hill Terrace (+2Y)
        slope_z_plate(19, 11, 22, 14, 2.0, 0.0), # Grand Library Stairs
        flat_plate(23, 24, 30, 30, 1.0),         # SE Lunar Tear Shrine (+1Y)
        slope_x_plate(22, 25, 23, 27, 0.0, 1.0), # Lunar Shrine Steps
    ])
    assert abs(verify_bdhc_height(bdhc_vil, 11, 16, 0.0) - 0.0) < 0.05, "Village Devola height mismatch"
    assert abs(verify_bdhc_height(bdhc_vil, 22, 8, 2.0) - 2.0) < 0.05, "Village Library Hill height mismatch"
    assert abs(verify_bdhc_height(bdhc_vil, 25, 26, 1.0) - 1.0) < 0.05, "Village Lunar Shrine height mismatch"
    print(f"5) Compiled & verified BDHCs: rina={len(bdhc_rina)}B, lib={len(bdhc_lib)}B, vil={len(bdhc_vil)}B")

    # Read exported .per files
    per_rina = open(r"K:\Platinum Vita\assets\custom\maps\rinas_room\rinas_room.per", "rb").read()
    per_lib  = open(r"K:\Platinum Vita\assets\custom\maps\replicant_library\replicant_library.per", "rb").read()
    per_vil  = open(r"K:\Platinum Vita\assets\custom\maps\replicant_village\replicant_village.per", "rb").read()

    # Patch land_data.narc (using cutscene-free Twinleaf map slots for live Vita3K preview!)
    #   180 = MAP_HEADER_TWINLEAF_TOWN_NORTHEAST_HOUSE (416) -> Rina's Room
    #   184 = MAP_HEADER_TWINLEAF_TOWN_RIVAL_HOUSE_1F  (412) -> Replicant Library
    #   0   = MAP_HEADER_TWINLEAF_TOWN (411, cell 3,27)      -> Replicant Village
    ld_path = os.path.join(target_assets_dir, r"fielddata\land_data\land_data.narc")
    ld_ents, ld_fntb = read_narc(os.path.join(src_assets, r"fielddata\land_data\land_data.narc"))
    ld_ents[180] = build_land_data_member(per_rina, bmd_rina, bdhc_rina)
    ld_ents[184] = build_land_data_member(per_lib,  bmd_lib,  bdhc_lib)
    ld_ents[0]   = build_land_data_member(per_vil,  bmd_vil,  bdhc_vil)
    write_narc(ld_path, ld_ents, ld_fntb)
    print(f"6) Wrote patched land_data.narc -> {ld_path}")

    # Write patched map_tex_set.narc (20 = indoor merged, 6 = outdoor merged)
    ts_ents[20] = btx_indoor
    ts_ents[6]  = btx_outdoor
    write_narc(ts_path, ts_ents, ts_fntb)
    print(f"7) Wrote patched map_tex_set.narc -> {ts_path}")

    # Patch mmodel.narc with our approved 4bpp 32x32 custom NPC sheets!
    #   119 (mama / OBJ_EVENT_GFX_MOM = 140)    <- Rina
    #   5   (girl1 / OBJ_EVENT_GFX_LASS = 6)    <- Devola
    #   40  (cowgirl / OBJ_EVENT_GFX_COWGIRL=42)<- Popola
    mm_path = os.path.join(target_assets_dir, r"data\mmodel\mmodel.narc")
    mm_ents, mm_fntb = read_narc(os.path.join(src_assets, r"data\mmodel\mmodel.narc"))
    mm_ents[119] = patch_mmodel_btx0_inplace(mm_ents[119], r"K:\Platinum Vita\assets\custom\rina\rina_shy_overworld_sheet_32x32.png")
    mm_ents[5]   = patch_mmodel_btx0_inplace(mm_ents[5],   r"K:\Platinum Vita\assets\custom\devola_popola\devola_overworld_sheet_32x32.png")
    mm_ents[40]  = patch_mmodel_btx0_inplace(mm_ents[40],  r"K:\Platinum Vita\assets\custom\devola_popola\popola_overworld_sheet_32x32.png")
    write_narc(mm_path, mm_ents, mm_fntb)
    print(f"8) Wrote patched mmodel.narc (Rina/Devola/Popola) -> {mm_path}")

    # Patch zone_event.narc:
    #   395 = map 416 (Rina's Room): Rina at (16, 14), facing DOWN (dir=1)
    #   391 = map 412 (Replicant Library): Popola at (21, 10) Y=2.2 (2F NE Office!), facing DOWN (dir=1)
    #   390 = map 411 (Replicant Village, cell 3,27 -> global x=96+lx, z=864+lz):
    #         Devola at local (11, 16) -> global (107, 880) Y=0.0, facing DOWN (dir=1)
    ze_path = os.path.join(target_assets_dir, r"fielddata\eventdata\zone_event.narc")
    ze_ents, ze_fntb = read_narc(os.path.join(src_assets, r"fielddata\eventdata\zone_event.narc"))
    ze_ents[395] = build_zone_event(
        objects=[{"id": 0, "gfx": 140, "x": 16, "z": 14, "y_tiles": 0.0, "dir": 1}],
        warps=[(15, 18, 411, 0), (16, 18, 411, 0)],
    )
    ze_ents[391] = build_zone_event(
        objects=[{"id": 0, "gfx": 42, "x": 21, "z": 10, "y_tiles": 2.2, "dir": 1}],
        warps=[(15, 22, 411, 1), (16, 22, 411, 1)],
    )
    ze_ents[390] = build_zone_event(
        objects=[{"id": 0, "gfx": 6, "x": 96 + 11, "z": 864 + 16, "y_tiles": 0.0, "dir": 1}],
        warps=[(96 + 5, 864 + 2, 416, 0), (96 + 21, 864 + 6, 412, 0), (96 + 22, 864 + 6, 412, 0)],
    )
    write_narc(ze_path, ze_ents, ze_fntb)
    print(f"9) Wrote patched zone_event.narc -> {ze_path}")
    print("ALL CUSTOM MAPS & NPCS COMPILED AND INJECTED CLEANLY!")


if __name__ == "__main__":
    if len(sys.argv) != 2:
        print("Usage: python compile_custom_map_ds.py <target_worker_assets_dir>")
        sys.exit(1)
    compile_and_inject(sys.argv[1])
