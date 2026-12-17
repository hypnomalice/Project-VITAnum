#!/usr/bin/env python3
"""
Project VITAnum — Authentic Pokémon Platinum Reimagined BGM Arranger
===================================================================
Instead of literally replaying solo-piano MIDIs through mismatched GM guesses,
this arranger extracts the TRUE melodies and chord progressions from each song
and composes genuine Pokémon Platinum multi-track DS arrangements modeled
directly after official Platinum SSEQ orchestrations:

  1. replicant_village.ogg (Song of the Ancients — Devola)
     -> BANK 701 (BANK_BGM_FIELD), modeled on Twinleaf Night + Lake Verity:
        Clarinet (p71), Lake Oboe (p68), Concert Flute (p73), Grand Piano (p2),
        Soft EP (p4/p5), Concert Harp (p46), Vibraphone (p11), Glockenspiel (p9),
        Warm Strings (p48), Upright Bass (p32), Soft Brushes/Conga/Triangle (p1).

  2. ruined_city.ogg (Kuroi Uta — Drakengard 3)
     -> BANK 703 (BANK_BGM_DUNGEON), modeled on Distortion World + Mt. Coronet + Lake:
        Fragile Grand Piano (p2), Concert Harp (p46), Weeping Oboe (p68),
        Smooth Strings Ensemble (p48), Warm French Horn (p60), Deep Sub-Strings,
        Vibraphone halo (p11), distant Tubular Bell (p14). Hushed orchestral silence.

  3. battle_zero.ogg (Growing Wings — Drakengard, Zero's Endgame Boss Theme)
     -> BANK 702 (BANK_BGM_BATTLE), modeled on Champion Cynthia + Cyrus + Giratina:
        Cynthia Synth Bass (p39) + Slap Bass (p37), Cynthia Saw Lead (p20),
        Battle Strings (p48), French Horn (p60), Battle Trumpet (p56),
        Trombone stabs (p57), Cynthia Battle Organ (p17/p18), Cyrus Battle Harp (p46),
        Cynthia Piano (p2), Orchestra Hit (p55), Timpani (p47),
        Battle Drum Kit (p1) + Cynthia Rock Snare (p16).
"""
import math
import os
import sys
import wave
from collections import Counter
import mido
import numpy as np
from scipy.signal import butter, sosfilt
import soundfile as sf

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from platinum_sdat_audio import SDAT, resolve_instrument, ds_adsr_to_sec
from sinnoh_bgm_arranger import load_onlinesequencer_proto, inject_ogg_loop_tags

SR = 44100
SDAT_PATH = r"K:\Platinum Vita\local-data\platinum\assets\data\sound\pl_sound_data.sdat"
BGM_DIR = r"K:\Platinum Vita\assets\custom\bgm"
SCRATCH_DIR = r"C:\Users\Sophie\.gemini\antigravity\brain\e0076fe5-d0ee-437b-9b22-05a99382bd6a\scratch"

# ==============================================================================
# COHESIVE NINTENDO DS PLATINUM SYNTH ENGINE (Native SBNK ADSR + Clean Room)
# ==============================================================================
def synth_ds_note(bank, prog, key, dur_s, vel=0.85, pan=0.0, gain=1.0,
                  atk_scale=1.0, rel_min=0.045, rel_max=0.45, rel_scale=2.2,
                  sus_override=None, atk_override=None, rel_override=None,
                  vibrato_hz=0.0, vibrato_cents=0.0, vib_delay=0.20,
                  bend_from_semi=0.0, bend_time=0.06):
    """Authentic Platinum SBNK playback honoring native DS envelopes so voices mesh."""
    p = resolve_instrument(bank, prog, key)
    if not p or p["ft"] != 1:
        return None
    swav = bank["swars"][p["swar"]][p["swav"]]
    pcm = swav.pcm
    if len(pcm) < 4:
        return None

    # Use native DS SBNK ADSR so every voice shares Platinum's acoustic DNA!
    nat_atk = ds_adsr_to_sec(p["atk"], "atk")
    nat_dec = ds_adsr_to_sec(p["dec"], "dec")
    nat_sus = p["sus"] / 127.0
    nat_rel = ds_adsr_to_sec(p["rel"], "rel")

    atk = max(0.002, nat_atk * atk_scale) if atk_override is None else atk_override
    dec = max(0.025, nat_dec)
    sus = nat_sus if sus_override is None else sus_override
    rel = max(rel_min, min(rel_max, nat_rel * rel_scale)) if rel_override is None else rel_override

    n_hold = max(8, int(dur_s * SR))
    n_rel = max(8, int(rel * SR))
    n = n_hold + n_rel

    base_ratio = (swav.sr / SR) * (2.0 ** ((key - p["root"]) / 12.0))
    need_mod = (vibrato_hz > 0.0 and vibrato_cents > 0.0 and dur_s > vib_delay + 0.08) or (abs(bend_from_semi) > 0.01)
    if need_mod:
        t_arr = np.arange(n, dtype=np.float64) / SR
        cents = np.zeros(n, dtype=np.float64)
        if abs(bend_from_semi) > 0.01:
            bt = max(0.015, bend_time)
            cents += (bend_from_semi * 100.0) * np.maximum(0.0, 1.0 - t_arr / bt)
        if vibrato_hz > 0.0 and vibrato_cents > 0.0 and dur_s > vib_delay + 0.08:
            ramp = np.clip((t_arr - vib_delay) / 0.22, 0.0, 1.0)
            cents += ramp * vibrato_cents * np.sin(2.0 * np.pi * vibrato_hz * np.maximum(0.0, t_arr - vib_delay))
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

    # Smooth cubic interpolation (preserves authentic DS sample grit without harsh aliasing)
    i1 = pos.astype(np.int32)
    f = (pos - i1).astype(np.float32)
    max_i = len(pcm) - 1
    i0 = np.maximum(0, i1 - 1)
    i2 = np.minimum(max_i, i1 + 1)
    i3 = np.minimum(max_i, i1 + 2)
    y0, y1, y2, y3 = pcm[i0], pcm[i1], pcm[i2], pcm[i3]
    sig = (((-0.5 * y0 + 1.5 * y1 - 1.5 * y2 + 0.5 * y3) * f
            + (y0 - 2.5 * y1 + 2.0 * y2 - 0.5 * y3)) * f
           + (-0.5 * y0 + 0.5 * y2)) * f + y1
    if valid_mask is not None:
        sig *= valid_mask.astype(np.float32)

    # Native DS-style ADSR envelope (exponential decay, smooth release)
    env = np.empty(n, dtype=np.float32)
    n_atk = min(n_hold, max(1, int(atk * SR)))
    env[:n_atk] = np.linspace(0.0, 1.0, n_atk, dtype=np.float32)
    if n_hold > n_atk:
        rem = n_hold - n_atk
        t_dec = np.arange(rem, dtype=np.float32) / SR
        # Match DS decay feel: sustained instruments hold cleanly, percussive instruments ring naturally
        tau = max(0.05, dec * (1.35 if sus < 0.05 else 0.90))
        env[n_atk:n_hold] = sus + (1.0 - sus) * np.exp(-t_dec / tau)
    end_lvl = float(env[n_hold - 1])
    t_r = np.linspace(0.0, 1.0, n_rel, dtype=np.float32)
    env[n_hold:] = end_lvl * np.power(1.0 - t_r, 1.6)

    # DS velocity curve (~vel^1.35)
    amp = (max(0.05, min(1.2, float(vel))) ** 1.35) * float(gain)
    sig *= env * amp

    # Incorporate subtle instrument native pan if drum kit
    eff_pan = pan
    if prog in (1, 6, 16) and p["pan"] != 64:
        eff_pan = max(-0.85, min(0.85, pan + (p["pan"] - 64) / 128.0 * 0.45))

    ang = (max(-1.0, min(1.0, eff_pan)) + 1.0) * (math.pi * 0.25)
    return sig * math.cos(ang), sig * math.sin(ang)


def add_note(mix, bank, t_sec, prog, key, dur_s, vel=0.85, pan=0.0, gain=1.0, **kw):
    s0 = int(t_sec * SR)
    total = len(mix)
    if s0 < 0 or s0 >= total or dur_s <= 0.005:
        return
    res = synth_ds_note(bank, prog, key, dur_s, vel=vel, pan=pan, gain=gain, **kw)
    if res is None:
        return
    L, R = res
    end = min(total, s0 + len(L))
    cnt = end - s0
    if cnt > 0:
        mix[s0:end, 0] += L[:cnt]
        mix[s0:end, 1] += R[:cnt]


