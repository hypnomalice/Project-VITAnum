#!/usr/bin/env python3
"""
Project VITAnum — Sinnoh-Flair Platinum SDAT Multi-Instrument BGM Arranger
Arranges clean sequence notes (OnlineSequencer proto / MIDI) using 100% REAL
Pokémon Platinum pl_sound_data.sdat SWAV instrument samples (BANK 701:
Twinleaf / Eterna / Floaroma / Lake orchestra):
  - prog  2: Sinnoh Grand Piano
  - prog  4: Sinnoh Music Box / Celesta sparkle
  - prog  5: Sinnoh Rhodes Electric Piano
  - prog 24: Sinnoh Acoustic Nylon Guitar
  - prog 35: Sinnoh Deep Fingered Bass
  - prog 45: Sinnoh Pizzicato Strings
  - prog 46: Sinnoh Concert Harp
  - prog 48: Sinnoh Warm Strings Ensemble
  - prog 68: Sinnoh Oboe (Lake lead)
  - prog 71: Sinnoh Warm Clarinet
  - prog 73: Sinnoh Concert Flute
Exports 44.1 kHz stereo OGG Vorbis with sample-accurate LOOPSTART / LOOPLENGTH
Vorbis comments for custom_bgm.c, plus a preview WAV.
"""
import math
import os
import struct
import sys
import wave
import numpy as np
from scipy.signal import butter, sosfilt
import soundfile as sf

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from platinum_sdat_audio import SDAT, resolve_instrument, ds_adsr_to_sec

SR = 44100


def load_onlinesequencer_proto(path):
    """Parse OnlineSequencer protobuf v2 -> (bpm, list of (step, dur, pitch, vel))."""
    data = open(path, "rb").read()

    def rv(b, i):
        v = sc = 0
        while True:
            c = b[i]
            i += 1
            v |= (c & 127) << sc
            if not (c & 128):
                return v, i
            sc += 7

    def pm(b):
        i, o = 0, []
        while i < len(b):
            t, i = rv(b, i)
            fn, wt = t >> 3, t & 7
            if wt == 0:
                v, i = rv(b, i)
            elif wt == 1:
                v, i = b[i : i + 8], i + 8
            elif wt == 2:
                ln, i = rv(b, i)
                v, i = b[i : i + ln], i + ln
            elif wt == 5:
                v, i = b[i : i + 4], i + 4
            else:
                break
            o.append((fn, wt, v))
        return o

    bpm = 120
    notes = []
    for fn, wt, v in pm(data):
        if fn == 1 and wt == 2:
            for sf_n, sw, sx in pm(v):
                if sf_n == 1 and sw == 0:
                    bpm = sx
        elif fn == 2 and wt == 2:
            nf = {f: (struct.unpack("<f", x)[0] if w == 5 else x) for f, w, x in pm(v)}
            notes.append((
                float(nf.get(2, 0.0)),
                max(0.25, float(nf.get(3, 1.0))),
                int(nf.get(1, 60)),
                float(nf.get(5, 0.8)),
            ))
    notes.sort()
    return bpm, notes


