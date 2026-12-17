#!/usr/bin/env python3
"""
Project VITAnum — Expressive Pokémon Platinum Chamber Arranger (v4 Engine)
==========================================================================
Track: Yonah (NieR Replicant — Keiichi Okabe)
Style: Authentic Pokémon Platinum OST (Lake × Twinleaf Night × Snowpoint Night)

Key v4 DSP & Musical Upgrades over v3:
  1. Per-Stem Mixing & Biquad EQ: Every instrument family lives in its own
     frequency pocket (warm LPF on DS strings to remove 3-5 kHz buzz, clean HPF
     on treble instruments so bass breathes, velvety choir/horn bands).
  2. Expressive CC11-Style Phrasing: Soft cosine attacks, mid-note dynamic swells,
     tapered releases, and delayed gentle vibrato on winds/strings — ZERO flat
     robotic block envelopes.
  3. True Piano & Harp Performance Modeling: Natural chord rolls (bottom-to-top),
     melody top-note voicing, bar-wise sustain pedal resonance, 3/4 waltz accents,
     and 4-bar phrase breath curves.
  4. Studio Concert-Hall Freeverb (C-speed scipy.signal.lfilter): 8 stereo-offset
     damped comb filters + 4 cascaded allpass diffusers + 20 ms pre-delay, with
     per-stem wet sends so instruments float cohesively inside one lush room
     (matching Platinum's Lake & Moonlit Lake II spaciousness).
  5. Authentic Platinum SSEQ Tricks: Opposite-pan stereo echo tracks on Harp &
     Flute (just like SEQ_D_LAKE), BANK 704 Title Piano warmth, BANK 701/703
     verified clean instruments (Concert Harp p46, Velvet Bass p64, Upright Bass
     p32, Rhodes p5, Nylon Guitar p24, Warm Clarinet p71, Concert Flute p73,
     Warm Synth Strings p50, Silk Strings p48, French Horn p60, Ethereal Choir
     p53, Vibraphone p11, Glockenspiel p9).
"""
import math
import os
import sys
import wave
from collections import Counter
import mido
import numpy as np
from scipy.signal import butter, sosfilt, lfilter
import soundfile as sf

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from platinum_sdat_audio import SDAT, resolve_instrument, ds_adsr_to_sec
from sinnoh_bgm_arranger import inject_ogg_loop_tags

SR = 44100
SDAT_PATH = r"K:\Platinum Vita\local-data\platinum\assets\data\sound\pl_sound_data.sdat"
MIDI_PATH = r"C:\Users\Sophie\.gemini\antigravity\brain\e0076fe5-d0ee-437b-9b22-05a99382bd6a\.user_uploaded\media_1797218063129_3d9543d9.mid"
BGM_DIR = r"K:\Platinum Vita\assets\custom\bgm"
SCRATCH_DIR = r"C:\Users\Sophie\.gemini\antigravity\brain\e0076fe5-d0ee-437b-9b22-05a99382bd6a\scratch"

# Deterministic gentle humanization RNG
RNG = np.random.default_rng(20260401)


# ==============================================================================
# 1. EXPRESSIVE PLATINUM DS SYNTH ENGINE (v4)
# ==============================================================================
def synth_note_v4(
    bank, prog, key, dur_s,
    vel=0.82, pan=0.0, gain=1.0,
    mode="pluck",             # "pluck", "piano", "bowed", "wind", "pad", "perc"
    atk_s=None, rel_s=None,
    decay_tau=None,           # acoustic exponential decay time constant (s)
    swell=0.0,                # mid-note CC11 expression arch depth (0.0..0.35)
    vibrato_hz=0.0, vibrato_cents=0.0, vib_delay=0.22,
    taper_end=0.0,            # gentle taper at end of sustained hold (0..0.4)
):
    """Render a single authentic Platinum SDAT note with expressive phrasing."""
    p = resolve_instrument(bank, prog, key)
    if not p or p["ft"] != 1:
        return None
    swars = bank["swars"]
    if p["swar"] >= len(swars) or p["swav"] >= len(swars[p["swar"]]):
        return None
    swav = swars[p["swar"]][p["swav"]]
    pcm = swav.pcm
    if len(pcm) < 8:
        return None

    # Musical envelope defaults by articulation mode
    nat_atk = ds_adsr_to_sec(p["atk"], "atk")
    nat_rel = ds_adsr_to_sec(p["rel"], "rel")

    if mode == "piano":
        atk = 0.004 if atk_s is None else atk_s
        rel = 0.55 if rel_s is None else rel_s
        tau = (2.6 if key < 54 else (1.9 if key < 74 else 1.25)) if decay_tau is None else decay_tau
    elif mode == "pluck":
        atk = max(0.003, min(0.012, nat_atk)) if atk_s is None else atk_s
        rel = 0.42 if rel_s is None else rel_s
        tau = (1.6 if key < 60 else 1.15) if decay_tau is None else decay_tau
    elif mode == "wind":
        atk = 0.065 if atk_s is None else atk_s
        rel = 0.28 if rel_s is None else rel_s
        tau = None if decay_tau is None else decay_tau
    elif mode == "bowed":
        atk = 0.24 if atk_s is None else atk_s
        rel = 0.65 if rel_s is None else rel_s
        tau = None if decay_tau is None else decay_tau
    elif mode == "pad":
        atk = 0.42 if atk_s is None else atk_s
        rel = 0.95 if rel_s is None else rel_s
        tau = None if decay_tau is None else decay_tau
    else:  # perc
        atk = 0.002 if atk_s is None else atk_s
        rel = 0.14 if rel_s is None else rel_s
        tau = 0.18 if decay_tau is None else decay_tau

    n_hold = max(16, int(dur_s * SR))
    n_rel = max(16, int(rel * SR))
    n = n_hold + n_rel

    # Resampling with optional delayed vibrato
    base_ratio = (swav.sr / float(SR)) * (2.0 ** ((key - p["root"]) / 12.0))
    if vibrato_hz > 0.0 and vibrato_cents > 0.0 and dur_s > vib_delay + 0.08:
        t_arr = np.arange(n, dtype=np.float64) / SR
        ramp = np.clip((t_arr - vib_delay) / 0.28, 0.0, 1.0)
        # Smooth S-curve vibrato ramp
        ramp = 0.5 * (1.0 - np.cos(np.pi * ramp))
        cents = ramp * vibrato_cents * np.sin(2.0 * np.pi * vibrato_hz * np.maximum(0.0, t_arr - vib_delay))
        ratios = base_ratio * np.power(2.0, cents / 1200.0)
        pos = np.cumsum(ratios) - ratios[0]
    else:
        pos = np.arange(n, dtype=np.float64) * base_ratio

    # Loop / one-shot interpolation (4-point Hermite-ish or clean linear)
    if swav.loop and swav.loop_len > 8:
        ls, ll = float(swav.loop_start), float(swav.loop_len)
        over = pos >= (ls + ll)
        if np.any(over):
            pos[over] = ls + np.mod(pos[over] - ls, ll)
        idx = np.clip(pos, 0.0, len(pcm) - 1.0001)
        i0 = idx.astype(np.int32)
        frac = (idx - i0).astype(np.float32)
        sig = pcm[i0] * (1.0 - frac) + pcm[i0 + 1] * frac
    else:
        valid = pos < (len(pcm) - 1.0001)
        sig = np.zeros(n, dtype=np.float32)
        if np.any(valid):
            pv = pos[valid]
            i0 = pv.astype(np.int32)
            frac = (pv - i0).astype(np.float32)
            sig[valid] = pcm[i0] * (1.0 - frac) + pcm[i0 + 1] * frac

    # Build smooth expressive envelope (ZERO clicks, ZERO flat brick walls!)
    env = np.ones(n, dtype=np.float32)
    n_atk = min(n_hold, max(4, int(atk * SR)))

    # Cosine S-curve attack for bowed/wind/pad; crisp linear-pow attack for piano/pluck
    if mode in ("bowed", "wind", "pad"):
        u = np.linspace(0.0, 1.0, n_atk, dtype=np.float32)
        env[:n_atk] = 0.5 * (1.0 - np.cos(np.pi * u))
    else:
        env[:n_atk] = np.linspace(0.0, 1.0, n_atk, dtype=np.float32)

    # Hold shaping
    if tau is not None and tau > 0.0:
        t_all = np.arange(n, dtype=np.float32) / SR
        # Natural acoustic decay floor (slight warmth kept during hold)
        dec_curve = np.exp(-np.maximum(0.0, t_all - atk) / tau).astype(np.float32)
        env *= (0.12 + 0.88 * dec_curve) if mode == "piano" else dec_curve

    if swell > 0.0 and n_hold > n_atk + 32:
        u_h = np.linspace(0.0, 1.0, n_hold, dtype=np.float32)
        # Musical arch peaking gently around 45% of note duration
        arch = (1.0 - 0.35 * swell) + swell * np.sin(np.pi * np.power(u_h, 0.85))
        env[:n_hold] *= arch

    if taper_end > 0.0 and n_hold > n_atk + 32:
        taper_len = min(n_hold - n_atk, int(0.35 * n_hold))
        if taper_len > 8:
            u_t = np.linspace(0.0, 1.0, taper_len, dtype=np.float32)
            env[n_hold - taper_len : n_hold] *= (1.0 - taper_end * (0.5 * (1.0 - np.cos(np.pi * u_t))))

    # Smooth exponential-cosine release from exact hold-end value
    end_val = float(env[n_hold - 1])
    u_r = np.linspace(0.0, 1.0, n_rel, dtype=np.float32)
    rel_curve = np.exp(-4.5 * u_r) * (1.0 - u_r * u_r)
    env[n_hold:] = end_val * rel_curve

    # Musical velocity curve (soft notes genuinely warmer & quieter!)
    amp = (vel ** 1.45) * gain
    sig *= (env * amp)

    # Constant-power stereo panning
    ang = (np.clip(pan, -1.0, 1.0) + 1.0) * (math.pi * 0.25)
    return sig * math.cos(ang), sig * math.sin(ang)