def apply_ds_room(stereo, wet=0.12, decay=0.48, lp_send=4800.0):
    """Tight, clean Nintendo DS acoustic space (glues instruments WITHOUT muddying them)."""
    if wet <= 0.001:
        return stereo
    n = stereo.shape[0]
    mono = 0.5 * (stereo[:, 0] + stereo[:, 1])
    sos_lp = butter(2, lp_send / (SR * 0.5), btype="low", output="sos")
    sos_hp = butter(1, 220.0 / (SR * 0.5), btype="high", output="sos")
    send = sosfilt(sos_hp, sosfilt(sos_lp, mono)).astype(np.float32)

    def short_comb(delay_ms, fb):
        d = int(delay_ms * SR / 1000.0)
        acc = np.zeros(n, dtype=np.float32)
        sos_d = butter(1, 0.32, btype="low", output="sos")
        tap = send.copy()
        for k in range(1, 10):
            sh = k * d
            if sh >= n:
                break
            tap = sosfilt(sos_d, tap).astype(np.float32) * fb
            acc[sh:] += tap[: n - sh]
        return acc

    rev_l = (short_comb(19.3, decay) + short_comb(27.1, decay * 0.96) + short_comb(35.7, decay * 0.92)) * 0.34
    rev_r = (short_comb(21.7, decay) + short_comb(29.9, decay * 0.96) + short_comb(38.3, decay * 0.92)) * 0.34
    pd = int(0.011 * SR)
    out = stereo.copy()
    out[pd:, 0] += rev_l[: n - pd] * wet
    out[pd:, 1] += rev_r[: n - pd] * wet
    return out