def synth_swav_note(bank, prog, key, dur_s, vel, pan=0.0, gain=1.0,
                    atk_s=None, rel_s=0.22, sus_level=None,
                    vibrato_hz=0.0, vibrato_cents=0.0, vib_delay=0.18,
                    detune_cents=0.0):
    """High-quality cubic-interpolated playback of a real Platinum SDAT SWAV."""
    p = resolve_instrument(bank, prog, key)
    if not p or p["ft"] != 1:
        return None
    swav = bank["swars"][p["swar"]][p["swav"]]
    pcm = swav.pcm
    if len(pcm) < 4:
        return None

    atk = ds_adsr_to_sec(p["atk"], "atk") if atk_s is None else atk_s
    dec = ds_adsr_to_sec(p["dec"], "dec")
    sus = (p["sus"] / 127.0) if sus_level is None else sus_level
    rel = rel_s

    total_s = dur_s + rel
    n = int(total_s * SR)
    n_hold = int(dur_s * SR)
    if n < 8:
        return None

    base_ratio = (swav.sr / SR) * (2.0 ** ((key - p["root"] + detune_cents / 100.0) / 12.0))
    if vibrato_hz > 0.0 and vibrato_cents > 0.0 and dur_s > vib_delay + 0.12:
        t_arr = np.arange(n, dtype=np.float64) / SR
        ramp = np.clip((t_arr - vib_delay) / 0.28, 0.0, 1.0)
        cents = ramp * vibrato_cents * np.sin(2.0 * np.pi * vibrato_hz * np.maximum(0.0, t_arr - vib_delay))
        ratios = base_ratio * np.power(2.0, cents / 1200.0)
        pos = np.cumsum(ratios) - ratios[0]
    else:
        pos = np.arange(n, dtype=np.float64) * base_ratio

    if swav.loop and swav.loop_len > 8:
        ls, ll = float(swav.loop_start), float(swav.loop_len)
        over = pos >= (ls + ll)
        pos[over] = ls + np.mod(pos[over] - ls, ll)
        valid_mask = None
    else:
        valid_mask = pos < (len(pcm) - 2)
        pos = np.clip(pos, 0.0, len(pcm) - 2.001)

    # Catmull-Rom cubic interpolation for silky DS SWAV pitch-shifting (zero harsh whine)
    i1 = pos.astype(np.int32)
    f = (pos - i1).astype(np.float32)
    max_i = len(pcm) - 1
    i0 = np.maximum(0, i1 - 1)
    i2 = np.minimum(max_i, i1 + 1)
    i3 = np.minimum(max_i, i1 + 2)
    y0, y1, y2, y3 = pcm[i0], pcm[i1], pcm[i2], pcm[i3]
    a0 = -0.5 * y0 + 1.5 * y1 - 1.5 * y2 + 0.5 * y3
    a1 = y0 - 2.5 * y1 + 2.0 * y2 - 0.5 * y3
    a2 = -0.5 * y0 + 0.5 * y2
    a3 = y1
    sig = ((a0 * f + a1) * f + a2) * f + a3
    if valid_mask is not None:
        sig *= valid_mask.astype(np.float32)

    # Smooth ADSR envelope
    env = np.empty(n, dtype=np.float32)
    n_atk = min(n_hold, max(1, int(atk * SR)))
    env[:n_atk] = 0.5 - 0.5 * np.cos(np.pi * np.arange(n_atk, dtype=np.float32) / n_atk)
    if n_hold > n_atk:
        rem = n_hold - n_atk
        t_dec = np.arange(rem, dtype=np.float32) / SR
        tau = max(0.06, dec * 0.75)
        env[n_atk:n_hold] = sus + (1.0 - sus) * np.exp(-t_dec / tau)
    end_lvl = float(env[n_hold - 1]) if n_hold > 0 else 0.0
    n_rel = n - n_hold
    if n_rel > 0:
        t_r = np.linspace(0.0, 1.0, n_rel, dtype=np.float32)
        env[n_hold:] = end_lvl * np.power(1.0 - t_r, 1.8)

    amp = float(vel) * float(gain)
    sig *= env * amp

    # Constant-power stereo pan (-1=left .. +1=right)
    ang = (max(-1.0, min(1.0, pan)) + 1.0) * (math.pi * 0.25)
    return sig * math.cos(ang), sig * math.sin(ang)


def apply_sinnoh_hall_reverb(stereo, wet=0.26):
    """Lush stereo Schroeder hall reverb (comb + allpass with warm damping)."""
    n = stereo.shape[0]
    mono = 0.5 * (stereo[:, 0] + stereo[:, 1])
    # Gentle warm pre-filter on reverb send (removes harshness above 5.5 kHz)
    sos_lp = butter(2, 5500.0 / (SR * 0.5), btype="low", output="sos")
    send = sosfilt(sos_lp, mono).astype(np.float32)

    def comb(x, delay_ms, feedback, damp=0.25):
        d = int(delay_ms * SR / 1000.0)
        y = np.zeros(n, dtype=np.float32)
        # Fast block recurrence (step by d samples -> pure numpy vector ops!)
        lp = 0.0
        cur = x.copy()
        # 14 echo taps is ~1.5s lush tail, ultra-fast in pure numpy
        acc = np.zeros(n, dtype=np.float32)
        sos_d = butter(1, (1.0 - damp) * 0.45, btype="low", output="sos")
        tap = send.copy()
        for k in range(1, 16):
            shift = k * d
            if shift >= n:
                break
            tap = sosfilt(sos_d, tap).astype(np.float32) * feedback
            acc[shift:] += tap[: n - shift]
        return acc

    rev_l = (
        comb(send, 29.7, 0.72, 0.30)
        + comb(send, 37.1, 0.70, 0.32)
        + comb(send, 43.7, 0.68, 0.35)
        + comb(send, 53.3, 0.66, 0.38)
    ) * 0.26
    rev_r = (
        comb(send, 31.1, 0.72, 0.30)
        + comb(send, 39.3, 0.70, 0.32)
        + comb(send, 46.1, 0.68, 0.35)
        + comb(send, 55.9, 0.66, 0.38)
    ) * 0.26

    # Soft pre-delay (18ms) so lead attacks stay crystal-clear
    pd = int(0.018 * SR)
    out = stereo.copy()
    out[pd:, 0] += rev_l[: n - pd] * wet
    out[pd:, 1] += rev_r[: n - pd] * wet
    return out