def add_to_stem(stem, bank, prog, t_s, key, dur_s, **kwargs):
    res = synth_note_v4(bank, prog, key, dur_s, **kwargs)
    if res is None:
        return
    L, R = res
    idx = int(t_s * SR)
    if idx < 0:
        cut = -idx
        if cut >= len(L):
            return
        L, R = L[cut:], R[cut:]
        idx = 0
    if idx >= len(stem):
        return
    end = min(len(stem), idx + len(L))
    seg = end - idx
    stem[idx:end, 0] += L[:seg]
    stem[idx:end, 1] += R[:seg]


# ==============================================================================
# 2. STUDIO CONCERT-HALL FREEVERB & PER-STEM EQ (C-Speed SciPy DSP)
# ==============================================================================
def eq_band(buf, hp_hz=None, lp_hz=None, order=2):
    out = buf.copy()
    if hp_hz is not None and hp_hz > 10.0:
        sos = butter(order, hp_hz / (SR * 0.5), btype="high", output="sos")
        out[:, 0] = sosfilt(sos, out[:, 0]).astype(np.float32)
        out[:, 1] = sosfilt(sos, out[:, 1]).astype(np.float32)
    if lp_hz is not None and lp_hz < SR * 0.48:
        sos = butter(order, lp_hz / (SR * 0.5), btype="low", output="sos")
        out[:, 0] = sosfilt(sos, out[:, 0]).astype(np.float32)
        out[:, 1] = sosfilt(sos, out[:, 1]).astype(np.float32)
    return out


def apply_pingpong_echo(buf, delay_s, feedback=0.22, wet=0.20, lp_hz=3200.0):
    """Subtle Platinum SEQ_D_LAKE-style stereo ping-pong echo (warmed by LPF)."""
    d = max(1, int(delay_s * SR))
    out = buf.copy()
    # 2 clean warm taps swapped L<->R
    tap1 = np.zeros_like(buf)
    tap1[d:, 0] = buf[:-d, 1]
    tap1[d:, 1] = buf[:-d, 0]
    tap1 = eq_band(tap1, hp_hz=250.0, lp_hz=lp_hz, order=2)

    tap2 = np.zeros_like(buf)
    if 2 * d < len(buf):
        tap2[2 * d:, 0] = tap1[d:-d, 1] * feedback
        tap2[2 * d:, 1] = tap1[d:-d, 0] * feedback
    out += (tap1 + tap2) * wet
    return out


def _damped_comb_fast(x, m, g, d):
    """Exact O(N) block-vectorized Freeverb damped comb filter."""
    n = len(x)
    y = np.empty(n, dtype=np.float32)
    lp_prev = np.zeros(m, dtype=np.float32)
    b1 = np.array([1.0 - d], dtype=np.float64)
    a1 = np.array([1.0, -d], dtype=np.float64)
    zi = np.zeros(1, dtype=np.float64)
    for k in range(0, n, m):
        end = min(n, k + m)
        sz = end - k
        yb = x[k:end] + g * lp_prev[:sz]
        y[k:end] = yb
        lpb, zi = lfilter(b1, a1, yb.astype(np.float64), zi=zi)
        lp_prev[:sz] = lpb.astype(np.float32)
    return y


def _allpass_fast(x, k_del, ap_g=0.5):
    """Exact O(N) block-vectorized Schroeder allpass diffuser."""
    n = len(x)
    y = np.empty(n, dtype=np.float32)
    v_prev = np.zeros(k_del, dtype=np.float32)
    for i in range(0, n, k_del):
        end = min(n, i + k_del)
        sz = end - i
        vb = x[i:end] + ap_g * v_prev[:sz]
        y[i:end] = -ap_g * vb + v_prev[:sz]
        v_prev[:sz] = vb
    return y


