#!/usr/bin/env python3
"""
Zero's Superboss Battle Theme: "最後の歌 (The Final Song)" - Drakengard 3
Arranged & Rendered through Pokémon Platinum's REAL Soundbanks (FIELD 701 + BATTLE 702 + DUNGEON 703):
  - Intro (0:00..0:15): Solitary haunting cathedral chimes (Music Box + Celesta + Tubular Bells)
  - Main Boss Loop (64s, Movement V Climax 5:01..6:05):
      * Real monophonic vocal melody traced cleanly via pYIN on isolated vocals.wav
        -> Haunting Choir (BATTLE 53) + Expressive Solo Violin (BATTLE 40) + Soprano Flute (BATTLE 73)
      * Real monophonic bassline traced cleanly via pYIN on isolated bass.wav
        -> Gothic Pipe Organ (DUNGEON 19) + French Horn / Low Brass (BATTLE 60/57)
      * Clean beat-locked harmonic chords (true triads from smoothed chroma, zero clashing notes!)
        -> Dark Sinnoh Strings (DUNGEON 48) + Rhythmic Concert Harp (FIELD 46) & Giratina Pizzicato (BATTLE 45)
      * Real ceremonial war percussion from drums.wav
        -> In-key Timpani (BATTLE 47) + Low War Toms/Kick + Dramatic Snare/Crash (BATTLE 1)
"""
import os, sys, math
import numpy as np
import soundfile as sf
import librosa
from scipy.ndimage import median_filter
from scipy.signal import butter, sosfiltfilt, find_peaks

sys.path.insert(0, r'K:\Platinum Vita\tools')
import platinum_studio_synth as pss

INTRO_DIR = r'C:\Users\Sophie\.gemini\antigravity\brain\e0076fe5-d0ee-437b-9b22-05a99382bd6a\scratch\stems_zero_intro'
CLIMAX_DIR = r'C:\Users\Sophie\.gemini\antigravity\brain\e0076fe5-d0ee-437b-9b22-05a99382bd6a\scratch\stems_zero_climax'


def extract_clean_monophonic_notes(wav_path, t_start, t_end, fmin, fmax,
                                   hop=256, min_dur=0.11, rms_floor=0.015,
                                   med_win=7, vel_range=(68, 122)):
    """
    Extract super-clean, singing monophonic notes from an isolated stem (vocals or bass)
    using librosa.pyin + median smoothing + syllable/phrase segmentation + real RMS dynamics!
    Returns list of (rel_start_s, dur_s, midi_note, vel).
    """
    y, sr = librosa.load(wav_path, sr=22050, mono=True)
    s0 = int(t_start * sr)
    s1 = min(len(y), int(t_end * sr))
    seg = y[s0:s1]

    f0, voiced_flag, voiced_prob = librosa.pyin(
        seg, fmin=fmin, fmax=fmax, sr=sr, hop_length=hop, frame_length=2048
    )
    rms = librosa.feature.rms(y=seg, frame_length=1024, hop_length=hop)[0]
    n_fr = min(len(f0), len(rms))
    f0 = f0[:n_fr]
    vp = voiced_prob[:n_fr]
    rms = rms[:n_fr]
    fps = sr / hop

    # Convert to MIDI floats, fill tiny 1-2 frame gaps, apply median filter to kill vibrato wobble
    midi = np.full(n_fr, np.nan, dtype=np.float32)
    valid = (~np.isnan(f0)) & (vp >= 0.12) & (rms >= rms_floor)
    midi[valid] = 69.0 + 12.0 * np.log2(f0[valid] / 440.0)

    # Fill isolated <=3 frame dropouts inside sustained vocal phrases
    for i in range(1, n_fr - 3):
        if np.isnan(midi[i]) and not np.isnan(midi[i - 1]):
            for j in range(i + 1, min(n_fr, i + 4)):
                if not np.isnan(midi[j]) and abs(midi[j] - midi[i - 1]) < 2.5:
                    midi[i:j] = midi[i - 1]
                    break

    # Median-smooth valid regions to snap cleanly to intended sung semitone (keeps phrasing, removes wobble!)
    quant = np.full(n_fr, -1, dtype=np.int32)
    i = 0
    while i < n_fr:
        if np.isnan(midi[i]):
            i += 1
            continue
        j = i
        while j < n_fr and not np.isnan(midi[j]):
            j += 1
        chunk = midi[i:j]
        if len(chunk) >= 3:
            sm = median_filter(chunk, size=min(med_win, len(chunk) | 1))
        else:
            sm = chunk
        quant[i:j] = np.round(sm).astype(np.int32)
        i = j

    # Segment contiguous identical-semitone runs; also split on sharp vocal re-articulations (RMS dip+rise)
    rms_max = float(np.percentile(rms[rms > rms_floor], 95)) if np.any(rms > rms_floor) else 0.1
    notes = []
    i = 0
    while i < n_fr:
        p = int(quant[i])
        if p < 0:
            i += 1
            continue
        j = i + 1
        while j < n_fr and int(quant[j]) == p:
            j += 1
        dur = (j - i) / fps
        if dur >= min_dur:
            r_mean = float(np.mean(rms[i:j]))
            r_norm = min(1.0, r_mean / max(1e-6, rms_max))
            vel = int(round(vel_range[0] + (vel_range[1] - vel_range[0]) * (r_norm ** 0.65)))
            notes.append((i / fps, dur, p, max(40, min(127, vel))))
        i = j

    # Merge tiny micro-glitches (e.g. if note A -> 100ms glitch -> note A, absorb)
    merged = []
    for n in notes:
        if merged and n[2] == merged[-1][2] and (n[0] - (merged[-1][0] + merged[-1][1])) < 0.08:
            prev = merged[-1]
            merged[-1] = (prev[0], (n[0] + n[1]) - prev[0], prev[2], max(prev[3], n[3]))
        else:
            merged.append(n)
    return merged