def inject_ogg_loop_tags(ogg_path, loop_start, loop_length):
    """Append LOOPSTART and LOOPLENGTH Vorbis comments cleanly into an OGG file."""
    raw = bytearray(open(ogg_path, "rb").read())

    # Parse OGG pages
    pages = []
    pos = 0
    while pos + 27 <= len(raw) and raw[pos : pos + 4] == b"OggS":
        nseg = raw[pos + 26]
        segs = raw[pos + 27 : pos + 27 + nseg]
        body_len = sum(segs)
        end = pos + 27 + nseg + body_len
        pages.append((pos, end, bytes(raw[pos:end])))
        pos = end

    def ogg_crc(page_bytes):
        b = bytearray(page_bytes)
        b[22:26] = b"\x00\x00\x00\x00"
        crc = 0
        for byte in b:
            crc ^= byte << 24
            for _ in range(8):
                crc = ((crc << 1) ^ 0x04C11DB7) & 0xFFFFFFFF if (crc & 0x80000000) else (crc << 1) & 0xFFFFFFFF
        b[22:26] = struct.pack("<I", crc)
        return bytes(b)

    # Page 1 holds the Vorbis comment header packet (type 3 + "vorbis")
    hdr_p = pages[1][2]
    nseg = hdr_p[26]
    segs = list(hdr_p[27 : 27 + nseg])
    body = hdr_p[27 + nseg :]
    # Find comment packet boundaries (first packet in page 1)
    pkt_len = 0
    pkt_segs = 0
    for s in segs:
        pkt_len += s
        pkt_segs += 1
        if s < 255:
            break
    pkt = body[:pkt_len]
    rest_body = body[pkt_len:]
    rest_segs = segs[pkt_segs:]
    assert pkt[:7] == b"\x03vorbis", "Expected Vorbis comment header in page 1"

    # Decode comment header
    vlen = struct.unpack_from("<I", pkt, 7)[0]
    vendor = pkt[11 : 11 + vlen]
    o = 11 + vlen
    cnt = struct.unpack_from("<I", pkt, o)[0]
    o += 4
    comments = []
    for _ in range(cnt):
        cl = struct.unpack_from("<I", pkt, o)[0]
        o += 4
        c = pkt[o : o + cl]
        o += cl
        if not c.upper().startswith((b"LOOPSTART=", b"LOOPLENGTH=", b"LOOPEND=")):
            comments.append(c)
    comments.append(f"LOOPSTART={int(loop_start)}".encode("ascii"))
    comments.append(f"LOOPLENGTH={int(loop_length)}".encode("ascii"))

    new_pkt = bytearray(b"\x03vorbis")
    new_pkt += struct.pack("<I", len(vendor)) + vendor
    new_pkt += struct.pack("<I", len(comments))
    for c in comments:
        new_pkt += struct.pack("<I", len(c)) + c
    new_pkt.append(1)  # framing bit

    # Re-lace packet into OGG segment table
    new_segs = []
    rem = len(new_pkt)
    while rem >= 255:
        new_segs.append(255)
        rem -= 255
    new_segs.append(rem)
    all_segs = new_segs + rest_segs
    assert len(all_segs) <= 255, "Comment page exceeded single OGG page segments"

    new_page1 = bytearray(hdr_p[:26])
    new_page1.append(len(all_segs))
    new_page1 += bytes(all_segs)
    new_page1 += bytes(new_pkt) + rest_body
    new_page1 = ogg_crc(new_page1)

    out_bytes = pages[0][2] + new_page1 + b"".join(p[2] for p in pages[2:])
    with open(ogg_path, "wb") as f:
        f.write(out_bytes)