def studio_hall_reverb(wet_bus, room_size=0.84, damp=0.42, predelay_ms=22.0, width=0.88):
    """
    Lush, zero-metallic-ring Freeverb concert hall using exact O(N) block-vectorized
    damped comb filters + cascaded Schroeder allpass diffusers (~0.4s for 3 min!).
    """
    n = len(wet_bus)
    pd = int(predelay_ms * 0.001 * SR)
    inp = np.zeros_like(wet_bus)
    if pd < n:
        inp[pd:] = wet_bus[:n - pd]
    inp = eq_band(inp, hp_hz=170.0, lp_hz=6200.0, order=2)

    comb_delays = [1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617]
    ap_delays = [556, 441, 341, 225]
    stereo_spread = 23

    g = float(room_size)
    d = float(damp)

    mono_in = (inp[:, 0] + inp[:, 1]) * 0.5
    in_L = (0.65 * inp[:, 0] + 0.35 * mono_in).astype(np.float32)
    in_R = (0.65 * inp[:, 1] + 0.35 * mono_in).astype(np.float32)

    out_L = np.zeros(n, dtype=np.float32)
    out_R = np.zeros(n, dtype=np.float32)

    for m in comb_delays:
        out_L += _damped_comb_fast(in_L, m, g, d)
        out_R += _damped_comb_fast(in_R, m + stereo_spread, g, d)

    out_L *= (1.0 / len(comb_delays))
    out_R *= (1.0 / len(comb_delays))

    for k in ap_delays:
        out_L = _allpass_fast(out_L, k, 0.5)
        out_R = _allpass_fast(out_R, k + stereo_spread, 0.5)

    w1 = 0.5 * (1.0 + width)
    w2 = 0.5 * (1.0 - width)
    rev = np.empty((n, 2), dtype=np.float32)
    rev[:, 0] = out_L * w1 + out_R * w2
    rev[:, 1] = out_R * w1 + out_L * w2
    return eq_band(rev, hp_hz=150.0, lp_hz=4800.0, order=2)