def extract_intro_chimes(wav_path, max_sec=14.8):
    """Extract Zero's haunting cathedral bell intro notes cleanly (0:00..14.8s)."""
    y, sr = librosa.load(wav_path, sr=22050, mono=True)
    y = y[:int(max_sec * sr)]
    onsets = librosa.onset.onset_detect(y=y, sr=sr, units='time', backtrack=True, delta=0.075, wait=6)
    chimes = []
    for idx, t0 in enumerate(onsets):
        s0 = int(t0 * sr)
        s1 = min(len(y), s0 + int(0.32 * sr))
        seg = y[s0:s1]
        if len(seg) < 1024:
            continue
        rms = float(np.sqrt(np.mean(seg ** 2)))
        if rms < 0.018:
            continue
        win = seg * np.hanning(len(seg))
        spec = np.abs(np.fft.rfft(win, n=32768))
        freqs = np.fft.rfftfreq(32768, 1.0 / sr)
        # Focus on clear bell fundamental range (D4..D6 = 290..1250 Hz) to avoid high overtone jumps!
        mask = (freqs >= 290.0) & (freqs <= 1350.0)
        pk_f = freqs[mask][int(np.argmax(spec[mask]))]
        midi = int(round(69 + 12 * np.log2(pk_f / 440.0)))
        # Avoid rapid duplicate re-triggers within 0.22s so every chime rings like glass
        if chimes and (t0 - chimes[-1][0]) < 0.22:
            continue
        vel = int(round(74 + 42 * min(1.0, (rms / 0.12) ** 0.7)))
        dur = 0.95 if idx + 1 >= len(onsets) else min(1.5, max(0.42, float(onsets[idx + 1] - t0) * 1.45))
        chimes.append((float(t0), dur, midi, min(116, vel)))
    return chimes