def master_and_export(mix, loop_start_smp, loop_end_smp, out_ogg, out_preview_wav,
                      wet=0.12, decay=0.48, lp_hz=12500.0, hp_hz=32.0,
                      glue_drive=0.0, target_peak=0.86, preview_slices=None):
    mix = apply_ds_room(mix, wet=wet, decay=decay)

    # Clean DS-cohesive band shaping (keeps clarity + removes sub-rumble / harsh fizz)
    sos_hp = butter(2, hp_hz / (SR * 0.5), btype="high", output="sos")
    sos_lp = butter(2, lp_hz / (SR * 0.5), btype="low", output="sos")
    for ch in range(2):
        mix[:, ch] = sosfilt(sos_lp, sosfilt(sos_hp, mix[:, ch])).astype(np.float32)

    # Seamless loop wrap of tail into loop_start
    if loop_end_smp < len(mix):
        tail_len = min(int(1.2 * SR), len(mix) - loop_end_smp, loop_end_smp - loop_start_smp)
        if tail_len > 0:
            fade = np.linspace(1.0, 0.0, tail_len, dtype=np.float32)[:, None]
            mix[loop_start_smp : loop_start_smp + tail_len] += mix[loop_end_smp : loop_end_smp + tail_len] * fade
        mix = mix[:loop_end_smp]

    peak = float(np.max(np.abs(mix)))
    if peak > 1e-6:
        mix = mix * (target_peak / peak)
    if glue_drive > 0.0:
        mix = np.tanh(mix * (1.0 + glue_drive)) / math.tanh(1.0 + glue_drive)
        mix *= target_peak / max(1e-6, float(np.max(np.abs(mix))))
    mix = np.clip(mix, -0.96, 0.96)

    os.makedirs(os.path.dirname(out_ogg), exist_ok=True)
    with sf.SoundFile(out_ogg, "w", samplerate=SR, channels=2, format="OGG", subtype="VORBIS") as f:
        for i in range(0, len(mix), 65536):
            f.write(mix[i : i + 65536])
    inject_ogg_loop_tags(out_ogg, loop_start_smp, loop_end_smp - loop_start_smp)
    rms = float(np.sqrt(np.mean(mix ** 2)))
    print(f"OGG: {os.path.basename(out_ogg)} ({os.path.getsize(out_ogg):,} B) | dur={len(mix)/SR:.2f}s | peak={20*math.log10(max(1e-6,float(np.max(np.abs(mix))))):.2f}dB rms={20*math.log10(max(1e-6,rms)):.2f}dB | loop={loop_start_smp}..{loop_end_smp}", flush=True)

    if out_preview_wav:
        os.makedirs(os.path.dirname(out_preview_wav), exist_ok=True)
        if preview_slices:
            parts = []
            for sa, sb in preview_slices:
                ia, ib = int(sa * SR), min(len(mix), int(sb * SR))
                if ib > ia + SR:
                    parts.append(mix[ia:ib].copy())
            prev = parts[0]
            xf = int(1.0 * SR)
            for nxt in parts[1:]:
                w_out = np.linspace(1.0, 0.0, xf, dtype=np.float32)[:, None]
                prev = np.concatenate([prev[:-xf], prev[-xf:] * w_out + nxt[:xf] * (1.0 - w_out), nxt[xf:]], axis=0)
            fo = min(int(1.2 * SR), len(prev) // 4)
            prev[-fo:] *= np.linspace(1.0, 0.0, fo, dtype=np.float32)[:, None]
        else:
            prev = mix
        with wave.open(out_preview_wav, "wb") as wf:
            wf.setnchannels(2); wf.setsampwidth(2); wf.setframerate(SR)
            wf.writeframes((prev * 32767.0).astype("<i2").tobytes())
        print(f"WAV: {os.path.basename(out_preview_wav)} ({len(prev)/SR:.1f}s)", flush=True)


def load_midi_notes(path):
    mid = mido.MidiFile(path)
    tpb = mid.ticks_per_beat
    tempo = 500000
    orig_bpm = 120.0
    got_bpm = False
    t_tick = 0
    active = {}
    notes = []
    for msg in mido.merge_tracks(mid.tracks):
        t_tick += msg.time
        if msg.type == "set_tempo":
            tempo = msg.tempo
            if not got_bpm:
                orig_bpm = 60e6 / tempo
                got_bpm = True
        elif msg.type == "note_on" and msg.velocity > 0:
            key = (getattr(msg, "channel", 0), msg.note)
            if key in active:
                b0, vel = active.pop(key)
                notes.append((b0, max(0.06, t_tick / tpb - b0), msg.note, vel / 127.0))
            active[key] = (t_tick / tpb, msg.velocity)
        elif msg.type == "note_off" or (msg.type == "note_on" and msg.velocity == 0):
            key = (getattr(msg, "channel", 0), msg.note)
            if key in active:
                b0, vel = active.pop(key)
                notes.append((b0, max(0.06, t_tick / tpb - b0), msg.note, vel / 127.0))
    for (_, pitch), (b0, vel) in active.items():
        notes.append((b0, 0.5, pitch, vel / 127.0))
    notes.sort(key=lambda x: (x[0], x[2]))
    return orig_bpm, notes


# Chord template matcher for accurate harmonic extraction (no wrong bass guesses!)
CHORD_TEMPLATES = {
    "maj":   (0, 4, 7),
    "min":   (0, 3, 7),
    "maj7":  (0, 4, 7, 11),
    "min7":  (0, 3, 7, 10),
    "dom7":  (0, 4, 7, 10),
    "sus4":  (0, 5, 7),
    "dim":   (0, 3, 6),
}

def fit_chord(pitches, preferred_roots=None, default=(0, "min"), bass_pc=None):
    """Fit the cleanest triad/7th chord from a set of MIDI pitches in a bar."""
    if not pitches:
        return default
    pcs = Counter(p % 12 for p in pitches)
    low_pc = bass_pc if bass_pc is not None else (min(pitches) % 12)
    best = (default, -999.0)
    for root in range(12):
        for qual in ("min", "maj", "min7", "maj7", "dom7"):
            tones = set((root + iv) % 12 for iv in CHORD_TEMPLATES[qual])
            score = 0.0
            for pc, cnt in pcs.items():
                if pc == root:
                    score += 2.6 * cnt
                elif pc in tones:
                    score += 1.6 * cnt
                else:
                    score -= 1.4 * cnt
            if root == low_pc:
                score += 3.2 if bass_pc is not None else 2.2
            if preferred_roots and root in preferred_roots:
                score += 0.6
            if qual in ("min", "maj"):
                score += 0.35
            if score > best[1]:
                best = ((root, qual), score)
    return best[0]


def chord_voicing(root_pc, qual, base_oct=48):
    """Return clean Sinnoh keyboard voicing (root, 3rd, 5th, color) around base_oct."""
    ivs = CHORD_TEMPLATES.get(qual, (0, 3, 7))
    r = base_oct + ((root_pc - base_oct) % 12)
    if r > base_oct + 7:
        r -= 12
    return [r + iv for iv in ivs[:3]]


# ==============================================================================
# 1. REPLICANT VILLAGE — SONG OF THE ANCIENTS (DEVOLA)
#    Genuine Pokémon Platinum "Lake Verity / Twinleaf Night" Arrangement!
#    Uses the clean 2-track MIDI (Track 0 = Vocal Melody, Track 1 = Exact 6/8 Harmony)
# ==============================================================================
def load_midi_tracks(path):
    """Load a multi-track MIDI file keeping each track's notes cleanly separated."""
    mid = mido.MidiFile(path)
    tpb = mid.ticks_per_beat
    tracks = []
    for tr in mid.tracks:
        t = 0
        active = {}
        ns = []
        for msg in tr:
            t += msg.time
            if msg.type == "note_on" and msg.velocity > 0:
                if msg.note in active:
                    b0, vel = active.pop(msg.note)
                    ns.append((b0, max(0.06, t / tpb - b0), msg.note, vel / 127.0))
                active[msg.note] = (t / tpb, msg.velocity)
            elif msg.type == "note_off" or (msg.type == "note_on" and msg.velocity == 0):
                if msg.note in active:
                    b0, vel = active.pop(msg.note)
                    ns.append((b0, max(0.06, t / tpb - b0), msg.note, vel / 127.0))
        for pitch, (b0, vel) in active.items():
            ns.append((b0, 0.5, pitch, vel / 127.0))
        ns.sort(key=lambda x: (x[0], x[2]))
        tracks.append(ns)
    return tracks


def render_replicant_village(sdat):
    midi_path = r"C:\Users\Sophie\.gemini\antigravity\brain\e0076fe5-d0ee-437b-9b22-05a99382bd6a\.user_uploaded\media_1797217663611_46fbd8c5.mid"
    tr0, tr1 = load_midi_tracks(midi_path)

    # Flowing, gentle Sinnoh lakeside 6/8 waltz (78 BPM -> 3.0 quarter beats/bar = 2.308s/bar?
    # Wait: in 6/8 at dotted-quarter = 52 BPM -> quarter = 78 BPM, 1 bar of 3.0 quarter beats = 2.308s,
    # or at 81 BPM original MIDI tempo -> 3.0 beats = 2.222s/bar; let's verify!
    # Actually 6 eighth notes per bar = 3.0 quarter beats; at 81 BPM -> 1.11s per 3 eighth notes -> 2.22s/bar,
    # which is slightly slow — Song of the Ancients Devola is ~126 eighth-note-beat / ~63 dotted-quarter -> ~95 BPM in quarter-note grid!
    # Wait: original MIDI was 81.0 BPM -> 128 bars * 3.0 / 81 * 60 = 284s; original Devola OST is 3:04 = 184s for 128 bars -> ~125 BPM!
    # Let's check exact Devola feel: 1 bar = 1.44s -> 6 eighth notes at 0.24s each = 125 BPM quarter-note grid (dotted quarter = 83 BPM)!
    bpm = 122.0
    beat_sec = 60.0 / bpm  # 0.4918s per quarter beat -> 1.475s per 6/8 bar (exact warm Song of the Ancients lilt!)
    BAR_BEATS = 3.0
    LOOP_START_BAR = 2     # Bar 2 (immediately after iconic 2-bar D-Eb-Bb acoustic intro!)
    LOOP_END_BAR = 128     # Bar 128 (Bar 127 is G7sus4->G7, resolving seamlessly into Bar 2 Cm7!)
    LOOP_START_BEAT = LOOP_START_BAR * BAR_BEATS
    LOOP_END_BEAT = LOOP_END_BAR * BAR_BEATS

    # --- STEP A: Extract clean Vocal Melody + optional inner harmony from Track 0 ---
    # Group simultaneous onsets in Track 0 (bars 2..127)
    t0_main = [n for n in tr0 if LOOP_START_BEAT - 0.05 <= n[0] < LOOP_END_BEAT - 0.05]
    clusters = []
    for n in t0_main:
        if clusters and abs(n[0] - clusters[-1][0][0]) <= 0.16:
            clusters[-1].append(n)
        else:
            clusters.append([n])

    clean_mel = []   # [beat, dur_b, pitch, vel]
    inner_harm = []  # [beat, dur_b, pitch, vel] (gentle 2nd voice when Track 0 has a duet chord!)
    for cl in clusters:
        b0 = cl[0][0]
        hi = max(cl, key=lambda x: x[2])
        clean_mel.append([b0, max(0.35, hi[1]), hi[2], hi[3]])
        if len(cl) >= 2:
            lo = min(cl, key=lambda x: x[2])
            if 3 <= (hi[2] - lo[2]) <= 12 and lo[2] >= 60:
                inner_harm.append([b0, max(0.35, lo[1]), lo[2], lo[3]])

    # Smooth legato vocal durations so notes sing naturally without premature cutoff
    for i in range(len(clean_mel)):
        nxt = clean_mel[i + 1][0] if i + 1 < len(clean_mel) else LOOP_END_BEAT
        gap = max(0.25, nxt - clean_mel[i][0])
        clean_mel[i][1] = min(max(clean_mel[i][1] * 1.04, 0.42), min(gap * 0.96, 3.0))

    # --- STEP B: Extract EXACT Bassline & True Arpeggio/Harmony per bar from Track 1! ---
    # Preserves Keiichi Okabe's exact slash chords (Cm7/Bb, Abmaj7/G, G7/D, C7/E, Dm7b5)!
    bar_lh = {b: [] for b in range(LOOP_END_BAR)}
    for n in tr1:
        b = int((n[0] + 0.02) // BAR_BEATS)
        if 0 <= b < LOOP_END_BAR:
            bar_lh[b].append(n)

    bar_bass = {}
    bar_pad_notes = {}
    prev_bass = 48  # C3
    for b in range(LOOP_END_BAR):
        ns = bar_lh[b]
        # True bass note in this bar (lowest note <= E3/52, usually held at beat 0.0)
        low_cands = [x[2] for x in ns if x[2] <= 55 and (x[0] - b * BAR_BEATS) < 0.35]
        if low_cands:
            bass_p = min(low_cands)
            prev_bass = bass_p
        else:
            # 2-bar sustaining chord (like bar 5, 7, 9 where bass held from previous bar!)
            bass_p = prev_bass
        bar_bass[b] = bass_p

        # Upper chord tones in Track 1 for smooth Strings / EP pad (exact MIDI harmony!)
        upper = sorted(set(x[2] for x in ns if x[2] > bass_p and x[2] <= 69))
        if len(upper) >= 2:
            bar_pad_notes[b] = upper[:3]
        else:
            # Fallback clean minor/major triad above bass
            bar_pad_notes[b] = [bass_p + 7, bass_p + 12, bass_p + 15]

    # --- STEP C: Compose genuine Pokémon Platinum BANK 701 Village Arrangement! ---
    bank701 = sdat.load_bank(701)
    total_sec = (LOOP_END_BEAT + 6.0) * beat_sec
    mix = np.zeros((int(total_sec * SR), 2), dtype=np.float32)

    # 0. ICONIC 2-BAR INTRO (Bars 0..1): Exact D4-Eb4-Bb4 motif on Sparkling Sinnoh Harp + Vibes + Glock!
    for b0, dur_b, pitch, vel in tr0:
        if b0 >= LOOP_START_BEAT - 0.05:
            break
        t0 = b0 * beat_sec
        add_note(mix, bank701, t0, 46, pitch, max(0.55, dur_b * 1.4) * beat_sec,
                 vel=0.76, pan=-0.24, gain=0.28, rel_override=0.34)
        add_note(mix, bank701, t0 + 0.012, 11, pitch, max(0.55, dur_b * 1.3) * beat_sec,
                 vel=0.64, pan=0.28, gain=0.18, rel_override=0.38)
        if (b0 % 1.5) < 0.08:
            add_note(mix, bank701, t0, 9, pitch + 12, 0.75 * beat_sec,
                     vel=0.58, pan=0.40, gain=0.11, rel_override=0.34)
    # Soft sustaining Harp/EP bass chord under intro bars 0..1
    add_note(mix, bank701, 0.0, 5, 48, 5.8 * beat_sec, vel=0.64, pan=0.0, gain=0.16, rel_override=0.42)
    add_note(mix, bank701, 0.0, 5, 55, 5.8 * beat_sec, vel=0.60, pan=0.20, gain=0.14, rel_override=0.42)
    add_note(mix, bank701, 0.0, 32, 36, 5.6 * beat_sec, vel=0.72, pan=0.0, gain=0.28, rel_override=0.30)

    # 1. AUTHENTIC TRACK 1 6/8 ARPEGGIO -> SILKY SINNOH CONCERT HARP (p46) + WARM RHODES (p5)!
    # Playing the ACTUAL Track 1 notes on Harp preserves 100% of Devola's harmonic beauty!
    for b in range(LOOP_START_BAR, LOOP_END_BAR):
        ns = bar_lh[b]
        is_c1 = 34 <= b < 65
        is_c2 = b >= 97
        is_chorus = is_c1 or is_c2
        harp_g = 0.21 if not is_chorus else 0.18
        for b0, dur_b, pitch, vel in ns:
            t0 = b0 * beat_sec
            off = b0 - b * BAR_BEATS
            # Lift very low bass notes up an octave for Harp so Upright Bass owns the low end cleanly!
            hp = pitch + 12 if pitch < 48 else pitch
            # Gentle 6/8 dynamic lilt (beats 0.0 and 1.5 slightly warmer)
            v_arp = 0.74 if off < 0.08 else (0.68 if abs(off - 1.5) < 0.08 else 0.56)
            add_note(mix, bank701, t0, 46, hp, max(0.85, min(dur_b, 1.5)) * beat_sec,
                     vel=v_arp, pan=-0.30, gain=harp_g, rel_override=0.30)

    # 2. COMPOSED SINNOH LAKE/TWINLEAF ENSEMBLE BED (Upright Bass, EP/Vibes, Strings, Soft Percussion)
    for b in range(LOOP_START_BAR, LOOP_END_BAR):
        b0 = b * BAR_BEATS
        t0 = b0 * beat_sec
        bass_p = bar_bass[b]
        pad_ps = bar_pad_notes[b]

        is_v1 = 2 <= b < 18        # Cycle 1 Verse 1 (intimate Lake Flute + Harp + Upright Bass)
        is_v2 = 18 <= b < 34       # Cycle 1 Verse 2 (warm Piano + Rhodes + soft Strings enter)
        is_c1 = 34 <= b < 65       # Cycle 1 Chorus (lush Strings + gentle Oboe/Flute + full groove)
        is_v3 = 65 <= b < 81       # Cycle 2 Verse 1 (soft Clarinet/Flute + Vibraphone shimmer)
        is_v4 = 81 <= b < 97       # Cycle 2 Verse 2 (Piano + Glockenspiel/Vibes sparkle + Strings)
        is_c2 = b >= 97            # Cycle 2 Final Chorus (full nostalgic Sinnoh Lake climax!)
        is_chorus = is_c1 or is_c2

        # A. WARM UPRIGHT ACOUSTIC BASS (p32) locked to the EXACT slash-chord bassline!
        bp = bass_p
        while bp > 47:
            bp -= 12
        while bp < 33:
            bp += 12
        # Check if next bar changes bass for a gentle Twinleaf walking pickup on beat 2.5!
        nxt_b = bar_bass.get(b + 1, bass_p)
        add_note(mix, bank701, t0, 32, bp, 2.35 * beat_sec,
                 vel=0.84 if not is_chorus else 0.88, pan=0.0, gain=0.38, rel_override=0.22)
        if b % 2 == 1 and nxt_b != bass_p:
            # Subtle 5th / passing pickup on last eighth note of bar
            walk_p = bp + 7 if bp + 7 <= 50 else bp - 5
            add_note(mix, bank701, (b0 + 2.5) * beat_sec, 32, walk_p, 0.55 * beat_sec,
                     vel=0.66, pan=0.0, gain=0.28, rel_override=0.16)

        # B. SOFT RHODES / ELECTRIC PIANO (p5) & SHIMMERING VIBRAPHONE (p11) (Lake Verity cushion!)
        ep_g = 0.14 if not is_chorus else 0.12
        for idx_p, vp in enumerate(pad_ps[:2]):
            ep_p = vp + 12 if vp < 55 else vp
            add_note(mix, bank701, t0, 5, ep_p, 1.8 * beat_sec,
                     vel=0.64, pan=0.26 + 0.06 * idx_p, gain=ep_g, rel_override=0.36)
        if b % 2 == 0 or is_v3 or is_v4:
            # Delicate Lake Verity Vibraphone sparkle on the 6/8 second half (beat 1.5 & 2.5)
            v_hi = pad_ps[-1] + 12 if pad_ps[-1] < 67 else pad_ps[-1]
            add_note(mix, bank701, (b0 + 1.5) * beat_sec, 11, v_hi, 1.4 * beat_sec,
                     vel=0.64, pan=0.36, gain=0.13 if not is_v3 else 0.16, rel_override=0.38)

        # C. STARLIGHT GLOCKENSPIEL (p9) droplets on phrase peaks in V4 & C2!
        if (is_v4 or is_c2) and (b % 4 == 2):
            g_p = pad_ps[-1] + 12
            while g_p < 76:
                g_p += 12
            add_note(mix, bank701, t0, 9, min(91, g_p), 1.0 * beat_sec,
                     vel=0.58, pan=0.42, gain=0.10, rel_override=0.34)

        # D. BREATHING SINNOH STRINGS ENSEMBLE (p48) — warm, smooth, never muddy!
        if is_v2 or is_c1 or is_v4 or is_c2:
            str_g = 0.085 if (is_v2 or is_v4) else (0.145 if is_c1 else 0.175)
            # Clean 2-voice cello/viola cushion locked to Track 1's actual harmony
            p_lo = pad_ps[0] + (12 if pad_ps[0] < 55 else 0)
            p_hi = pad_ps[-1] + (12 if pad_ps[-1] < 60 else 0)
            add_note(mix, bank701, t0, 48, p_lo, 2.9 * beat_sec,
                     vel=0.70, pan=-0.42, gain=str_g, atk_override=0.11, rel_override=0.38)
            if p_hi != p_lo:
                add_note(mix, bank701, t0, 48, p_hi, 2.9 * beat_sec,
                         vel=0.68, pan=0.42, gain=str_g * 0.90, atk_override=0.13, rel_override=0.38)

        # E. DELICATE TWINLEAF NIGHT / LAKE PERCUSSION (BANK 701 prog 1) — gentle 6/8 living pulse!
        # Soft heartbeat kick on beat 0.0
        add_note(mix, bank701, t0, 1, 36, 0.24, vel=0.54 if is_v1 else (0.68 if is_chorus else 0.60), pan=0.0, gain=0.19)
        # Soft Twinleaf Night brushed conga lilt on 6/8 beats (1.0, 1.5, 2.5)
        add_note(mix, bank701, (b0 + 1.0) * beat_sec, 1, 64, 0.18, vel=0.38, pan=-0.18, gain=0.11)
        add_note(mix, bank701, (b0 + 1.5) * beat_sec, 1, 63, 0.20, vel=0.50, pan=0.16, gain=0.14)
        add_note(mix, bank701, (b0 + 2.5) * beat_sec, 1, 64, 0.18, vel=0.38, pan=-0.16, gain=0.10)
        if is_chorus:
            # Gentle Lake/Twinleaf closed hat 6/8 whisper
            for h_off in (0.0, 0.5, 1.0, 1.5, 2.0, 2.5):
                add_note(mix, bank701, (b0 + h_off) * beat_sec, 1, 42, 0.12,
                         vel=0.42 if h_off in (0.0, 1.5) else 0.26, pan=0.24, gain=0.085)
        if b % 4 == 2:
            # Sparkling Twinleaf Triangle on phrase starts
            add_note(mix, bank701, t0, 1, 81, 0.55, vel=0.54, pan=0.32, gain=0.10)

        # F. SINNOH CALL-AND-RESPONSE COUNTER-MELODY in the empty vocal breath bars (bars 5, 9, 21, 25, 68, 72, 84, 88)!
        if b in (5, 9, 21, 25, 68, 72, 84, 88):
            cm_prog = 2 if (is_v1 or is_v3) else 73
            p_top = pad_ps[-1] + 12 if pad_ps[-1] < 67 else pad_ps[-1]
            cm_seq = [(0.5, p_top, 0.5), (1.0, p_top + 3, 0.5), (1.5, p_top + 7, 1.2)]
            for off, cp, cd in cm_seq:
                add_note(mix, bank701, (b0 + off) * beat_sec, cm_prog, min(86, cp), cd * beat_sec,
                         vel=0.62, pan=0.24, gain=0.18, atk_override=0.028 if cm_prog == 73 else 0.004,
                         rel_override=0.28, vibrato_hz=4.8 if cm_prog == 73 else 0.0, vibrato_cents=6.0)

    # 3. SUBTLE INNER DUET HARMONY FROM TRACK 0 (warm Piano/Strings echo on double-stop chords)
    for b0, dur_b, pitch, vel in inner_harm:
        t0 = b0 * beat_sec
        add_note(mix, bank701, t0, 2, pitch, min(dur_b * 1.1, 1.6) * beat_sec,
                 vel=0.58, pan=0.14, gain=0.15, rel_override=0.30)

    # 4. SILKY, COHESIVE LAKE-VERITY / TWINLEAF LEAD VOICES (Zero nasal harshness!)
    for b0, dur_b, pitch, vel in clean_mel:
        t0 = b0 * beat_sec
        dur_s = dur_b * beat_sec
        b = int((b0 + 0.02) // BAR_BEATS)
        v_expr = 0.84

        if 2 <= b < 18:
            # Verse 1: Silky Lake Verity Concert Flute (p73) + delicate Piano (p2) warmth!
            add_note(mix, bank701, t0, 73, pitch, dur_s, vel=v_expr, pan=-0.05, gain=0.38,
                     atk_override=0.028, rel_override=0.24, vibrato_hz=4.8, vibrato_cents=6.5, vib_delay=0.24)
            add_note(mix, bank701, t0, 2, pitch, min(dur_s * 1.15, 1.6), vel=v_expr * 0.68, pan=0.14, gain=0.17,
                     rel_override=0.30)
        elif 18 <= b < 34:
            # Verse 2: Tender Sinnoh Grand Piano (p2) + warm Electric Piano (p4) halo!
            add_note(mix, bank701, t0, 2, pitch, min(dur_s * 1.25, 2.0), vel=v_expr, pan=-0.04, gain=0.42,
                     rel_override=0.34)
            add_note(mix, bank701, t0, 4, pitch, min(dur_s * 1.15, 1.6), vel=v_expr * 0.72, pan=0.18, gain=0.18,
                     rel_override=0.32)
        elif 34 <= b < 65:
            # Chorus 1: Lush Lake Strings (p48) + Concert Flute (p73) + gentle mellow Oboe (p68) color!
            add_note(mix, bank701, t0, 48, pitch, dur_s, vel=v_expr, pan=-0.08, gain=0.30,
                     atk_override=0.030, rel_override=0.28, vibrato_hz=4.8, vibrato_cents=7.0, vib_delay=0.24)
            add_note(mix, bank701, t0, 73, pitch, dur_s * 0.98, vel=v_expr * 0.84, pan=0.10, gain=0.24,
                     atk_override=0.028, rel_override=0.24)
            add_note(mix, bank701, t0, 68, pitch, dur_s * 0.96, vel=v_expr * 0.66, pan=-0.02, gain=0.15,
                     atk_override=0.036, rel_override=0.24)
        elif 65 <= b < 81:
            # Cycle 2 Verse 1: Warm soft Clarinet (p71) cushioned by Concert Flute (p73) so it stays round & silky!
            add_note(mix, bank701, t0, 73, pitch, dur_s, vel=v_expr * 0.88, pan=-0.08, gain=0.26,
                     atk_override=0.026, rel_override=0.24, vibrato_hz=4.8, vibrato_cents=6.0, vib_delay=0.24)
            add_note(mix, bank701, t0, 71, pitch, dur_s * 0.96, vel=v_expr * 0.78, pan=0.08, gain=0.23,
                     atk_override=0.028, rel_override=0.24)
        elif 81 <= b < 97:
            # Cycle 2 Verse 2: Crystalline Sinnoh Piano (p2) + Vibraphone (p11) shimmer!
            add_note(mix, bank701, t0, 2, pitch, min(dur_s * 1.25, 2.0), vel=v_expr, pan=-0.04, gain=0.40,
                     rel_override=0.34)
            add_note(mix, bank701, t0 + 0.014, 11, pitch, min(dur_s * 1.1, 1.5), vel=v_expr * 0.74, pan=0.20, gain=0.19,
                     rel_override=0.36)
        else:
            # Cycle 2 Final Chorus: Full Nostalgic Sinnoh Lake Strings (p48) + Flute (p73) + Piano (p2)!
            add_note(mix, bank701, t0, 48, pitch, dur_s, vel=v_expr, pan=-0.08, gain=0.34,
                     atk_override=0.028, rel_override=0.28, vibrato_hz=4.9, vibrato_cents=7.5, vib_delay=0.24)
            add_note(mix, bank701, t0, 73, pitch, dur_s * 0.98, vel=v_expr * 0.86, pan=0.10, gain=0.26,
                     atk_override=0.026, rel_override=0.24)
            add_note(mix, bank701, t0, 2, pitch, min(dur_s * 1.15, 1.7), vel=v_expr * 0.76, pan=0.0, gain=0.20,
                     rel_override=0.30)

    ls = int(LOOP_START_BEAT * beat_sec * SR)
    le = int(LOOP_END_BEAT * beat_sec * SR)
    master_and_export(
        mix, ls, le,
        out_ogg=os.path.join(BGM_DIR, "replicant_village.ogg"),
        out_preview_wav=os.path.join(SCRATCH_DIR, "preview_replicant_village_v3.wav"),
        wet=0.15, decay=0.48, lp_hz=11200.0, hp_hz=34.0, glue_drive=0.0, target_peak=0.84,
        preview_slices=[(0.0, 26.0), (49.0, 75.0), (142.0, 168.0)],
    )


# ==============================================================================
# 2. RUINED CITY — KUROI UTA (DRAKENGARD 3)
#    Depressing, Calm, Smooth Hushed Sinnoh Orchestral Silence (BANK 703)
# ==============================================================================
def render_ruined_city(sdat):
    midi_path = r"C:\Users\Sophie\.gemini\antigravity\brain\e0076fe5-d0ee-437b-9b22-05a99382bd6a\.user_uploaded\media_1797216559537_8e82869a.mid"
    _, raw_notes = load_midi_notes(midi_path)

    # Slow, contemplative tragic breath (68 BPM)
    bpm = 68.0
    beat_sec = 60.0 / bpm
    t_pad = 0.50  # quiet opening silence before first note

    # Group simultaneous onsets (within 0.14 beats) so we separate melody cleanly from chord accompaniment
    clusters = []
    for n in raw_notes:
        if clusters and abs(n[0] - clusters[-1][0][0]) <= 0.14:
            clusters[-1].append(n)
        else:
            clusters.append([n])

    max_beat = max(n[0] + min(n[1], 2.0) for n in raw_notes)
    num_bars = int(math.ceil(max_beat / 4.0))
    loop_start_s = 0.0
    loop_end_s = t_pad + num_bars * 4.0 * beat_sec + 1.8

    # Extract clean top melody line AND per-2-beat (half-bar) chord progression!
    melody = []       # [beat, dur_b, pitch]
    halfbar_pcs = {}  # hb -> list of pitches
    for cl in clusters:
        b0 = cl[0][0]
        hb = int(b0 // 2.0)
        halfbar_pcs.setdefault(hb, []).extend(x[2] for x in cl)
        hi = max(cl, key=lambda x: x[2])
        # Keep genuine melody notes (register >= 62 or isolated lonely note)
        if hi[2] >= 62 or len(cl) == 1:
            melody.append([b0, min(hi[1], 3.0), hi[2]])

    # Clean legato durations on melody so notes sing smoothly without smearing into next note!
    for i in range(len(melody)):
        nxt = melody[i + 1][0] if i + 1 < len(melody) else (num_bars * 4.0)
        gap = max(0.25, nxt - melody[i][0])
        melody[i][1] = min(max(0.45, gap * 0.94), 3.6)

    AM_ROOTS = {9, 0, 2, 4, 5, 7}  # A minor / C major natural roots
    hb_chords = {}
    for hb in range(num_bars * 2):
        ps = halfbar_pcs.get(hb, [])
        if ps:
            low_bass = [p for p in ps if p <= 54]
            b_pc = (min(low_bass) % 12) if low_bass else None
            hb_chords[hb] = fit_chord(ps, preferred_roots=AM_ROOTS, default=(9, "min"), bass_pc=b_pc)
        else:
            hb_chords[hb] = hb_chords.get(hb - 1, (9, "min"))

    bank703 = sdat.load_bank(703)
    mix = np.zeros((int((loop_end_s + 2.5) * SR), 2), dtype=np.float32)

    # --- Track 1: Hushed Distortion-World / Mt. Coronet Orchestral Foundation ---
    for bar in range(num_bars):
        b0 = bar * 4.0
        is_a = b0 < 64.0          # Bars 0..15: Stark fragile Piano + Harp in near-silence
        is_b = 64.0 <= b0 < 128.0 # Bars 16..31: Mournful Oboe + smooth hushed Strings emerge
        is_c = b0 >= 128.0        # Bars 32..49: Deep tragic orchestral swell (Horn + Strings + Distant Bell)

        for half in (0, 1):
            hb = bar * 2 + half
            hb_beat = hb * 2.0
            t_hb = t_pad + hb_beat * beat_sec
            root_pc, qual = hb_chords[hb]
            # Only trigger harmonic accompaniment if there's actually music in this half-bar
            if not halfbar_pcs.get(hb):
                continue

            triad = chord_voicing(root_pc, qual, base_oct=48)  # C3..B3 low-mid warmth
            r, th, fi = triad[0], triad[1], triad[2]

            # 1. Sparse, crystalline Sinnoh Grand Piano (p2) left-hand broken figure (NEVER muddy!)
            add_note(mix, bank703, t_hb, 2, r - 12 if r >= 48 else r, 1.85 * beat_sec,
                     vel=0.66 if is_a else 0.72, pan=-0.14, gain=0.30, rel_override=0.48)
            add_note(mix, bank703, t_hb + 1.0 * beat_sec, 2, fi, 1.2 * beat_sec,
                     vel=0.56, pan=-0.08, gain=0.22, rel_override=0.40)

            # 2. Delicate Concert Harp (p46) droplet on the off-beat (Distortion World / Lake stillness!)
            if half == 0 or not is_a:
                add_note(mix, bank703, t_hb + 0.5 * beat_sec, 46, r + 12, 1.8 * beat_sec,
                         vel=0.58, pan=0.30, gain=0.18 if is_a else 0.15, rel_override=0.42)
                if not is_a:
                    add_note(mix, bank703, t_hb + 1.5 * beat_sec, 46, th + 12, 1.6 * beat_sec,
                             vel=0.52, pan=0.34, gain=0.14, rel_override=0.38)

            # 3. Hushed, Smooth Orchestral Strings (p48) — strictly locked to true chord!
            #    Starts quietly at bar 8, blooms smoothly in Sec B & Sec C!
            if bar >= 8 and (half == 0 or hb_chords[hb] != hb_chords.get(hb - 1)):
                # Check if next half-bar has the same chord so strings hold seamlessly across the whole bar!
                hold_beats = 3.9 if (half == 0 and hb_chords.get(hb + 1) == (root_pc, qual)) else 1.95
                str_g = 0.08 if is_a else (0.14 if is_b else 0.19)
                # Deep cello anchor (left) + warm viola 3rd/5th (right) — smooth, lush, zero clash!
                add_note(mix, bank703, t_hb, 48, r, hold_beats * beat_sec,
                         vel=0.72, pan=-0.42, gain=str_g, atk_override=0.22, rel_override=0.55)
                add_note(mix, bank703, t_hb, 48, th + 12, hold_beats * beat_sec,
                         vel=0.66, pan=0.42, gain=str_g * 0.85, atk_override=0.26, rel_override=0.55)
                if is_c:
                    # Vast Distortion-World low sub-string pedal (octave below!)
                    sub_p = r - 12 if r >= 45 else r
                    add_note(mix, bank703, t_hb, 48, sub_p, hold_beats * beat_sec,
                             vel=0.76, pan=0.0, gain=0.16, atk_override=0.30, rel_override=0.65)

        # 4. Distant lonely Tubular Bell (p14) echoing once every 4 bars in Sec C (Spear Pillar grief)
        if is_c and bar % 4 == 0:
            root_pc, _ = hb_chords[bar * 2]
            bell_p = 60 + (root_pc % 12)
            add_note(mix, bank703, t_pad + b0 * beat_sec, 14, bell_p, 2.8,
                     vel=0.56, pan=-0.34, gain=0.11, rel_override=0.75)

    # --- Track 2: Weeping Sinnoh Melodic Voices (Clean Legato Phrasing!) ---
    for b0, dur_b, pitch in melody:
        t0 = t_pad + b0 * beat_sec
        dur_s = dur_b * beat_sec
        is_a = b0 < 64.0
        is_b = 64.0 <= b0 < 128.0
        is_c = b0 >= 128.0

        # 1. Core tender Sinnoh Grand Piano (p2) carrying every note cleanly
        p_g = 0.42 if is_a else (0.32 if is_b else 0.28)
        add_note(mix, bank703, t0, 2, pitch, min(dur_s * 1.15, 2.6),
                 vel=0.76, pan=-0.05, gain=p_g, rel_override=0.48)

        # 2. Delicate Vibraphone (p11) ghostly halo on lonely high notes in Sec A
        if is_a and pitch >= 76 and dur_b >= 0.8:
            add_note(mix, bank703, t0 + 0.015, 11, pitch, min(dur_s, 1.8),
                     vel=0.58, pan=0.26, gain=0.14, rel_override=0.45)

        # 3. Poignant Lake/Mt.Coronet Oboe (p68) singing smoothly in Sec B!
        if is_b and 60 <= pitch <= 84 and dur_b >= 0.55:
            ob_p = pitch - 12 if pitch > 81 else pitch
            add_note(mix, bank703, t0, 68, ob_p, dur_s * 0.98,
                     vel=0.78, pan=0.06, gain=0.32, atk_override=0.045, rel_override=0.32,
                     vibrato_hz=4.5, vibrato_cents=7.5, vib_delay=0.25)

        # 4. Tragic Smooth Strings (p48) + Warm French Horn (p60) swelling in Sec C!
        if is_c and dur_b >= 0.50:
            add_note(mix, bank703, t0, 48, pitch, dur_s * 1.02,
                     vel=0.80, pan=-0.08, gain=0.30, atk_override=0.070, rel_override=0.42,
                     vibrato_hz=4.4, vibrato_cents=7.0, vib_delay=0.26)
            horn_p = pitch - 12 if pitch >= 72 else pitch
            if 52 <= horn_p <= 72 and dur_b >= 0.85:
                add_note(mix, bank703, t0, 60, horn_p, dur_s * 0.96,
                         vel=0.74, pan=0.12, gain=0.22, atk_override=0.065, rel_override=0.36)

    master_and_export(
        mix, int(loop_start_s * SR), int(loop_end_s * SR),
        out_ogg=os.path.join(BGM_DIR, "ruined_city.ogg"),
        out_preview_wav=os.path.join(SCRATCH_DIR, "preview_ruined_city_v3.wav"),
        wet=0.20, decay=0.56, lp_hz=10500.0, hp_hz=30.0, glue_drive=0.0, target_peak=0.82,
        preview_slices=[(0.0, 26.0), (56.0, 82.0), (112.0, 142.0)],
    )


# ==============================================================================
# 3. ZERO ENDGAME BOSS BATTLE — GROWING WINGS (DRAKENGARD)
#    Genuine Champion Cynthia / Cyrus / Giratina Pokémon Platinum Boss Theme!
# ==============================================================================
def render_battle_zero(sdat):
    midi_path = r"C:\Users\Sophie\.gemini\antigravity\brain\e0076fe5-d0ee-437b-9b22-05a99382bd6a\.user_uploaded\media_1797216606030_4a2b5549.mid"
    _, raw_notes = load_midi_notes(midi_path)

    # High-adrenaline Pokémon Platinum Endgame Boss tempo (142 BPM -> sharp Cynthia/Giratina pulse!)
    bpm = 142.0
    beat_sec = 60.0 / bpm
    LOOP_START_BEAT = 16.0  # Bar 4 (exact main battle drop after 4-bar Cynthia war-drum/piano intro!)
    LOOP_END_BEAT = 400.0   # Bar 100 (before quiet piano outro)
    NUM_BARS = int(LOOP_END_BEAT // 4)

    notes = [n for n in raw_notes if n[0] < LOOP_END_BEAT]

    # --- STEP A: Extract ONLY the TRUE soaring Growing Wings melody (vel >= 0.43!) ---
    # Fixes the fatal 0.08-beat piano pedal bug & strips the B4/C#5 8th-note chord chug!
    raw_mel = [n for n in notes if n[0] >= 16.0 and n[2] >= 56 and n[3] >= 0.43]
    # Cluster same-onset notes & keep highest pitch (plus optional 2nd harmony note if chordal)
    mel_clusters = []
    for n in raw_mel:
        if mel_clusters and abs(n[0] - mel_clusters[-1][0][0]) <= 0.08:
            mel_clusters[-1].append(n)
        else:
            mel_clusters.append([n])

    melody = []  # [beat_q, dur_b, pitch, vel]
    for cl in mel_clusters:
        b0 = round(cl[0][0] * 4.0) / 4.0  # snap to crisp 16th-note DS battle grid!
        hi = max(cl, key=lambda x: (x[2], x[3]))
        melody.append([b0, 0.5, hi[2], hi[3]])

    # Deduplicate same-grid-beat & compute REAL SINGING LEGATO DURATIONS!
    clean_mel = []
    for m in melody:
        if clean_mel and abs(m[0] - clean_mel[-1][0]) < 0.12:
            if m[2] > clean_mel[-1][2]:
                clean_mel[-1] = m
        else:
            clean_mel.append(m)

    for i in range(len(clean_mel)):
        nxt = clean_mel[i + 1][0] if i + 1 < len(clean_mel) else LOOP_END_BEAT
        gap = nxt - clean_mel[i][0]
        # Let every Growing Wings melody note SING across its true rhythmic span (up to 3.75 beats!)
        clean_mel[i][1] = min(max(0.32, gap * 0.94), 3.75)

    # --- STEP B: Extract harmonic bass root per bar (exact dominant bass, no stray breakdown clash!) ---
    bar_roots = {}
    bar_has_mel = set(int(m[0] // 4.0) for m in clean_mel)
    for b in range(NUM_BARS):
        bn = [n[2] for n in notes if b * 4.0 <= n[0] < (b + 1) * 4.0 and n[2] <= 50]
        if bn:
            # Dominant bass pitch class in this bar (avoids stray single-note passing clashes like bar 69!)
            pc = Counter(p % 12 for p in bn).most_common(1)[0][0]
            r = 36 + pc
            if r < 37:
                r += 12
            bar_roots[b] = r
        else:
            # If no low bass (e.g. breakdown bars 71..72), infer from chord/chug notes in this bar!
            chug = [n[2] for n in notes if b * 4.0 <= n[0] < (b + 1) * 4.0 and n[3] <= 0.42]
            if chug:
                pc, _ = fit_chord(chug, preferred_roots={1, 4, 6, 8, 9, 11}, default=(11, "maj"))
                r = 36 + pc
                if r < 37:
                    r += 12
                bar_roots[b] = r
            else:
                bar_roots[b] = bar_roots.get(b - 1, 37)  # C#2

    # --- STEP C: Compose AUTHENTIC CHAMPION CYNTHIA / CYRUS BOSS ENGINE (`BANK 702`)! ---
    bank702 = sdat.load_bank(702)
    loop_start_s = LOOP_START_BEAT * beat_sec
    loop_end_s = LOOP_END_BEAT * beat_sec
    mix = np.zeros((int((loop_end_s + 2.5) * SR), 2), dtype=np.float32)

    # C# minor scale degrees for Sinnoh battle arpeggios & counter-melodies
    # Key: C# minor (C#=1, D#=3, E=4, F#=6, G#=8, A=9, B=11)
    def minor_triad(root_midi):
        pc = root_midi % 12
        # In C# minor: A(9), B(11), E(4) are major triads; C#(1), F#(6), G#(8) are minor!
        is_maj = pc in (4, 9, 11)
        return (root_midi, root_midi + (4 if is_maj else 3), root_midi + 7)

    for b in range(NUM_BARS):
        b0 = b * 4.0
        t0 = b0 * beat_sec
        root = bar_roots[b]  # 37..48 (C#2 = 37)
        tri = minor_triad(root + 12)  # mid register (49..60)
        r_m, t_m, f_m = tri

        is_intro = b < 4
        is_v1 = 4 <= b < 28
        is_chorus1 = 28 <= b < 60
        is_break = 60 <= b < 74
        is_v2 = 74 <= b < 86
        is_chorus2 = b >= 86
        is_climax = is_chorus1 or is_chorus2

        # === 1. ICONIC SECTION DROP STABS: Orchestra Hit (p55) + Crash (p1 k49) ===
        if b in (4, 16, 28, 44, 74, 86):
            add_note(mix, bank702, t0, 55, root + 12, 0.42, vel=0.95, pan=0.0, gain=0.38, rel_override=0.18)
            add_note(mix, bank702, t0, 1, 49, 1.10, vel=0.92, pan=0.22, gain=0.34, rel_override=0.38)

        # === 2. CYNTHIA-STYLE INTRO (Bars 0..3): Frantic Piano/Harp + Pumping Bass + Timpani Build ===
        if is_intro:
            # Rapid Cynthia 16th-note minor arpeggio run on Piano (p2) + Harp (p46)!
            arp_seq = [r_m + 12, f_m + 12, r_m + 24, t_m + 12, f_m + 12, r_m + 12, f_m, t_m] * 2
            for s in range(16):
                ts = t0 + s * 0.25 * beat_sec
                add_note(mix, bank702, ts, 2, arp_seq[s], 0.22 * beat_sec,
                         vel=0.72 + 0.015 * s, pan=-0.22 if s % 2 == 0 else 0.22, gain=0.28, rel_override=0.08)
                add_note(mix, bank702, ts, 46, arp_seq[s], 0.20 * beat_sec,
                         vel=0.68, pan=0.30 if s % 2 == 0 else -0.30, gain=0.18, rel_override=0.08)
            # Driving 8th-note Cynthia Synth Bass (p39)
            for e in range(8):
                te = t0 + e * 0.5 * beat_sec
                bp = root + (12 if e in (3, 7) else 0)
                add_note(mix, bank702, te, 39, bp, 0.36 * beat_sec, vel=0.86, pan=0.0, gain=0.40, rel_override=0.06)
            # Thunderous Timpani + Kick + Bar 3 explosive snare/tom roll into the drop!
            for q in range(4):
                tq = t0 + q * beat_sec
                add_note(mix, bank702, tq, 47, root, 0.38, vel=0.88, pan=-0.16, gain=0.30)
                add_note(mix, bank702, tq, 1, 35, 0.22, vel=0.92, pan=0.0, gain=0.38)
            if b == 3:
                # Iconic Cynthia drumroll + rising brass stab!
                for s in range(16):
                    ts = t0 + s * 0.25 * beat_sec
                    v = 0.55 + 0.028 * s
                    add_note(mix, bank702, ts, 16, 38, 0.14, vel=v, pan=0.0, gain=0.34)
                add_note(mix, bank702, t0 + 2.0 * beat_sec, 60, root + 24, 1.8 * beat_sec,
                         vel=0.88, pan=0.0, gain=0.34, bend_from_semi=-2.0, bend_time=0.12)
            continue

        # === 3. CYNTHIA / GIRATINA MID-BATTLE BREAKDOWN (Bars 60..73) ===
        if is_break:
            # Tense, stark Sinnoh heartbeat: staccato synth bass + rapid hi-hat + eerie piano + snare build!
            for e in range(8):
                te = t0 + e * 0.5 * beat_sec
                if e in (0, 2, 4, 6):
                    add_note(mix, bank702, te, 39, root, 0.34 * beat_sec, vel=0.76, pan=0.0, gain=0.32, rel_override=0.07)
                add_note(mix, bank702, te, 1, 42, 0.14, vel=0.62 if e % 2 == 0 else 0.40, pan=0.22, gain=0.16)
            add_note(mix, bank702, t0, 1, 35, 0.22, vel=0.82, pan=0.0, gain=0.30)
            add_note(mix, bank702, t0 + 2.0 * beat_sec, 1, 35, 0.22, vel=0.76, pan=0.0, gain=0.28)
            # Sparkling eerie Harp (p46) + Piano (p2) chord pulse
            for q, vp in enumerate((r_m + 12, t_m + 12, f_m + 12, r_m + 24)):
                add_note(mix, bank702, t0 + q * beat_sec, 46, vp, 0.9 * beat_sec,
                         vel=0.68, pan=-0.26 if q % 2 == 0 else 0.26, gain=0.20, rel_override=0.18)
            # Sustained ominous low Strings (p48)
            add_note(mix, bank702, t0, 48, r_m, 3.8 * beat_sec, vel=0.74, pan=-0.38, gain=0.18, atk_override=0.06, rel_override=0.22)
            # Bars 72..73: Massive Cynthia/Giratina snare + timpani + rising horn buildup into Bar 74!
            if b >= 72:
                n_hits = 8 if b == 72 else 16
                step_b = 4.0 / n_hits
                for k in range(n_hits):
                    tk = t0 + k * step_b * beat_sec
                    v = 0.52 + 0.45 * ((k + (0 if b == 72 else 8)) / 24.0)
                    add_note(mix, bank702, tk, 16, 38, 0.14, vel=v, pan=-0.06, gain=0.34)
                    if k % 2 == 0:
                        add_note(mix, bank702, tk, 47, root, 0.22, vel=v, pan=0.16, gain=0.26)
            continue

        # === 4. MAIN BATTLE ENGINE: CYNTHIA PUMPING SYNTH BASS (p39 + p37) ===
        # Driving 16th/8th-note syncopated Champion bassline (NEVER static sustained piano bass!)
        if is_climax:
            # Relentless Cynthia 16th-note gallop: R . R 8 | R . 5 b7 | R . R 8 | 5 R 7 8
            bass_pat = [
                (0.00, 0),  (0.50, 0),  (0.75, 12),
                (1.00, 0),  (1.50, 7),  (1.75, 10),
                (2.00, 0),  (2.50, 0),  (2.75, 12),
                (3.00, 7),  (3.25, 0),  (3.50, 10), (3.75, 12),
            ]
        else:
            # Tight driving 8th-note Sinnoh rock bass: R R 8 R | 5 R b7 5
            bass_pat = [
                (0.0, 0), (0.5, 0), (1.0, 12), (1.5, 0),
                (2.0, 7), (2.5, 0), (3.0, 10), (3.5, 7),
            ]
        for boff, semi in bass_pat:
            tb = t0 + boff * beat_sec
            add_note(mix, bank702, tb, 39, root + semi, 0.28 * beat_sec,
                     vel=0.92 if boff in (0.0, 2.0) else 0.80, pan=0.0, gain=0.44, rel_override=0.05)
            if boff in (0.0, 1.0, 2.0, 3.0):
                # Punchy Cyrus Slap Bass (p37) transient on beats!
                add_note(mix, bank702, tb, 37, root + semi, 0.18 * beat_sec,
                         vel=0.80, pan=0.0, gain=0.18, rel_override=0.04)

        # === 5. SIGNATURE SINNOH 16TH-NOTE BATTLE OSTINATO (Organ p18 + Harp p46 + Piano p2) ===
        # Tight, crisp, rhythmic — THIS is what makes Cynthia & Cyrus sound like Pokémon Platinum!
        ost_notes = [r_m + 12, f_m + 12, t_m + 12, f_m + 12] * 4
        if is_climax:
            # Alternating 16th-note Battle Organ (p18) + Cyrus Harp (p46) stereo pulse (smooth, non-harsh!)
            for s in range(16):
                ts = t0 + s * 0.25 * beat_sec
                acc = 0.78 if (s % 4 == 0) else (0.60 if (s % 2 == 0) else 0.46)
                add_note(mix, bank702, ts, 18, ost_notes[s], 0.16 * beat_sec,
                         vel=acc, pan=-0.38, gain=0.10, rel_override=0.04)
                add_note(mix, bank702, ts, 46, ost_notes[(s + 2) % 16] + 12, 0.20 * beat_sec,
                         vel=acc * 0.90, pan=0.38, gain=0.13, rel_override=0.06)
        else:
            # Crisp 8th-note syncopated Cynthia Piano (p2) + Rock Organ (p17) comping!
            for e in range(8):
                te = t0 + e * 0.5 * beat_sec
                p_o = ost_notes[e * 2]
                add_note(mix, bank702, te, 2, p_o, 0.30 * beat_sec,
                         vel=0.76 if e % 2 == 0 else 0.58, pan=-0.32, gain=0.22, rel_override=0.08)
                if e in (0, 3, 6):
                    add_note(mix, bank702, te, 17, r_m + 12, 0.38 * beat_sec,
                             vel=0.72, pan=0.32, gain=0.15, rel_override=0.06)
                    add_note(mix, bank702, te, 17, f_m + 12, 0.38 * beat_sec,
                             vel=0.68, pan=0.34, gain=0.13, rel_override=0.06)

        # === 6. HEROIC SINNOH BRASS & STRING HARMONY STABS (Trombone p57 + Strings p48) ===
        if is_climax:
            # Punchy Trombone (p57) power fifths on beats 1 and 3.5 (syncopated Cynthia brass!)
            for b_st, d_st in ((0.0, 0.75), (3.5, 0.45)):
                add_note(mix, bank702, t0 + b_st * beat_sec, 57, r_m, d_st * beat_sec,
                         vel=0.84, pan=-0.30, gain=0.20, rel_override=0.09)
                add_note(mix, bank702, t0 + b_st * beat_sec, 57, f_m, d_st * beat_sec,
                         vel=0.78, pan=0.30, gain=0.18, rel_override=0.09)
            # Lush high Battle Strings (p48) pedal holding tension
            if b % 2 == 0:
                add_note(mix, bank702, t0, 48, f_m + 12, 7.6 * beat_sec,
                         vel=0.72, pan=-0.46, gain=0.14, atk_override=0.04, rel_override=0.18)

        # === 7. SINNOH COUNTER-MELODY FANFARES IN PHRASE GAPS! ===
        # When the main Growing Wings melody rests for a full bar (e.g. bars 4, 10, 16, 22, 28),
        # fire a crisp Champion Cynthia Brass/Piano counter-lick!
        if (b not in bar_has_mel) and b >= 4:
            # Iconic rapid Sinnoh descending/ascending horn & trumpet call!
            fanfare = [
                (0.0, r_m + 24, 0.45),
                (0.5, f_m + 12, 0.45),
                (1.0, t_m + 24, 0.45),
                (1.5, r_m + 24, 0.90),
                (2.5, f_m + 12, 0.45),
                (3.0, r_m + 24, 0.85),
            ]
            for off, fp, fd in fanfare:
                add_note(mix, bank702, t0 + off * beat_sec, 60, fp, fd * beat_sec,
                         vel=0.86, pan=-0.12, gain=0.26, rel_override=0.10)
                add_note(mix, bank702, t0 + off * beat_sec, 56, fp, fd * beat_sec,
                         vel=0.78, pan=0.14, gain=0.20, rel_override=0.09)

        # === 8. REAL PLATINUM CHAMPION DRUM KIT (p1 Kick/Hat/Crash/Toms + p16 Cynthia Rock Snare + p47 Timpani) ===
        # Dry, punchy, razor-sharp — exact Cynthia/Giratina rock groove!
        kick_pat = (0.0, 0.5, 1.5, 2.0, 2.5, 3.5) if is_climax else (0.0, 1.5, 2.0, 2.5)
        for kb in kick_pat:
            add_note(mix, bank702, t0 + kb * beat_sec, 1, 35, 0.22, vel=0.94, pan=0.0, gain=0.42, rel_override=0.06)
        # Crisp Cynthia Rock Snare (p16 k38 + p1 k38) on 2 & 4 + ghost note!
        for sb in (1.0, 3.0):
            add_note(mix, bank702, t0 + sb * beat_sec, 16, 38, 0.20, vel=0.92, pan=-0.04, gain=0.34, rel_override=0.06)
            add_note(mix, bank702, t0 + sb * beat_sec, 1, 38, 0.20, vel=0.84, pan=0.04, gain=0.22, rel_override=0.06)
        if is_climax:
            # Syncopated snare push on 3.75 every 2nd bar!
            if b % 2 == 1:
                add_note(mix, bank702, t0 + 3.75 * beat_sec, 16, 38, 0.16, vel=0.76, pan=0.0, gain=0.26, rel_override=0.05)
        # Driving 8th-note (16th-note accented in climax) Hi-Hat / Ride!
        for h in range(8):
            th = t0 + h * 0.5 * beat_sec
            hk = 46 if (h == 7 and not is_climax) else (51 if (is_climax and h % 2 == 0) else 42)
            hv = 0.84 if (h % 2 == 0) else 0.58
            add_note(mix, bank702, th, 1, hk, 0.16, vel=hv, pan=0.24, gain=0.20 if hk == 51 else 0.17, rel_override=0.06)
        # Timpani thunder accent on downbeat + bar-end pickup!
        add_note(mix, bank702, t0, 47, root, 0.38, vel=0.88, pan=-0.18, gain=0.26, rel_override=0.14)
        # Energetic 4-bar / 8-bar Platinum Tom & Snare fills!
        if b % 8 == 7:
            for ti, (toff, tk) in enumerate([(2.5, 48), (2.75, 47), (3.0, 45), (3.25, 45), (3.5, 43), (3.75, 41)]):
                add_note(mix, bank702, t0 + toff * beat_sec, 1, tk, 0.18,
                         vel=0.84 + 0.025 * ti, pan=-0.30 + 0.12 * ti, gain=0.30, rel_override=0.07)
        elif b % 4 == 3:
            add_note(mix, bank702, t0 + 3.5 * beat_sec, 16, 38, 0.16, vel=0.84, pan=-0.08, gain=0.28)
            add_note(mix, bank702, t0 + 3.75 * beat_sec, 16, 38, 0.16, vel=0.92, pan=0.08, gain=0.32)

    # === 9. SOARING, LEGATO GROWING WINGS LEAD MELODY (Cohesive Platinum Champion Ensemble!) ===
    for b0, dur_b, pitch, vel in clean_mel:
        t0 = b0 * beat_sec
        dur_s = dur_b * beat_sec
        b = int(b0 // 4.0)
        is_break = 60 <= b < 74
        is_climax = (28 <= b < 60) or (b >= 86)
        v_lead = 0.88 + 0.12 * min(1.0, (vel - 0.43) / 0.15)

        if is_break:
            # Haunting Cynthia Piano (p2) + Noble French Horn (p60) in breakdown!
            add_note(mix, bank702, t0, 2, pitch, min(dur_s * 1.1, 1.8), vel=v_lead * 0.88, pan=-0.04, gain=0.40, rel_override=0.26)
            if dur_b >= 0.50:
                hp = pitch - 12 if pitch >= 74 else pitch
                add_note(mix, bank702, t0, 60, hp, dur_s * 0.96, vel=v_lead * 0.82, pan=0.10, gain=0.30,
                         atk_override=0.030, rel_override=0.18)
        elif is_climax:
            # FULL CHAMPION CYNTHIA / ZERO CLIMAX LEAD (smoothly fused upper-midrange, big weight!):
            # 1. Iconic Cynthia Saw Lead (p20) cutting cleanly right down the center!
            add_note(mix, bank702, t0, 20, pitch, dur_s * 0.96, vel=v_lead, pan=0.0, gain=0.25,
                     atk_override=0.009, rel_override=0.10, vibrato_hz=5.8, vibrato_cents=10.0, vib_delay=0.16)
            # 2. Fierce Sinnoh Battle Strings (p48) soaring with warmth & drama!
            add_note(mix, bank702, t0, 48, pitch, dur_s * 0.98, vel=v_lead, pan=-0.12, gain=0.36,
                     atk_override=0.016, rel_override=0.14, vibrato_hz=5.6, vibrato_cents=9.5, vib_delay=0.18)
            # 3. Heroic Sinnoh Battle Trumpet (p56) on accented/longer chorus notes!
            if dur_b >= 0.45:
                add_note(mix, bank702, t0, 56, pitch, dur_s * 0.92, vel=v_lead * 0.90, pan=0.14, gain=0.24,
                         atk_override=0.011, rel_override=0.10)
            # 4. Noble French Horn (p60) octave-below reinforcement for huge boss weight!
            if pitch >= 72 and dur_b >= 0.55:
                add_note(mix, bank702, t0, 60, pitch - 12, dur_s * 0.94, vel=v_lead * 0.84, pan=-0.16, gain=0.24,
                         atk_override=0.016, rel_override=0.12)
        else:
            # Verse 1 & Verse 2: Dramatic Battle Strings (p48) + French Horn (p60) + sharp Piano (p2) attack!
            add_note(mix, bank702, t0, 48, pitch, dur_s * 0.98, vel=v_lead, pan=-0.08, gain=0.38,
                     atk_override=0.014, rel_override=0.14, vibrato_hz=5.4, vibrato_cents=9.0, vib_delay=0.18)
            add_note(mix, bank702, t0, 60, pitch, dur_s * 0.95, vel=v_lead * 0.88, pan=0.10, gain=0.30,
                     atk_override=0.012, rel_override=0.12)
            add_note(mix, bank702, t0, 2, pitch, min(dur_s * 1.05, 1.1), vel=v_lead * 0.84, pan=0.0, gain=0.24,
                     rel_override=0.16)

    master_and_export(
        mix, int(loop_start_s * SR), int(loop_end_s * SR),
        out_ogg=os.path.join(BGM_DIR, "battle_zero.ogg"),
        out_preview_wav=os.path.join(SCRATCH_DIR, "preview_battle_zero_v3.wav"),
        wet=0.07, decay=0.36, lp_hz=12000.0, hp_hz=35.0, glue_drive=0.05, target_peak=0.89,
        preview_slices=[(0.0, 22.0), (47.0, 72.0), (108.0, 134.0)],
    )


if __name__ == "__main__":
    sdat = SDAT(SDAT_PATH)
    which = sys.argv[1:] if len(sys.argv) > 1 else ["village", "ruined", "zero"]
    if "village" in which:
        print("=== Rendering 1: Replicant Village (Song of the Ancients — Sinnoh Lake/Twinleaf) ===", flush=True)
        render_replicant_village(sdat)
    if "ruined" in which:
        print("=== Rendering 2: Ruined City (Kuroi Uta — Sinnoh Distortion/Coronet Silence) ===", flush=True)
        render_ruined_city(sdat)
    if "zero" in which:
        print("=== Rendering 3: Zero Battle (Growing Wings — Sinnoh Champion Cynthia/Cyrus) ===", flush=True)
        render_battle_zero(sdat)