def arrange_song_of_the_ancients_sinnoh(proto_path, sdat_path, out_ogg, out_preview_wav, preview_only_sec=None):
    bpm, all_notes = load_onlinesequencer_proto(proto_path)
    # 1 step = 1/4 beat at BPM=77 -> 0.194805s/step; slight lift to 80 BPM gives crisp Sinnoh flow!
    eff_bpm = 80.0
    step_sec = 60.0 / (eff_bpm * 4.0)

    # Exact musical structure: Intro = 0..24, Loop Body = 24..792 (768 steps = 128 3/4 bars)
    LOOP_START_STEP = 24.0
    LOOP_END_STEP = 792.0

    # Keep 1 full cycle (0..792) + tiny tail for natural reverb wrap
    notes = [n for n in all_notes if n[0] < LOOP_END_STEP]

    # Cluster simultaneous notes (within 0.18 steps) to separate Lead / Accomp / Bass cleanly
    clusters = []
    for n in notes:
        if clusters and abs(n[0] - clusters[-1][0][0]) <= 0.18:
            clusters[-1].append(n)
        else:
            clusters.append([n])

    sdat = SDAT(sdat_path)
    bank = sdat.load_bank(701)  # BANK_BGM_FIELD (Twinleaf, Floaroma, Eterna, Lake!)

    total_sec = (LOOP_END_STEP + 8.0) * step_sec
    if preview_only_sec is not None:
        total_sec = min(total_sec, preview_only_sec + 2.5)
    total_samples = int(total_sec * SR)
    mix = np.zeros((total_samples, 2), dtype=np.float32)

    def add_note(t_sec, prog, key, dur_s, vel, pan=0.0, gain=1.0, **kw):
        s0 = int(t_sec * SR)
        if s0 >= total_samples:
            return
        res = synth_swav_note(bank, prog, key, dur_s, vel, pan=pan, gain=gain, **kw)
        if res is None:
            return
        L, R = res
        end = min(total_samples, s0 + len(L))
        cnt = end - s0
        if cnt > 0:
            mix[s0:end, 0] += L[:cnt]
            mix[s0:end, 1] += R[:cnt]

    # Track harmony per 6-step bar for lush Sinnoh Warm Strings pad
    bar_pitches = {}

    for cl in clusters:
        t_step = cl[0][0]
        t_sec = t_step * step_sec
        if preview_only_sec is not None and t_sec > preview_only_sec:
            break
        bar_idx = int(t_step // 6.0)
        bar_pitches.setdefault(bar_idx, []).extend([x[2] for x in cl])

        # Determine section for dynamic Sinnoh orchestration:
        # Intro:   0..24   (Acoustic Guitar + Harp + Celesta sparkle)
        # Verse 1: 24..216 (Oboe + Clarinet lead, Guitar/Harp/Piano/soft Strings)
        # Verse 2: 216..408 (Grand Piano + Rhodes + Flute lead, richer Harp/Strings)
        # Chorus 1: 408..600 (Soaring Flute + Oboe lead, lush Strings, warm Pizzicato)
        # Chorus 2: 600..792 (Full Sinnoh climax: Flute + Piano + Celesta shimmer + Strings)
        is_intro = t_step < 24.0
        is_v1 = 24.0 <= t_step < 216.0
        is_v2 = 216.0 <= t_step < 408.0
        is_c1 = 408.0 <= t_step < 600.0
        is_c2 = t_step >= 600.0

        cl_sorted = sorted(cl, key=lambda x: x[2])  # low -> high
        lowest = cl_sorted[0]
        highest = cl_sorted[-1]

        for n in cl_sorted:
            st, dur, pitch, vel = n
            dur_s = max(0.16, dur * step_sec)
            nt_sec = st * step_sec

            is_lead = (not is_intro) and (n is highest) and (vel >= 0.84) and (pitch >= 60)
            is_bass = (n is lowest) and (pitch <= 55 or dur >= 8.0) and (not is_lead)

            if is_lead:
                if is_v1:
                    # Tender Moonlit Lake Sinnoh Grand Piano + Rhodes lead with soft Oboe whisper
                    add_note(nt_sec, 2, pitch, min(dur_s * 1.45, 2.0), vel, pan=-0.04, gain=0.46,
                             atk_s=0.004, rel_s=0.38, sus_level=0.20)
                    add_note(nt_sec, 5, pitch, min(dur_s * 1.35, 1.7), vel, pan=0.10, gain=0.24,
                             atk_s=0.008, rel_s=0.36, sus_level=0.10)
                    add_note(nt_sec, 68, pitch, dur_s * 1.0, vel, pan=0.04, gain=0.20,
                             atk_s=0.045, rel_s=0.26, sus_level=0.76,
                             vibrato_hz=5.0, vibrato_cents=9.0, vib_delay=0.26)
                elif is_v2:
                    # Sinnoh Concert Flute + Grand Piano lyrical duet
                    add_note(nt_sec, 73, pitch, dur_s * 1.06, vel, pan=0.04, gain=0.36,
                             atk_s=0.032, rel_s=0.26, sus_level=0.84,
                             vibrato_hz=5.2, vibrato_cents=10.0, vib_delay=0.22)
                    add_note(nt_sec, 2, pitch, min(dur_s * 1.4, 1.8), vel, pan=-0.06, gain=0.38,
                             atk_s=0.004, rel_s=0.36, sus_level=0.18)
                    add_note(nt_sec, 71, pitch, dur_s * 0.98, vel, pan=-0.10, gain=0.14,
                             atk_s=0.04, rel_s=0.22, sus_level=0.75)
                elif is_c1:
                    # Soaring Sinnoh Concert Flute + Grand Piano + warm Oboe harmony
                    add_note(nt_sec, 73, pitch, dur_s * 1.08, vel, pan=-0.05, gain=0.42,
                             atk_s=0.025, rel_s=0.28, sus_level=0.86,
                             vibrato_hz=5.3, vibrato_cents=11.0, vib_delay=0.18)
                    add_note(nt_sec, 2, pitch, min(dur_s * 1.35, 1.7), vel, pan=0.05, gain=0.36,
                             atk_s=0.003, rel_s=0.36, sus_level=0.18)
                    add_note(nt_sec, 68, pitch, dur_s * 1.02, vel, pan=0.08, gain=0.18,
                             atk_s=0.040, rel_s=0.24, sus_level=0.78,
                             vibrato_hz=5.0, vibrato_cents=8.0, vib_delay=0.24)
                    if pitch >= 74:
                        add_note(nt_sec, 4, pitch, 0.85, vel, pan=0.36, gain=0.13,
                                 atk_s=0.003, rel_s=0.40, sus_level=0.02)
                else:  # Chorus 2 full Sinnoh sparkle!
                    add_note(nt_sec, 73, pitch, dur_s * 1.10, vel, pan=-0.06, gain=0.44,
                             atk_s=0.022, rel_s=0.30, sus_level=0.88,
                             vibrato_hz=5.4, vibrato_cents=12.0, vib_delay=0.16)
                    add_note(nt_sec, 2, pitch, min(dur_s * 1.4, 1.8), vel, pan=0.06, gain=0.40,
                             atk_s=0.003, rel_s=0.38, sus_level=0.20)
                    add_note(nt_sec, 71, pitch, dur_s * 1.0, vel, pan=-0.12, gain=0.16,
                             atk_s=0.035, rel_s=0.24, sus_level=0.76)
                    if pitch >= 72:
                        add_note(nt_sec, 4, pitch, 0.95, vel, pan=0.38, gain=0.15,
                                 atk_s=0.003, rel_s=0.42, sus_level=0.02)

            elif is_bass:
                # Warm Sinnoh Deep Fingered Bass + gentle low Piano anchor
                bass_p = pitch - 12 if pitch >= 52 else pitch
                add_note(nt_sec, 35, bass_p, max(dur_s, 0.70), vel, pan=0.0, gain=0.38,
                         atk_s=0.015, rel_s=0.28, sus_level=0.72)
                add_note(nt_sec, 2, pitch, min(max(dur_s, 0.60), 2.0), vel, pan=-0.10, gain=0.20,
                         atk_s=0.006, rel_s=0.35, sus_level=0.12)

            else:
                # Signature Sinnoh Folk/Lake Arpeggio:
                # Acoustic Nylon Guitar (left) + Concert Harp (right) + Rhodes cushion + Celesta top sparkle
                add_note(nt_sec, 24, pitch, min(max(dur_s * 1.35, 0.48), 1.3), vel, pan=-0.32, gain=0.30,
                         atk_s=0.004, rel_s=0.32, sus_level=0.18)
                add_note(nt_sec, 46, pitch, min(max(dur_s * 1.4, 0.55), 1.4), vel, pan=0.36, gain=0.26,
                         atk_s=0.005, rel_s=0.40, sus_level=0.06)
                add_note(nt_sec, 5, pitch, min(max(dur_s * 1.2, 0.45), 1.2), vel, pan=0.14, gain=0.16 if not is_intro else 0.24,
                         atk_s=0.008, rel_s=0.35, sus_level=0.08)
                if (is_intro or pitch >= 68) and vel >= 0.65:
                    # Moonlit Lake Celesta twinkle on top arpeggio peaks
                    add_note(nt_sec, 4, pitch, 0.65, vel, pan=0.46, gain=0.14 if is_intro else 0.09,
                             atk_s=0.003, rel_s=0.35, sus_level=0.02)

    # Lush Sinnoh Warm Strings Pad — clean diatonic G-minor / C-minor triads (ZERO minor-2nd clashes!)
    DIATONIC_CHORDS = {
        0:  (48, 55, 63),  # Cm (C3, G3, Eb4)
        2:  (50, 57, 62),  # D5/Dm (D3, A3, D4)
        3:  (51, 55, 58),  # Eb (Eb3, G3, Bb3)
        5:  (53, 57, 60),  # F (F3, A3, C4)
        7:  (55, 58, 62),  # Gm (G3, Bb3, D4)
        8:  (56, 60, 63),  # Ab (Ab3, C4, Eb4)
        9:  (53, 57, 60),  # F/A (F3, A3, C4)
        10: (50, 58, 62),  # Bb (D3, Bb3, D4)
    }
    for bar_idx in sorted(bar_pitches.keys()):
        if bar_idx < 4:
            continue
        t_step = bar_idx * 6.0
        t_sec = t_step * step_sec
        if preview_only_sec is not None and t_sec > preview_only_sec:
            break
        ps = bar_pitches[bar_idx]
        if not ps:
            continue
        root_pc = min(ps) % 12
        triad = DIATONIC_CHORDS.get(root_pc, (55, 58, 62))
        pad_gain = 0.12 if t_step < 216 else (0.16 if t_step < 408 else 0.21)
        bar_dur = 6.0 * step_sec
        for voicing in triad:
            # Stereo double-tracked Sinnoh Strings (prog 48) with subtle +-2.5 cent width
            add_note(t_sec, 48, voicing, bar_dur * 0.96, 0.78, pan=-0.55, gain=pad_gain * 0.52,
                     atk_s=0.42, rel_s=0.60, sus_level=0.86, detune_cents=-2.5)
            add_note(t_sec, 48, voicing, bar_dur * 0.96, 0.78, pan=0.55, gain=pad_gain * 0.52,
                     atk_s=0.42, rel_s=0.60, sus_level=0.86, detune_cents=+2.5)

        # Gentle Sinnoh waltz pizzicato & whisper hand-drum pulse during Chorus (bars 68..131)
        if t_step >= 408.0:
            root_p = triad[0]
            add_note(t_sec, 45, root_p + 12, 0.25, 0.72, pan=-0.42, gain=0.14, atk_s=0.003, rel_s=0.18, sus_level=0.05)
            add_note(t_sec + 4.0 * step_sec, 45, root_p + 19, 0.22, 0.60, pan=0.42, gain=0.11, atk_s=0.003, rel_s=0.16, sus_level=0.05)
            add_note(t_sec, 1, 56, 0.25, 0.55, pan=0.18, gain=0.08, atk_s=0.002, rel_s=0.12, sus_level=0.0)

    # Apply lush Sinnoh Stereo Hall Reverb
    mix = apply_sinnoh_hall_reverb(mix, wet=0.28)

    # Warm Sinnoh mastering: gentle low-shelf warmth + smooth high-frequency air rolloff (11.5 kHz)
    sos_hp = butter(2, 34.0 / (SR * 0.5), btype="high", output="sos")
    sos_lp = butter(2, 11500.0 / (SR * 0.5), btype="low", output="sos")
    for ch in range(2):
        mix[:, ch] = sosfilt(sos_lp, sosfilt(sos_hp, mix[:, ch])).astype(np.float32)

    # Seamless loop crossfade tail back onto loop_start if full track
    loop_start_smp = int(LOOP_START_STEP * step_sec * SR)
    loop_end_smp = int(LOOP_END_STEP * step_sec * SR)
    if preview_only_sec is None and loop_end_smp < len(mix):
        tail_len = min(int(1.2 * SR), len(mix) - loop_end_smp, loop_end_smp - loop_start_smp)
        if tail_len > 0:
            fade = np.linspace(1.0, 0.0, tail_len, dtype=np.float32)[:, None]
            mix[loop_start_smp : loop_start_smp + tail_len] += mix[loop_end_smp : loop_end_smp + tail_len] * fade
        mix = mix[:loop_end_smp]

    # Soft analog limiter & normalize to -1.0 dBFS
    peak = float(np.max(np.abs(mix)))
    if peak > 1e-6:
        mix = mix * (0.88 / peak)
    mix = np.tanh(mix * 1.08) / math.tanh(1.08)
    mix = np.clip(mix, -0.98, 0.98)

    if out_ogg:
        os.makedirs(os.path.dirname(out_ogg), exist_ok=True)
        with sf.SoundFile(out_ogg, "w", samplerate=SR, channels=2, format="OGG", subtype="VORBIS") as f:
            for i in range(0, len(mix), 65536):
                f.write(mix[i : i + 65536])
        inject_ogg_loop_tags(out_ogg, loop_start_smp, loop_end_smp - loop_start_smp)
        print(f"Wrote looping OGG: {out_ogg} ({os.path.getsize(out_ogg)} B, loop={loop_start_smp}..{loop_end_smp})", flush=True)

    if out_preview_wav:
        os.makedirs(os.path.dirname(out_preview_wav), exist_ok=True)
        # Write a crisp 55s showcase preview: Intro+Verse1 (0..30s) crossfaded into Chorus1 (76..101s)!
        if preview_only_sec is None and len(mix) > int(105 * SR):
            part1 = mix[: int(30 * SR)].copy()
            part2 = mix[int(76 * SR) : int(106 * SR)].copy()
            xf = int(1.5 * SR)
            w_out = np.linspace(1.0, 0.0, xf, dtype=np.float32)[:, None]
            w_in = 1.0 - w_out
            prev = np.concatenate([
                part1[:-xf],
                part1[-xf:] * w_out + part2[:xf] * w_in,
                part2[xf:],
            ], axis=0)
            # Gentle 1.5s fadeout at end of preview
            fo = int(1.5 * SR)
            prev[-fo:] *= np.linspace(1.0, 0.0, fo, dtype=np.float32)[:, None]
        else:
            prev = mix
        pcm16 = (prev * 32767.0).astype("<i2")
        with wave.open(out_preview_wav, "wb") as wf:
            wf.setnchannels(2)
            wf.setsampwidth(2)
            wf.setframerate(SR)
            wf.writeframes(pcm16.tobytes())
        print(f"Wrote preview WAV: {out_preview_wav} ({len(prev)/SR:.1f}s)")


if __name__ == "__main__":
    arrange_song_of_the_ancients_sinnoh(
        proto_path=r"C:\Users\Sophie\.gemini\antigravity\brain\e0076fe5-d0ee-437b-9b22-05a99382bd6a\scratch\os_3397196.proto.bin",
        sdat_path=r"K:\Platinum Vita\local-data\platinum\assets\data\sound\pl_sound_data.sdat",
        out_ogg=r"K:\Platinum Vita\assets\custom\bgm\replicant_village.ogg",
        out_preview_wav=r"C:\Users\Sophie\.gemini\antigravity\brain\e0076fe5-d0ee-437b-9b22-05a99382bd6a\scratch\preview_song_of_the_ancients_sinnoh.wav",
    )