# ==============================================================================
# 3. MIDI ANALYSIS & HARMONY EXTRACTION FOR YONAH (3/4, G Minor)
# ==============================================================================
def load_yonah_bars(midi_path):
    """Load RH (track 0) and LH (track 1) notes organized by 3/4 bar (0-indexed)."""
    mid = mido.MidiFile(midi_path)
    tpb = mid.ticks_per_beat
    bar_beats = 3.0
    tracks = []
    for tr in mid.tracks:
        t = 0
        active = {}
        notes = []
        for msg in tr:
            t += msg.time
            if msg.type == "note_on" and msg.velocity > 0:
                if msg.note in active:
                    b0, vel = active.pop(msg.note)
                    notes.append((b0, max(0.08, t / tpb - b0), msg.note, vel / 127.0))
                active[msg.note] = (t / tpb, msg.velocity)
            elif msg.type == "note_off" or (msg.type == "note_on" and msg.velocity == 0):
                if msg.note in active:
                    b0, vel = active.pop(msg.note)
                    notes.append((b0, max(0.08, t / tpb - b0), msg.note, vel / 127.0))
        for pitch, (b0, vel) in active.items():
            notes.append((b0, 0.5, pitch, vel / 127.0))
        notes.sort(key=lambda x: (x[0], x[2]))
        tracks.append(notes)

    rh_by_bar = {}
    lh_by_bar = {}
    for b0, dur, pitch, vel in tracks[0]:
        b = int((b0 + 0.02) // bar_beats)
        rh_by_bar.setdefault(b, []).append((b0 - b * bar_beats, dur, pitch, vel))
    for b0, dur, pitch, vel in tracks[1]:
        b = int((b0 + 0.02) // bar_beats)
        lh_by_bar.setdefault(b, []).append((b0 - b * bar_beats, dur, pitch, vel))
    return rh_by_bar, lh_by_bar


def group_onsets(bar_notes, tol=0.22):
    """Group simultaneous or rolled chord notes within a bar into onset clusters."""
    clusters = []
    for n in sorted(bar_notes, key=lambda x: (x[0], x[2])):
        if clusters and abs(n[0] - clusters[-1][0][0]) <= tol:
            clusters[-1].append(n)
        else:
            clusters.append([n])
    return clusters


def extract_bar_harmony(rh_notes, lh_notes):
    """
    Extract exact bass root pitch-class, lowest LH note, and rich Sinnoh chord tones
    directly from the actual notes played in that bar (100% faithful to Okabe!).
    """
    all_notes = lh_notes + rh_notes
    if not all_notes:
        return 7, [55, 62, 67, 70], 43  # Gm default

    # Bass root = lowest note in the first beat of LH (or lowest note in LH)
    beat1_lh = [n for n in lh_notes if n[0] < 0.6]
    bass_note = min(beat1_lh, key=lambda x: x[2])[2] if beat1_lh else min(all_notes, key=lambda x: x[2])[2]
    root_pc = bass_note % 12

    # Collect pitch classes weighted by duration & presence in LH + beat-1 RH
    pc_score = Counter()
    for b0, dur, p, _ in lh_notes:
        pc_score[p % 12] += 2.0 + dur
    for b0, dur, p, _ in rh_notes:
        pc_score[p % 12] += (1.5 if b0 < 0.5 else 0.7) + 0.5 * dur

    # Pick top 4 unique pitch classes anchored on root_pc,
    # STRICTLY rejecting semitone clashes (e.g. F#+G, D+Eb, A+Bb) in sustained pads!
    pcs = [root_pc]
    for pc, _ in pc_score.most_common():
        if pc in pcs:
            continue
        # Reject any tone that forms a minor 2nd (1 or 11 semitones) against an already-chosen chord tone!
        if any(((pc - existing) % 12) in (1, 11) for existing in pcs):
            continue
        pcs.append(pc)
        if len(pcs) >= 4:
            break
    # Ensure at least a clean 3-note chord (add 5th if needed)
    if len(pcs) < 3:
        fifth = (root_pc + 7) % 12
        if fifth not in pcs and not any(((fifth - e) % 12) in (1, 11) for e in pcs):
            pcs.append(fifth)

    # Build clean open voicing around C3..G4 (MIDI 48..67) for strings/harp/guitar
    base = 48 + ((root_pc - 48) % 12)
    if base > 55:
        base -= 12
    voicing = [base]
    for pc in pcs[1:]:
        p = base + ((pc - root_pc) % 12)
        if p - voicing[-1] <= 2:
            p += 12
        voicing.append(p)
    voicing.sort()

    # Bass register around E1..D3 (MIDI 36..50)
    bass_midi = 36 + ((root_pc - 36) % 12)
    if bass_midi < 38:
        bass_midi += 12
    return root_pc, voicing, bass_midi


# ==============================================================================
# 4. COMPOSE & RENDER: YONAH — POKÉMON PLATINUM "STARLIGHT LAKE" ARRANGEMENT
# ==============================================================================
def render_yonah(sdat):
    b701 = sdat.load_bank(701)  # BANK_BGM_FIELD
    b703 = sdat.load_bank(703)  # BANK_BGM_DUNGEON
    b704 = sdat.load_bank(704)  # BANK_BGM_OPEND (Warm Title Screen Grand Piano p15!)

    rh_by_bar, lh_by_bar = load_yonah_bars(MIDI_PATH)

    # 80-bar Platinum OST architecture (0-indexed output bars):
    #   Out  0..15  <- MIDI  0..15  : INTRO ("Starlight Over the Lake" — Music-Box High Register)
    #   === LOOP START (Out bar 16) ===
    #   Out 16..31  <- MIDI 16..31  : A1 ("Quiet Hearth / Twinleaf Night" — Intimate Piano, Upright Bass, Nylon Guitar)
    #   Out 32..47  <- MIDI 32..47  : B  ("Sinnoh Breeze / Lake" — Concert Flute, Harp Arpeggios, Rhodes, Clarinet Answers)
    #   Out 48..63  <- MIDI 48..63  : A' ("Moonlit Lake" — Clarinet->Flute, Silk Strings, Whisper Brush Shimmer)
    #   Out 64..71  <- MIDI 64..71  : C  ("Flowing Tears" — Rolling 8th Harp/Piano, Warm French Horn, Ethereal Choir)
    #   Out 72..79  <- MIDI 113..120: A''("Starlight Climax & Tender Return" — Full Chamber Swell -> Seamless Loop to Bar 16!)
    bar_map = (
        list(range(0, 16))      # Intro
        + list(range(16, 32))   # A1
        + list(range(32, 48))   # B
        + list(range(48, 64))   # A'
        + list(range(64, 72))   # C
        + list(range(113, 121)) # A'' Climax (ends cleanly on D7 -> resolves straight to Bar 16 Gm!)
    )
    NUM_BARS = len(bar_map)       # 80 bars
    LOOP_START_BAR = 16
    LOOP_END_BAR = NUM_BARS

    BPM = 90.0
    BEAT_S = 60.0 / BPM           # 0.6667s per quarter beat
    BAR_S = 3.0 * BEAT_S          # 2.0000s per 3/4 bar
    TOTAL_S = NUM_BARS * BAR_S    # 160.0s (Intro 32s + 128s Loop!)
    TAIL_S = 4.5
    N_SMP = int((TOTAL_S + TAIL_S) * SR)

    # Dedicated stems for clean studio EQ & individual hall reverb sends
    stem_names = [
        "piano", "rhodes", "harp", "guitar", "strings",
        "winds", "horn", "choir", "bells", "bass", "perc"
    ]
    stems = {k: np.zeros((N_SMP, 2), dtype=np.float32) for k in stem_names}

    def waltz_vel(beat_in_bar, bar_idx):
        """Expressive 3/4 waltz dynamic + 4-bar phrase arch."""
        if beat_in_bar < 0.35:
            bv = 1.00
        elif beat_in_bar < 1.35:
            bv = 0.80
        else:
            bv = 0.86
        # Gentle 4-bar phrase breathing curve
        p4 = bar_idx % 4
        arch = (0.90, 0.96, 1.04, 0.91)[p4]
        return bv * arch

    def human_dt(ms=5.0):
        return float(RNG.uniform(-ms, ms)) * 0.001

    print(f"Arranging Yonah: {NUM_BARS} bars @ {BPM} BPM ({TOTAL_S:.1f}s total, loop {LOOP_START_BAR*BAR_S:.1f}s..{TOTAL_S:.1f}s)...", flush=True)

    # Pre-extract harmony for every output bar
    bar_info = []
    for ob, mb in enumerate(bar_map):
        rh = rh_by_bar.get(mb, [])
        lh = lh_by_bar.get(mb, [])
        root_pc, voicing, bass_midi = extract_bar_harmony(rh, lh)
        bar_info.append((mb, rh, lh, root_pc, voicing, bass_midi))

    # --- SECTION-BY-SECTION PLATINUM ORCHESTRATION ---
    for ob, (mb, rh, lh, root_pc, voicing, bass_midi) in enumerate(bar_info):
        t_bar = ob * BAR_S

        # Identify musical section
        if ob < 16:
            sec = "INTRO"
        elif ob < 32:
            sec = "A1"
        elif ob < 48:
            sec = "B"
        elif ob < 64:
            sec = "Ap"
        elif ob < 72:
            sec = "C"
        else:
            sec = "CLIMAX"

        # Dynamic arc across the entire piece
        sec_dyn = {
            "INTRO":  0.74 if ob < 8 else 0.82,
            "A1":     0.78 if ob < 24 else 0.86,
            "B":      0.88 if ob < 40 else 0.94,
            "Ap":     0.86 if ob < 56 else 0.93,
            "C":      0.94,
            "CLIMAX": 1.00 if ob < 78 else (0.88 if ob == 78 else 0.78),
        }[sec]

        # Next bar downbeat time (for piano sustain pedal release)
        t_bar_end = t_bar + BAR_S

        # ======================================================================
        # A. GRAND PIANO (BANK 704 p15 Title Piano + subtle BANK 701 p2 air)
        #    Played expressively with natural chord roll, top-note singing voice,
        #    and realistic bar-wise sustain pedal resonance!
        # ======================================================================
        pno_gain = {
            "INTRO":  0.54,   # Clearer, warmer starlight piano presence!
            "A1":     0.52,
            "B":      0.24,   # Steps back gently so Concert Flute & Harp lead!
            "Ap":     0.40 if ob < 56 else 0.34,
            "C":      0.35,
            "CLIMAX": 0.38 if ob < 78 else 0.36,
        }[sec]

        rh_clusters = group_onsets(rh, tol=0.22)
        for ci, cl in enumerate(rh_clusters):
            cl_sorted = sorted(cl, key=lambda x: x[2])
            b_on = cl_sorted[0][0]
            wv = waltz_vel(b_on, ob) * sec_dyn
            top_p = cl_sorted[-1][2]
            # Roll chords softly bottom-to-top over 9..14ms
            roll_step = 0.011 if len(cl_sorted) >= 3 else 0.008
            for ni, (nb, ndur, pitch, _) in enumerate(cl_sorted):
                is_top = (ni == len(cl_sorted) - 1)
                t_note = t_bar + nb * BEAT_S + ni * roll_step + human_dt(4.0)
                # Sustain pedal holds chord notes gracefully through the bar!
                pedal_dur = max(ndur * BEAT_S, (t_bar_end - t_note) * (0.92 if is_top else 0.85))
                pedal_dur = min(pedal_dur, 2.35)
                # Give top melody extra singing clarity, especially in intimate A1 & Intro!
                top_boost = 1.10 if sec in ("INTRO", "A1") else 1.04
                v_note = wv * (top_boost if is_top else 0.68)
                # Subtle stereo spread across piano keyboard (low left -> high right)
                p_pan = np.clip((pitch - 66) / 48.0, -0.26, 0.26)
                add_to_stem(
                    stems["piano"], b704, 15, t_note, pitch, pedal_dur,
                    vel=v_note, pan=p_pan, gain=pno_gain, mode="piano",
                    rel_s=0.62 if sec in ("INTRO", "A1") else 0.48
                )
                # Subtle classic Platinum p2 crystalline hammer blend on high melody notes
                if is_top and pitch >= 68 and sec in ("INTRO", "A1", "Ap", "CLIMAX"):
                    add_to_stem(
                        stems["piano"], b701, 2, t_note, pitch, min(pedal_dur, 1.3),
                        vel=v_note * 0.72, pan=p_pan * 0.8, gain=pno_gain * 0.22, mode="piano", rel_s=0.38
                    )

        # Left-hand Piano accompaniment (warm, tender, pedal-sustained)
        lh_clusters = group_onsets(lh, tol=0.12)
        lh_scale = 0.74 if sec == "INTRO" else (0.64 if sec == "A1" else (0.54 if sec == "B" else 0.64))
        for cl in lh_clusters:
            cl_sorted = sorted(cl, key=lambda x: x[2])
            for ni, (nb, ndur, pitch, _) in enumerate(cl_sorted):
                # In B/Ap/C/Climax where dedicated Bass plays deep roots, avoid muddy piano notes below C2
                if sec not in ("INTRO", "A1") and pitch < 40:
                    pitch += 12
                t_note = t_bar + nb * BEAT_S + ni * 0.007 + human_dt(4.0)
                pedal_dur = max(ndur * BEAT_S, (t_bar_end - t_note) * 0.84)
                pedal_dur = min(pedal_dur, 2.15)
                wv = waltz_vel(nb, ob) * sec_dyn * 0.74
                p_pan = np.clip((pitch - 64) / 48.0, -0.28, 0.14)
                add_to_stem(
                    stems["piano"], b704, 15, t_note, pitch, pedal_dur,
                    vel=wv, pan=p_pan, gain=pno_gain * lh_scale, mode="piano", rel_s=0.55
                )

        # ======================================================================
        # B. SHIMMERING RHODES EP (BANK 701 p5 — Lake / Twinleaf Night Glue!)
        #    Soft warm harmonic cushion on beat 1 of B, A', C (omitted in Climax so mix stays airy!)
        # ======================================================================
        if sec in ("B", "Ap", "C"):
            ep_gain = 0.17 if sec == "B" else (0.15 if sec == "Ap" else 0.11)
            ep_voicing = [p + (12 if p < 55 else 0) for p in voicing[:4]]
            for vi, ep_p in enumerate(ep_voicing):
                t_ep = t_bar + vi * 0.016 + human_dt(3.0)
                add_to_stem(
                    stems["rhodes"], b701, 5, t_ep, ep_p, BAR_S * 0.90,
                    vel=0.70 * sec_dyn, pan=-0.16 + 0.09 * vi, gain=ep_gain,
                    mode="pluck", decay_tau=1.8, rel_s=0.52
                )

        # ======================================================================
        # C. CONCERT HARP (BANK 701 p46 — Unmistakable Platinum *Lake* Signature!)
        # ======================================================================
        if sec == "INTRO":
            # Delicate crystalline answering droplets on even-numbered bars (bars 2,4,6...)
            if ob % 2 == 1:
                harp_notes = [p + 12 for p in voicing[:3]] + [voicing[0] + 24]
                for hi, hp in enumerate(harp_notes):
                    t_h = t_bar + (1.0 + hi * 0.5) * BEAT_S + human_dt(4.0)
                    if t_h < t_bar_end - 0.05:
                        add_to_stem(
                            stems["harp"], b701, 46, t_h, hp, 1.2,
                            vel=(0.64 + 0.06 * hi) * sec_dyn, pan=0.26 - 0.04 * hi,
                            gain=0.24, mode="pluck", decay_tau=1.35, rel_s=0.55
                        )
        elif sec == "A1":
            # Soft answering sparkles in breathing gaps (every 2 bars)
            if ob % 2 == 1:
                harp_notes = [p + 12 for p in voicing[:3]]
                for hi, hp in enumerate(harp_notes):
                    t_h = t_bar + (1.5 + hi * 0.5) * BEAT_S + human_dt(4.0)
                    add_to_stem(
                        stems["harp"], b701, 46, t_h, hp, 1.1,
                        vel=0.66 * sec_dyn, pan=0.28, gain=0.23,
                        mode="pluck", decay_tau=1.3, rel_s=0.50
                    )
        elif sec in ("B", "C", "CLIMAX"):
            # Flowing *Lake*-style 6-eighth-note ascending/undulating harp arpeggios!
            v_arp = [p for p in voicing[:4]]
            while len(v_arp) < 4:
                v_arp.append(v_arp[-1] + 12)
            # 6 eighth notes per 3/4 bar: 1, 2, 3, 4, 3, 2 (gentle wave!)
            pattern = [v_arp[0], v_arp[1], v_arp[2], v_arp[3], v_arp[1] + 12, v_arp[2]]
            if ob == 79:
                # Final bar before loop: delicate descending starlight cascade -> lands softly on Gm!
                pattern = [v_arp[2] + 12, v_arp[1] + 12, v_arp[0] + 12, v_arp[2], v_arp[1], v_arp[0]]
            h_gain = 0.28 if sec == "B" else (0.26 if sec == "C" else 0.29)
            for ei, hp in enumerate(pattern):
                while hp < 52:
                    hp += 12
                while hp > 86:
                    hp -= 12
                t_h = t_bar + ei * 0.5 * BEAT_S + human_dt(4.0)
                hv = (0.86 if ei == 0 else (0.72 if ei in (2, 4) else 0.62)) * sec_dyn
                add_to_stem(
                    stems["harp"], b701, 46, t_h, hp, 1.05,
                    vel=hv, pan=0.28 - 0.03 * ei, gain=h_gain,
                    mode="pluck", decay_tau=1.25, rel_s=0.48
                )
        elif sec == "Ap":
            # Gentle quarter-note waltz harp glow (beat 1 & beat 3)
            for bi, idx_v in [(0.0, 0), (1.0, 1), (2.0, 2), (2.5, 3)]:
                hp = voicing[idx_v % len(voicing)] + (12 if idx_v >= 2 else 0)
                t_h = t_bar + bi * BEAT_S + human_dt(4.0)
                add_to_stem(
                    stems["harp"], b701, 46, t_h, hp, 1.1,
                    vel=0.70 * sec_dyn, pan=0.26, gain=0.24,
                    mode="pluck", decay_tau=1.3, rel_s=0.50
                )

        # ======================================================================
        # D. NYLON ACOUSTIC GUITAR (BANK 701 p24 — Intimate Twinleaf Chamber!)
        #    Tender 3/4 waltz inner plucks in A1 (beats 2 & 3)
        # ======================================================================
        if sec == "A1":
            g_ch = [p for p in voicing[1:3]]
            if not g_ch:
                g_ch = [voicing[0] + 7]
            for beat_g, gv in [(1.0, 0.70), (2.0, 0.62)]:
                for gi, gp in enumerate(g_ch):
                    while gp < 52:
                        gp += 12
                    t_g = t_bar + beat_g * BEAT_S + gi * 0.012 + human_dt(4.0)
                    add_to_stem(
                        stems["guitar"], b701, 24, t_g, gp, 0.85,
                        vel=gv * sec_dyn, pan=-0.24 + 0.05 * gi, gain=0.20,
                        mode="pluck", decay_tau=0.85, rel_s=0.35
                    )

        # ======================================================================
        # E. BASS FOUNDATION (Upright Acoustic p32 in A1, Velvet Lake Bass p64 in B/Ap/C/Climax)
        # ======================================================================
        if sec == "A1":
            # Warm plucked upright bass on Beat 1 (+ gentle Beat 3 passing root on odd bars)
            add_to_stem(
                stems["bass"], b701, 32, t_bar + human_dt(3.0), bass_midi, BAR_S * 0.88,
                vel=0.82 * sec_dyn, pan=0.0, gain=0.40, mode="pluck", decay_tau=1.8, rel_s=0.32
            )
            if ob % 2 == 1 and ob + 1 < NUM_BARS:
                # Subtle fifth on beat 3 for gentle waltz sway
                add_to_stem(
                    stems["bass"], b701, 32, t_bar + 2.0 * BEAT_S + human_dt(3.0), bass_midi + 7, BEAT_S * 0.90,
                    vel=0.58 * sec_dyn, pan=0.0, gain=0.32, mode="pluck", decay_tau=0.8, rel_s=0.25
                )
        elif sec in ("B", "Ap", "C", "CLIMAX"):
            # Smooth velvety *Lake* bass (p64) with warm sustained flow!
            b_gain = 0.36 if sec in ("B", "Ap") else 0.40
            # Beat 1 anchor
            add_to_stem(
                stems["bass"], b701, 64, t_bar + human_dt(2.0), bass_midi, BEAT_S * 1.92,
                vel=0.86 * sec_dyn, pan=0.0, gain=b_gain, mode="wind",
                atk_s=0.025, rel_s=0.25, swell=0.08, taper_end=0.15
            )
            # Beat 3 warm harmonic glide (fifth or octave up, or walking approach to next bar!)
            next_bass = bar_info[(ob + 1) if (ob + 1) < NUM_BARS else LOOP_START_BAR][5]
            if abs(next_bass - bass_midi) in (2, 3, 5, 7) and ob % 2 == 1:
                step_p = bass_midi + (7 if bass_midi <= 43 else -5)
            else:
                step_p = bass_midi + 7 if bass_midi <= 45 else bass_midi
            if ob == 79:
                step_p = bass_midi  # solid D dominant anchor before looping back to G!
            add_to_stem(
                stems["bass"], b701, 64, t_bar + 2.0 * BEAT_S + human_dt(2.0), step_p, BEAT_S * 0.92,
                vel=0.68 * sec_dyn, pan=0.0, gain=b_gain * 0.88, mode="wind",
                atk_s=0.025, rel_s=0.22, taper_end=0.20
            )

        # ======================================================================
        # F. EXPRESSIVE WOODWINDS — Concert Flute (p73) & Warm Clarinet (p71)
        #    Singing legato melody with breath swells, vibrato, & Sinnoh answers!
        # ======================================================================
        # Extract the clean top melody line of this bar from RH clusters
        mel_line = []
        for ci, cl in enumerate(rh_clusters):
            hi = max(cl, key=lambda x: x[2])
            b0 = hi[0]
            nxt_b = rh_clusters[ci + 1][0][0] if ci + 1 < len(rh_clusters) else 3.0
            leg_dur = max(0.45, min(nxt_b - b0, 2.85))
            mel_line.append((b0, leg_dur, hi[2]))

        if sec == "A1" and ob >= 24:
            # Bars 25..32: Warm Clarinet (p71) enters tenderly an octave above low RH!
            for b0, ldur, mp in mel_line:
                cp = mp + 12 if mp < 64 else mp
                t_n = t_bar + b0 * BEAT_S + human_dt(5.0)
                add_to_stem(
                    stems["winds"], b701, 71, t_n, cp, ldur * BEAT_S * 0.96,
                    vel=waltz_vel(b0, ob) * 0.72, pan=-0.12, gain=0.24,
                    mode="wind", atk_s=0.085, rel_s=0.30, swell=0.22, taper_end=0.22,
                    vibrato_hz=4.8, vibrato_cents=9.0, vib_delay=0.26
                )

        elif sec == "B":
            # Concert Flute (p73) sings the soaring chorus melody in its warmest register (D5..G6)!
            for b0, ldur, mp in mel_line:
                fp = mp + 12 if mp < 72 else mp
                while fp > 86:
                    fp -= 12
                t_n = t_bar + b0 * BEAT_S + human_dt(5.0)
                add_to_stem(
                    stems["winds"], b701, 73, t_n, fp, ldur * BEAT_S * 0.96,
                    vel=waltz_vel(b0, ob) * 0.88, pan=-0.10, gain=0.29,
                    mode="wind", atk_s=0.075, rel_s=0.30, swell=0.24, taper_end=0.20,
                    vibrato_hz=5.1, vibrato_cents=11.5, vib_delay=0.22
                )
            # Sinnoh Chamber Call-and-Response: Warm Clarinet (p71) answers on phrase-end held bars!
            if (ob - 32) in (2, 3, 6, 7, 10, 11, 14, 15):
                c_tones = [p for p in voicing if 55 <= p <= 70]
                if len(c_tones) >= 2:
                    t_ans = t_bar + 1.0 * BEAT_S + human_dt(4.0)
                    add_to_stem(
                        stems["winds"], b701, 71, t_ans, c_tones[-1], BEAT_S * 0.96,
                        vel=0.74 * sec_dyn, pan=0.20, gain=0.26,
                        mode="wind", atk_s=0.085, rel_s=0.26, swell=0.18, taper_end=0.20
                    )
                    add_to_stem(
                        stems["winds"], b701, 71, t_ans + BEAT_S, c_tones[-2], BEAT_S * 0.95,
                        vel=0.68 * sec_dyn, pan=0.20, gain=0.26,
                        mode="wind", atk_s=0.075, rel_s=0.32, swell=0.15, taper_end=0.28
                    )

        elif sec == "Ap":
            # First half (48..55): Warm Clarinet sings intimately; Second half (56..63): Concert Flute soars!
            is_flute = (ob >= 56)
            prg = 73 if is_flute else 71
            w_pan = -0.10 if is_flute else 0.12
            w_gain = 0.28 if is_flute else 0.26
            for b0, ldur, mp in mel_line:
                wp = mp + (12 if (is_flute and mp < 72) else 0)
                while wp > 85:
                    wp -= 12
                t_n = t_bar + b0 * BEAT_S + human_dt(5.0)
                add_to_stem(
                    stems["winds"], b701, prg, t_n, wp, ldur * BEAT_S * 0.95,
                    vel=waltz_vel(b0, ob) * 0.85, pan=w_pan, gain=w_gain,
                    mode="wind", atk_s=0.08, rel_s=0.30, swell=0.22, taper_end=0.22,
                    vibrato_hz=5.0, vibrato_cents=10.5, vib_delay=0.24
                )

        elif sec in ("C", "CLIMAX"):
            # Concert Flute soars cleanly in its warmest singing range (D5..G6)!
            fade_c = 0.82 if ob == 78 else (0.64 if ob == 79 else 1.0)
            for b0, ldur, mp in mel_line:
                fp = mp + 12 if mp < 72 else mp
                while fp > 86:
                    fp -= 12
                t_n = t_bar + b0 * BEAT_S + human_dt(5.0)
                add_to_stem(
                    stems["winds"], b701, 73, t_n, fp, ldur * BEAT_S * 0.96,
                    vel=waltz_vel(b0, ob) * 0.90 * fade_c, pan=-0.08, gain=0.31,
                    mode="wind", atk_s=0.075, rel_s=0.32, swell=0.24, taper_end=0.22,
                    vibrato_hz=5.1, vibrato_cents=11.5, vib_delay=0.20
                )

        # ======================================================================
        # G. WARM FRENCH HORN (BANK 701 p60 — Noble Platinum Counter-Line in C & Climax)
        # ======================================================================
        if sec in ("C", "CLIMAX") and ob < 79:
            # Sings warm, singing chord-tone counterline in golden tenor/alto range (50..65)
            h_tones = [p for p in voicing if 50 <= p <= 66]
            if not h_tones:
                h_tones = [voicing[0] + 12]
            h_note1 = h_tones[-1]
            h_note2 = h_tones[0] if len(h_tones) > 1 else (h_note1 - 2)
            h_gain = 0.22 if sec == "C" else 0.25
            add_to_stem(
                stems["horn"], b701, 60, t_bar + 0.02, h_note1, BEAT_S * 1.95,
                vel=0.76 * sec_dyn, pan=0.16, gain=h_gain,
                mode="bowed", atk_s=0.16, rel_s=0.45, swell=0.24, taper_end=0.22
            )
            if ob % 2 == 1:
                add_to_stem(
                    stems["horn"], b701, 60, t_bar + 2.0 * BEAT_S, h_note2, BEAT_S * 0.95,
                    vel=0.68 * sec_dyn, pan=0.16, gain=h_gain * 0.92,
                    mode="bowed", atk_s=0.12, rel_s=0.40, swell=0.15, taper_end=0.25
                )

        # ======================================================================
        # H. LUSH VELVET STRINGS (BANK 701 p50 Warm Strings + p48 Silk Strings)
        #    Slow breathing pads — LPF'd to 2.6 kHz so ZERO buzz, pure warmth!
        # ======================================================================
        str_gain = 0.0
        use_p48 = False
        if sec == "INTRO" and ob >= 8:
            str_gain = 0.14 + 0.014 * (ob - 8)
        elif sec == "A1" and ob >= 24:
            str_gain = 0.15 + 0.010 * (ob - 24)
        elif sec == "B":
            str_gain = 0.21 if ob < 40 else 0.24
            use_p48 = (ob >= 40)
        elif sec == "Ap":
            str_gain = 0.21 if ob < 56 else 0.25
            use_p48 = (ob >= 56)
        elif sec == "C":
            str_gain = 0.26
            use_p48 = True
        elif sec == "CLIMAX":
            str_gain = 0.28 if ob < 78 else (0.22 if ob == 78 else 0.14)
            use_p48 = (ob < 79)

        if str_gain > 0.0:
            # Spread voicing gently across stereo stage (cello center-left, violas right, violins wide)
            s_notes = voicing[:3]
            if len(s_notes) >= 2:
                # Add warm octave violin sheen only in lush sections
                if sec in ("B", "Ap", "C", "CLIMAX"):
                    s_notes = s_notes + [s_notes[1] + 12]
            pans = (-0.28, 0.24, -0.18, 0.30)
            for si, sp in enumerate(s_notes):
                add_to_stem(
                    stems["strings"], b701, 50, t_bar + 0.01 * si, sp, BAR_S * 0.96,
                    vel=0.78 * sec_dyn, pan=pans[si % len(pans)], gain=str_gain * 0.72,
                    mode="pad", atk_s=0.38, rel_s=0.75, swell=0.22, taper_end=0.20
                )
                if use_p48:
                    add_to_stem(
                        stems["strings"], b701, 48, t_bar + 0.02 * si, sp, BAR_S * 0.95,
                        vel=0.74 * sec_dyn, pan=-pans[si % len(pans)] * 0.7, gain=str_gain * 0.45,
                        mode="bowed", atk_s=0.32, rel_s=0.68, swell=0.20, taper_end=0.22,
                        vibrato_hz=4.9, vibrato_cents=8.0, vib_delay=0.35
                    )

        # ======================================================================
        # I. ETHEREAL CHOIR HALO (BANK 701 p53 — Tucked Deep in Reverb!)
        #    Enters only in late C (bars 68..71) & Climax (bars 72..78) for magic!
        # ======================================================================
        if 68 <= ob <= 78:
            ch_gain = 0.14 if ob < 72 else (0.20 if ob < 77 else 0.12)
            # Soft open fifth + 3rd halo in octave 5 (MIDI 67..79)
            c_notes = [p + 12 for p in voicing[:3]]
            for ci, cp in enumerate(c_notes):
                while cp < 65:
                    cp += 12
                while cp > 81:
                    cp -= 12
                add_to_stem(
                    stems["choir"], b701, 53, t_bar + 0.03 * ci, cp, BAR_S * 0.94,
                    vel=0.72 * sec_dyn, pan=-0.22 + 0.22 * ci, gain=ch_gain,
                    mode="pad", atk_s=0.52, rel_s=0.95, swell=0.25, taper_end=0.25
                )

        # ======================================================================
        # J. STARLIGHT BELLS — Glockenspiel (p9) & Vibraphone (p11)
        #    Delicate crystalline droplets (NEVER overused!)
        # ======================================================================
        if sec == "INTRO" and mel_line:
            # Crystalline music-box shimmer on beat 1 top note
            b0, _, top_m = mel_line[0]
            if b0 < 0.35:
                gp = top_m if top_m <= 93 else top_m - 12
                add_to_stem(
                    stems["bells"], b701, 9, t_bar + b0 * BEAT_S + 0.012, gp, 1.3,
                    vel=0.60 * sec_dyn, pan=0.20 if ob % 2 == 0 else -0.20,
                    gain=0.14, mode="pluck", decay_tau=1.1, rel_s=0.55
                )
        elif sec == "B" and (ob % 2 == 0) and mel_line:
            # Warm Vibraphone (p11) luminous chime on alternating bar downbeats!
            vp = mel_line[0][2]
            while vp < 69:
                vp += 12
            add_to_stem(
                stems["bells"], b701, 11, t_bar + 0.015, vp, 1.6,
                vel=0.68 * sec_dyn, pan=-0.24, gain=0.18,
                mode="pluck", decay_tau=1.45, rel_s=0.60
            )
        elif sec == "CLIMAX" and ob < 78 and mel_line:
            # Starlight Glockenspiel droplets on Climax melody peaks!
            for b0, _, mp in mel_line[:2]:
                if b0 < 0.35 or b0 >= 1.9:
                    gp = mp + 12 if mp < 76 else mp
                    while gp > 94:
                        gp -= 12
                    add_to_stem(
                        stems["bells"], b701, 9, t_bar + b0 * BEAT_S + 0.01, gp, 1.2,
                        vel=0.62 * sec_dyn, pan=0.24 if b0 < 0.5 else -0.22,
                        gain=0.13, mode="pluck", decay_tau=1.05, rel_s=0.55
                    )

        # ======================================================================
        # K. WHISPER BRUSHED WALTZ SHIMMER (BANK 703 p1 Lake Kit — Ultra Subtle!)
        #    Adds gentle floating Lake/Snowpoint pulse in A' second half & Climax
        # ======================================================================
        if (56 <= ob < 64) or (72 <= ob < 78):
            # Very soft closed hi-hat brush on beats 2 & 3 (just air & shimmer!)
            for hb, hv in [(1.0, 0.42), (2.0, 0.36), (2.5, 0.26)]:
                add_to_stem(
                    stems["perc"], b703, 1, t_bar + hb * BEAT_S + human_dt(3.0),
                    42, 0.14, vel=hv * sec_dyn, pan=0.20, gain=0.075,
                    mode="perc", decay_tau=0.09, rel_s=0.08
                )

    # ==========================================================================
    # 5. PER-STEM EQ, PLATINUM STEREO ECHO, & CONCERT-HALL MIXING
    # ==========================================================================
    print("Applying per-stem studio EQ, stereo echoes, and concert-hall reverb...", flush=True)

    # Sculpt every stem into its own clean frequency pocket so NOTHING clashes!
    stems["piano"]   = eq_band(stems["piano"],   hp_hz=72.0,  lp_hz=7600.0, order=2)
    stems["rhodes"]  = eq_band(stems["rhodes"],  hp_hz=210.0, lp_hz=3600.0, order=2)
    stems["harp"]    = eq_band(stems["harp"],    hp_hz=230.0, lp_hz=8800.0, order=2)
    stems["guitar"]  = eq_band(stems["guitar"],  hp_hz=180.0, lp_hz=5000.0, order=2)
    stems["strings"] = eq_band(stems["strings"], hp_hz=220.0, lp_hz=2450.0, order=2)  # Silky velvet, zero mud or DS buzz!
    stems["winds"]   = eq_band(stems["winds"],   hp_hz=280.0, lp_hz=4500.0, order=2)  # Warm breathy flute/clarinet!
    stems["horn"]    = eq_band(stems["horn"],    hp_hz=160.0, lp_hz=2150.0, order=2)  # Golden mellow French horn!
    stems["choir"]   = eq_band(stems["choir"],   hp_hz=420.0, lp_hz=2350.0, order=2)  # Pure ethereal halo!
    stems["bells"]   = eq_band(stems["bells"],   hp_hz=480.0, lp_hz=9400.0, order=2)
    stems["bass"]    = eq_band(stems["bass"],    hp_hz=36.0,  lp_hz=780.0,  order=2)  # Deep warm clean foundation!
    stems["perc"]    = eq_band(stems["perc"],    hp_hz=2400.0, lp_hz=8500.0, order=2) # Pure airy brush shimmer!

    # Authentic Platinum SEQ_D_LAKE opposite-pan stereo echoes on Harp & Winds!
    stems["harp"]  = apply_pingpong_echo(stems["harp"],  delay_s=0.5 * BEAT_S, feedback=0.22, wet=0.20, lp_hz=3600.0)
    stems["winds"] = apply_pingpong_echo(stems["winds"], delay_s=0.5 * BEAT_S, feedback=0.16, wet=0.14, lp_hz=2800.0)

    # Per-stem reverb sends (spacious hall like Lake & Moonlit Lake II while keeping leads crisp!)
    reverb_sends = {
        "piano":   0.26,
        "rhodes":  0.34,
        "harp":    0.42,
        "guitar":  0.24,
        "strings": 0.56,
        "winds":   0.40,
        "horn":    0.42,
        "choir":   0.70,
        "bells":   0.62,
        "bass":    0.03,
        "perc":    0.20,
    }

    dry_mix = np.zeros((N_SMP, 2), dtype=np.float32)
    wet_bus = np.zeros((N_SMP, 2), dtype=np.float32)
    for name, buf in stems.items():
        dry_mix += buf
        wet_bus += buf * reverb_sends[name]

    hall_wet = studio_hall_reverb(wet_bus, room_size=0.83, damp=0.46, predelay_ms=24.0, width=0.90)
    mix = dry_mix + hall_wet * 0.45

    # Gentle master polish (clean sub cut, warm natural top rolloff, zero harshness)
    mix = eq_band(mix, hp_hz=30.0, lp_hz=12500.0, order=2)

    # Seamless loop-tail wrap (tail after bar 80 wraps cleanly onto bar 16!)
    loop_start_smp = int(LOOP_START_BAR * BAR_S * SR)
    loop_end_smp = int(LOOP_END_BAR * BAR_S * SR)

    # Keep a copy of the natural loop transition for our audition WAV before slicing
    mix_loop = mix[:loop_end_smp].copy()
    tail_len = min(int(3.2 * SR), len(mix) - loop_end_smp, loop_end_smp - loop_start_smp)
    if tail_len > 0:
        fade = np.linspace(1.0, 0.0, tail_len, dtype=np.float32)[:, None]
        mix_loop[loop_start_smp : loop_start_smp + tail_len] += mix[loop_end_smp : loop_end_smp + tail_len] * fade

    # Gentle natural mastering (preserve dynamic breathing! No brick-wall crushing!)
    peak = float(np.max(np.abs(mix_loop)))
    target_peak = 0.88
    if peak > 1e-6:
        mix_loop *= (target_peak / peak)
    # Very gentle analog warmth glue
    mix_loop = np.tanh(mix_loop * 1.06) / math.tanh(1.06)
    mix_loop *= (target_peak / max(1e-6, float(np.max(np.abs(mix_loop)))))
    mix_loop = np.clip(mix_loop, -0.95, 0.95)

    # Export OGG with LOOPSTART / LOOPLENGTH Vorbis tags
    out_ogg = os.path.join(BGM_DIR, "yonah_sinnoh.ogg")
    os.makedirs(os.path.dirname(out_ogg), exist_ok=True)
    with sf.SoundFile(out_ogg, "w", samplerate=SR, channels=2, format="OGG", subtype="VORBIS") as f:
        for i in range(0, len(mix_loop), 65536):
            f.write(mix_loop[i : i + 65536])
    inject_ogg_loop_tags(out_ogg, loop_start_smp, loop_end_smp - loop_start_smp)

    rms = float(np.sqrt(np.mean(mix_loop ** 2)))
    print(
        f"OGG: {out_ogg} ({os.path.getsize(out_ogg):,} B) | dur={len(mix_loop)/SR:.1f}s | "
        f"peak={20*math.log10(max(1e-6, float(np.max(np.abs(mix_loop))))):.2f} dB | "
        f"rms={20*math.log10(max(1e-6, rms)):.2f} dB | loop={loop_start_smp}..{loop_end_smp}",
        flush=True
    )

    # Export FULL continuous audition WAV (Intro -> Full Loop -> 8 bars of Loop 2 with fadeout,
    # plus a compact 60s highlight WAV for fast critical ear-audit!)
    out_full_wav = os.path.join(SCRATCH_DIR, "preview_yonah_sinnoh_v4_full.wav")
    loop_extra = mix_loop[loop_start_smp : loop_start_smp + int(16.0 * SR)].copy()
    fo = int(3.0 * SR)
    loop_extra[-fo:] *= np.linspace(1.0, 0.0, fo, dtype=np.float32)[:, None]
    full_aud = np.concatenate([mix_loop, loop_extra], axis=0)
    with wave.open(out_full_wav, "wb") as wf:
        wf.setnchannels(2); wf.setsampwidth(2); wf.setframerate(SR)
        wf.writeframes((full_aud * 32767.0).astype("<i2").tobytes())
    print(f"FULL WAV: {out_full_wav} ({len(full_aud)/SR:.1f}s)", flush=True)

    # Compact highlight sampler (Intro 0..18s, A1 32..50s, B 64..84s, A' 110..126s, C+Climax+Loop 132..168s)
    slices = [(0.0, 18.0), (32.0, 50.0), (64.0, 86.0), (112.0, 128.0), (132.0, 168.0)]
    parts = [full_aud[int(a * SR) : min(len(full_aud), int(b * SR))].copy() for a, b in slices]
    prev = parts[0]
    xf = int(1.0 * SR)
    for nxt in parts[1:]:
        w = np.linspace(1.0, 0.0, xf, dtype=np.float32)[:, None]
        prev = np.concatenate([prev[:-xf], prev[-xf:] * w + nxt[:xf] * (1.0 - w), nxt[xf:]], axis=0)
    prev[-int(1.8 * SR):] *= np.linspace(1.0, 0.0, int(1.8 * SR), dtype=np.float32)[:, None]
    out_hl_wav = os.path.join(SCRATCH_DIR, "preview_yonah_sinnoh_v4_highlights.wav")
    with wave.open(out_hl_wav, "wb") as wf:
        wf.setnchannels(2); wf.setsampwidth(2); wf.setframerate(SR)
        wf.writeframes((prev * 32767.0).astype("<i2").tobytes())
    print(f"HIGHLIGHTS WAV: {out_hl_wav} ({len(prev)/SR:.1f}s)", flush=True)


if __name__ == "__main__":
    sdat = SDAT(SDAT_PATH)
    render_yonah(sdat)