def build_clean_chords_from_stems(other_wav, guitar_wav, bass_notes, t_start, t_end, beat_dur=0.4702):
    """
    Build lush, 100% consonant 3-note gothic triads (minor / major / diminished / sus4)
    aligned to every 2 beats (half-bar) using real smoothed chroma + extracted bass root!
    Zero random clashing semitones!
    """
    yo, sr = librosa.load(other_wav, sr=22050, mono=True)
    yg, _ = librosa.load(guitar_wav, sr=22050, mono=True)
    s0 = int(t_start * sr)
    s1 = min(len(yo), len(yg), int(t_end * sr))
    yh = yo[s0:s1] + yg[s0:s1]
    chroma = librosa.feature.chroma_cqt(y=yh, sr=sr, hop_length=512)
    fps = sr / 512.0
    total_dur = (s1 - s0) / sr

    # Helper to find active bass pitch class at time t
    def bass_pc_at(t_mid):
        for st, dur, k, v in bass_notes:
            if st - 0.08 <= t_mid <= st + dur + 0.08:
                return k % 12
        return None

    # Standard triad templates (minor, major, dim, sus4, sus2)
    templates = [
        (0, 3, 7),   # minor (Drakengard signature!)
        (0, 4, 7),   # major
        (0, 3, 6),   # diminished (tragic gothic tension!)
        (0, 5, 7),   # sus4
        (0, 2, 7),   # sus2
    ]

    step = beat_dur * 2.0  # evaluate harmony every 2 beats (~0.94s)
    chord_spans = []
    t = 0.0
    while t < total_dur - 0.1:
        t1 = min(total_dur, t + step)
        f0 = int(t * fps)
        f1 = max(f0 + 1, min(chroma.shape[1], int(t1 * fps)))
        vec = np.mean(chroma[:, f0:f1], axis=1)
        vec = vec / (np.max(vec) + 1e-9)

        b_pc = bass_pc_at(0.5 * (t + t1))
        best_sc = -1.0
        best_chord = (2, 5, 9)  # Dm fallback
        roots = [b_pc] if b_pc is not None else list(range(12))
        # Also allow first-inversion / relative root if chroma strongly disagrees
        if b_pc is not None:
            roots = [b_pc, (b_pc + 9) % 12, (b_pc + 8) % 12, (b_pc + 5) % 12]
        for r_idx, root in enumerate(roots):
            bonus = 0.22 if r_idx == 0 else 0.0
            for tpl in templates:
                pcs = [(root + iv) % 12 for iv in tpl]
                sc = sum(vec[p] for p in pcs) / 3.0 + bonus
                if tpl == (0, 3, 7):
                    sc += 0.04  # gentle preference for dark minor voicing
                if sc > best_sc:
                    best_sc = sc
                    best_chord = tuple(pcs)
        # Merge consecutive identical chords into lush sustained pads!
        if chord_spans and chord_spans[-1][2] == best_chord:
            chord_spans[-1] = (chord_spans[-1][0], t1, best_chord)
        else:
            chord_spans.append((t, t1, best_chord))
        t = t1
    return chord_spans


def extract_ceremonial_drums(drums_wav, t_start, t_end, bass_notes, time_shift):
    """
    Extract dramatic ceremonial boss percussion (In-Key Timpani + Deep War Toms/Kick + Snare/Crash)
    locked directly to Zero's real drums.wav accents!
    """
    y, sr = sf.read(drums_wav, dtype='float32')
    if y.ndim > 1:
        y = np.mean(y, axis=1)
    s0 = int(t_start * sr)
    s1 = min(len(y), int(t_end * sr))
    seg = y[s0:s1]

    def band_peaks(lo, hi, min_sep, pct, rel):
        sos = butter(4, [lo / (sr * 0.5), min(0.98, hi / (sr * 0.5))], btype='band', output='sos')
        yb = sosfiltfilt(sos, seg)
        hop = int(sr * 0.008)
        env = librosa.onset.onset_strength(y=yb, sr=sr, hop_length=hop)
        fps = sr / hop
        if np.max(env) < 1e-6:
            return []
        thr = max(float(np.percentile(env, pct)), float(np.max(env)) * rel)
        pks, _ = find_peaks(env, height=thr, distance=max(1, int(min_sep * fps)), prominence=thr * 0.35)
        mx = float(np.max(env)) + 1e-9
        return [(p / fps, float(env[p]) / mx) for p in pks]

    low_hits = band_peaks(35, 145, 0.18, 80, 0.22)
    mid_hits = band_peaks(200, 1600, 0.16, 84, 0.28)
    hi_hits = band_peaks(5000, 13000, 0.45, 92, 0.45)

    def timpani_note_at(t_rel):
        for st, dur, k, v in bass_notes:
            if st - 0.1 <= t_rel <= st + dur + 0.1:
                tk = k
                while tk < 38: tk += 12
                while tk > 50: tk -= 12
                return tk
        return 38  # D2 fallback

    timpani_notes = []
    kit_notes = []
    for t_rel, amp in low_hits:
        v = int(round(82 + 40 * (amp ** 0.65)))
        tk = timpani_note_at(t_rel)
        timpani_notes.append((time_shift + t_rel, 0.42, tk, min(124, v)))
        # Deep war kick + floor tom layer on heavy impacts
        kit_notes.append((time_shift + t_rel, 0.20, 35, min(115, int(v * 0.90))))
        if amp > 0.55:
            kit_notes.append((time_shift + t_rel, 0.24, 41, min(110, int(v * 0.85))))

    for t_rel, amp in mid_hits:
        v = int(round(74 + 42 * (amp ** 0.7)))
        kit_notes.append((time_shift + t_rel, 0.18, 38, min(114, v)))  # Ceremonial Snare

    for t_rel, amp in hi_hits:
        v = int(round(80 + 38 * (amp ** 0.7)))
        kit_notes.append((time_shift + t_rel, 0.55, 49, min(116, v)))  # Dramatic Crash Cymbal!

    return timpani_notes, kit_notes


def build_zero_studio():
    # --- 1. Intro Chimes (0:00..14.6s of original MP3) ---
    intro_dur = 14.6
    chimes = extract_intro_chimes(os.path.join(INTRO_DIR, 'other.wav'), max_sec=intro_dur)
    print(f"Extracted {len(chimes)} clean intro cathedral chimes")

    # --- 2. Climax Movement V (t_rel 2.1s..66.1s inside stems_zero_climax = 5:01.1..6:05.1 in MP3!) ---
    # 64.0s = ~136 beats at 127.6 BPM -> check exact phrase boundary:
    # t=2.1s (5:01.1: drums enter) .. t=66.1s (6:05.1: right before final repeat, clean bar turnaround!)
    c_start = 2.1
    c_end = 66.1
    loop_dur = c_end - c_start  # 64.0s
    beat_dur = 0.4702

    print("Tracking Zero's exact vocal melody via pYIN on isolated vocals.wav...")
    voc_notes = extract_clean_monophonic_notes(
        os.path.join(CLIMAX_DIR, 'vocals.wav'), c_start, c_end,
        fmin=175.0, fmax=880.0, hop=256, min_dur=0.20, rms_floor=0.022, med_win=13, vel_range=(78, 122)
    )
    print(f"  Clean vocal melody notes: {len(voc_notes)}")

    print("Tracking Zero's deep bassline via pYIN on isolated bass.wav...")
    bass_notes = extract_clean_monophonic_notes(
        os.path.join(CLIMAX_DIR, 'bass.wav'), c_start, c_end,
        fmin=36.0, fmax=190.0, hop=512, min_dur=0.20, rms_floor=0.004, med_win=11, vel_range=(84, 120)
    )
    print(f"  Clean bass notes: {len(bass_notes)}")

    print("Extracting consonant gothic chord progression...")
    chords = build_clean_chords_from_stems(
        os.path.join(CLIMAX_DIR, 'other.wav'),
        os.path.join(CLIMAX_DIR, 'guitar.wav'),
        bass_notes, c_start, c_end, beat_dur=beat_dur
    )
    print(f"  Chord changes across 64s climax: {len(chords)}")

    # Extract guitar/plucked onset times to drive rhythmic Concert Harp & Giratina Pizzicato on TRUE chord tones!
    yg, sr_g = librosa.load(os.path.join(CLIMAX_DIR, 'guitar.wav'), sr=22050, mono=True)
    yg_seg = yg[int(c_start * sr_g):int(c_end * sr_g)]
    g_onsets = librosa.onset.onset_detect(y=yg_seg, sr=sr_g, units='time', delta=0.08, wait=5)
    print(f"  Rhythmic guitar/harp accents: {len(g_onsets)}")

    print("Extracting ceremonial war percussion (In-Key Timpani + War Toms + Crash)...")
    timpani_notes, kit_notes = extract_ceremonial_drums(
        os.path.join(CLIMAX_DIR, 'drums.wav'), c_start, c_end, bass_notes, time_shift=intro_dur
    )

    # --- 3. Assemble Musical Platinum Orchestration ---
    musicbox_notes = []
    celesta_notes = []
    tubular_notes = []
    choir_notes = []
    violin_notes = []
    flute_notes = []
    strings_notes = []
    organ_notes = []
    horn_notes = []
    harp_notes = []
    pizz_notes = []

    # A. Intro Cathedral Chimes (0..14.6s) + faint ominous organ drone swelling at 10..14.6s!
    for (t, dur, k, v) in chimes:
        # Music box & Celesta play the delicate chime motif
        k_mb = k
        while k_mb < 67: k_mb += 12
        while k_mb > 88: k_mb -= 12
        musicbox_notes.append((t, dur * 1.1, k_mb, int(v * 0.92)))
        celesta_notes.append((t + 0.012, dur * 1.25, k_mb - 12 if k_mb >= 79 else k_mb, int(v * 0.68)))
        # Deep cathedral tubular bell tolls on louder chime hits
        if v >= 94:
            k_tb = k
            while k_tb < 55: k_tb += 12
            while k_tb > 72: k_tb -= 12
            tubular_notes.append((t, 1.8, k_tb, int(v * 0.85)))
    # Distant ominous D minor organ swell right before the boss drops at 14.6s!
    organ_notes.append((10.5, 4.1, 38, 72))  # D2
    organ_notes.append((10.5, 4.1, 45, 64))  # A2
    timpani_notes.append((13.65, 0.30, 38, 74))
    timpani_notes.append((14.12, 0.30, 38, 92))
    timpani_notes.append((14.36, 0.25, 45, 108))

    # B. Climax Vocal Melody -> Smooth Legato Operatic Contrast between Part 1 (0..33.5s) & Part 2 Climax (33.5..64s)!
    for (t_rel, dur, k, v) in voc_notes:
        t_abs = intro_dur + t_rel
        kv = k
        while kv < 55: kv += 12
        while kv > 81: kv -= 12
        leg = dur + 0.05  # silky legato overlap
        if t_rel < 33.5:
            # Part 1: Tragic Solo Violin + Ethereal Choir
            violin_notes.append((t_abs, leg, kv, int(v * 0.96)))
            choir_notes.append((t_abs, leg + 0.06, kv, int(v * 0.88)))
        else:
            # Part 2 ("Kuroi hana, ano koe ga..." — FULL BRANCH D CLIMAX!):
            choir_notes.append((t_abs, leg + 0.08, kv, min(124, int(v * 1.08))))
            violin_notes.append((t_abs, leg + 0.03, kv, min(120, int(v * 0.98))))
            if t_rel >= 48.0:
                flute_notes.append((t_abs, leg, kv + (12 if kv <= 67 else 0), min(100, int(v * 0.72))))

    # C. Deep Gothic Bass -> ALWAYS anchored by Pipe Organ + Bass Strings/French Horn across all 64s!
    # Use chord roots so the Pipe Organ & French Horn foundation never drops out!
    for idx, (t0, t1, pcs) in enumerate(chords):
        dur_c = max(0.45, t1 - t0)
        t_abs = intro_dur + t0
        root_pc = pcs[0] % 12
        kb = 36 + ((root_pc - 0) % 12)  # C2..B2 (36..47)
        if kb > 45:
            kb -= 12
        organ_notes.append((t_abs, dur_c * 1.03, kb, 98 if t0 < 33.5 else 114))
        organ_notes.append((t_abs, dur_c * 1.03, kb + 12, 74 if t0 < 33.5 else 88))
        if t0 >= 33.5:
            # Noble Tragic French Horn enters in Part 2!
            horn_notes.append((t_abs, dur_c * 1.02, kb + 12, 98 if t0 < 48.0 else 112))
            horn_notes.append((t_abs, dur_c * 1.02, kb + 19, 76 if t0 < 48.0 else 90))

    # D. Lush Dark Sinnoh Strings Chords + Cathedral Bell Tolls on Major Chord Downbeats
    for idx, (t0, t1, pcs) in enumerate(chords):
        dur = max(0.40, t1 - t0)
        t_abs = intro_dur + t0
        # Voice triad warmly around C4 (MIDI 53..69)
        base_oct = 54
        voiced = []
        for pc in pcs:
            n = base_oct + ((pc - base_oct) % 12)
            voiced.append(n)
        voiced.sort()
        vel_s = 82 if t0 < 33.5 else 98
        for n in voiced:
            strings_notes.append((t_abs, dur * 1.04, n, vel_s))
        # Ominous Cathedral Tubular Bell toll every ~4 seconds (or at major dramatic shifts)!
        if idx % 3 == 0 or (33.0 <= t0 <= 35.0):
            tubular_notes.append((t_abs, 2.2, 60 + (pcs[0] % 12), 92 if t0 < 33.5 else 108))
            musicbox_notes.append((t_abs, 0.9, 72 + (pcs[0] % 12), 76 if t0 < 33.5 else 90))

    # E. Rhythmic Concert Harp & Giratina Pizzicato driven by real guitar.wav accents on TRUE chord tones!
    c_ptr = 0
    for step_i, t_on in enumerate(g_onsets):
        while c_ptr + 1 < len(chords) and chords[c_ptr + 1][0] <= t_on:
            c_ptr += 1
        pcs = chords[c_ptr][2]
        pc = pcs[step_i % len(pcs)]
        k_arp = 57 + ((pc - 57) % 12)
        t_abs = intro_dur + float(t_on)
        harp_notes.append((t_abs, 0.36, k_arp + (12 if step_i % 4 == 2 else 0), 82))
        if t_on < 34.0 or (step_i % 2 == 0):
            pizz_notes.append((t_abs, 0.24, k_arp - 12 if k_arp >= 64 else k_arp, 86))

    # --- 4. Render with PlatinumStudioSynth (Cathedral Reverb + Soft Echo!) ---
    total_sec = intro_dur + loop_dur
    synth = pss.PlatinumStudioSynth(sr=32768)

    tracks = [
        # Crystal Music Box (FIELD 10) - haunting Intoner chime
        {'bank': 701, 'prog': 10, 'gain': 0.92, 'pan': -0.22, 'vib_cents': 0.0,
         'atk_sec': 0.004, 'rel_sec': 0.65, 'lpf_hz': 7800, 'hpf_hz': 320, 'reverb_send': 1.55, 'notes': musicbox_notes},
        # Shimmering Celesta / Vibraphone (FIELD 11)
        {'bank': 701, 'prog': 11, 'gain': 0.72, 'pan': 0.24, 'vib_cents': 0.0,
         'atk_sec': 0.006, 'rel_sec': 0.75, 'lpf_hz': 6800, 'hpf_hz': 260, 'reverb_send': 1.50, 'notes': celesta_notes},
        # Deep Cathedral Tubular Bells (BATTLE 14 - Giratina bell!)
        {'bank': 702, 'prog': 14, 'gain': 0.96, 'pan': 0.14, 'vib_cents': 0.0,
         'atk_sec': 0.005, 'rel_sec': 1.15, 'lpf_hz': 6400, 'hpf_hz': 180, 'reverb_send': 1.60, 'notes': tubular_notes},
        # Ethereal Intoner Choir (BATTLE 53) - soaring vocal soul!
        {'bank': 702, 'prog': 53, 'gain': 1.12, 'pan': 0.0, 'vib_cents': 14.0, 'vib_hz': 5.2, 'vib_delay': 0.16,
         'atk_sec': 0.055, 'rel_sec': 0.42, 'lpf_hz': 5600, 'hpf_hz': 220, 'reverb_send': 1.55, 'notes': choir_notes},
        # Expressive Tragic Solo Violin (BATTLE 40)
        {'bank': 702, 'prog': 40, 'gain': 0.94, 'pan': -0.16, 'vib_cents': 16.0, 'vib_hz': 5.5, 'vib_delay': 0.14,
         'atk_sec': 0.032, 'rel_sec': 0.30, 'lpf_hz': 6200, 'hpf_hz': 240, 'reverb_send': 1.40, 'notes': violin_notes},
        # Soaring Climax Flute shimmer (BATTLE 73)
        {'bank': 702, 'prog': 73, 'gain': 0.72, 'pan': 0.18, 'vib_cents': 14.0, 'vib_hz': 5.4, 'vib_delay': 0.14,
         'atk_sec': 0.025, 'rel_sec': 0.28, 'lpf_hz': 6600, 'hpf_hz': 320, 'reverb_send': 1.45, 'notes': flute_notes},
        # Dark Lush Sinnoh Strings (DUNGEON 48)
        {'bank': 703, 'prog': 48, 'gain': 0.86, 'pan': -0.32, 'vib_cents': 6.0, 'vib_hz': 4.6, 'vib_delay': 0.22,
         'atk_sec': 0.085, 'rel_sec': 0.55, 'lpf_hz': 4800, 'hpf_hz': 140, 'reverb_send': 1.45, 'notes': strings_notes},
        # Concert Harp rhythmic arps (FIELD 46)
        {'bank': 701, 'prog': 46, 'gain': 0.78, 'pan': 0.34, 'vib_cents': 0.0,
         'atk_sec': 0.005, 'rel_sec': 0.42, 'lpf_hz': 6500, 'hpf_hz': 220, 'reverb_send': 1.25, 'notes': harp_notes},
        # Giratina Pizzicato tension (BATTLE 45)
        {'bank': 702, 'prog': 45, 'gain': 0.74, 'pan': -0.36, 'vib_cents': 0.0,
         'atk_sec': 0.004, 'rel_sec': 0.22, 'lpf_hz': 5200, 'hpf_hz': 160, 'reverb_send': 0.85, 'notes': pizz_notes},
        # Deep Gothic Pipe Organ Bass (DUNGEON 19)
        {'bank': 703, 'prog': 19, 'gain': 1.08, 'pan': 0.0, 'vib_cents': 0.0,
         'atk_sec': 0.035, 'rel_sec': 0.35, 'lpf_hz': 1800, 'hpf_hz': 35, 'reverb_send': 0.45, 'notes': organ_notes},
        # Noble Tragic French Horn (BATTLE 60)
        {'bank': 702, 'prog': 60, 'gain': 0.88, 'pan': 0.26, 'vib_cents': 8.0, 'vib_hz': 5.0, 'vib_delay': 0.20,
         'atk_sec': 0.045, 'rel_sec': 0.32, 'lpf_hz': 4200, 'hpf_hz': 120, 'reverb_send': 1.15, 'notes': horn_notes},
        # In-Key Orchestral Timpani (BATTLE 47)
        {'bank': 702, 'prog': 47, 'gain': 1.12, 'pan': -0.08, 'vib_cents': 0.0,
         'atk_sec': 0.004, 'rel_sec': 0.45, 'lpf_hz': 2800, 'hpf_hz': 38, 'reverb_send': 0.65, 'notes': timpani_notes},
        # Ceremonial War Percussion (BATTLE 1)
        {'bank': 702, 'prog': 1, 'gain': 0.72, 'pan': 0.05, 'vib_cents': 0.0,
         'lpf_hz': 7600, 'hpf_hz': 35, 'reverb_send': 0.55, 'notes': kit_notes},
    ]

    print(f"Rendering Zero's The Final Song ({total_sec:.1f}s, Cathedral Reverb + Soft Echo)...")
    ml, mr = synth.render_tracks(
        tracks, total_sec=total_sec,
        reverb_wet=0.34, reverb_decay=0.82,
        echo_delay_sec=beat_dur * 0.75, echo_wet=0.14,
        target_rms=0.18
    )

    # Seamless reverb-tail wrap at loop point (intro_dur -> total_sec)!
    sr = 32768
    i_ls = int(round(intro_dur * sr))
    i_le = int(round(total_sec * sr))
    loop_l = ml[:i_le].copy()
    loop_r = mr[:i_le].copy()
    tail_l, tail_r = ml[i_le:], mr[i_le:]
    tl = min(len(tail_l), len(loop_l) - i_ls)
    loop_l[i_ls:i_ls + tl] += tail_l[:tl]
    loop_r[i_ls:i_ls + tl] += tail_r[:tl]

    out_dir = r'K:\Platinum Vita\assets\custom\music\studio_previews'
    os.makedirs(out_dir, exist_ok=True)
    # Full preview with 10s of loop wrap appended so Sophie hears the seamless loop too
    prev_l = np.concatenate([loop_l, loop_l[i_ls:i_ls + int(10 * sr)]])
    prev_r = np.concatenate([loop_r, loop_r[i_ls:i_ls + int(10 * sr)]])
    out_wav = os.path.join(out_dir, 'Zero_The_Final_Song_Sinnoh_Studio.wav')
    sf.write(out_wav, np.stack([prev_l, prev_r], axis=1), sr, subtype='PCM_16')
    print(f"Saved full preview: {out_wav} ({len(prev_l)/sr:.1f}s)")

    # 42s audition highlight: Chimes Intro -> Drop (0..26s) + Iconic "Kuroi Hana" Climax (48..66s)
    gap = np.zeros(int(0.25 * sr), dtype=np.float32)
    hl_l = np.concatenate([prev_l[:int(26 * sr)], gap, prev_l[int(49 * sr):int(69 * sr)]])
    hl_r = np.concatenate([prev_r[:int(26 * sr)], gap, prev_r[int(49 * sr):int(69 * sr)]])
    hl_wav = r'C:\Users\Sophie\.gemini\antigravity\brain\e0076fe5-d0ee-437b-9b22-05a99382bd6a\scratch\zero_sinnoh_studio_hl.wav'
    sf.write(hl_wav, np.stack([hl_l, hl_r], axis=1), sr, subtype='PCM_16')
    print(f"Saved highlight: {hl_wav}")


if __name__ == '__main__':
    build_zero_studio()
