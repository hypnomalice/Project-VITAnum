#!/usr/bin/env python3
"""
Project VITAnum — Sinnoh-Flair Custom BGM Suite
Uses 100% REAL ear-verified Pokémon Platinum pl_sound_data.sdat SWAV samples:
  - BANK 701 (BANK_BGM_FIELD): Twinleaf / Lake Verity / Eterna / Snowpoint calm acoustic palette
  - BANK 702 (BANK_BGM_BATTLE): Champion Cynthia / Giratina / Frontier Brain battle orchestra + drum kit
  - BANK 703 (BANK_BGM_DUNGEON): Spear Pillar / Mt. Coronet / Distortion World quiet orchestral + choir

Renders:
  1. replicant_village.ogg — Song of the Ancients (Devola) [CALM, serene Sinnoh village revision]
  2. ruined_city.ogg       — Kuroi Uta (Drakengard 3)      [Depressing, calm, smooth hushed orchestral]
  3. battle_zero.ogg       — Growing Wings (Drakengard)    [Intense Sinnoh Champion endgame boss battle]
"""
import math
import os
import sys
import wave
import mido
import numpy as np
from scipy.signal import butter, sosfilt
import soundfile as sf

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from platinum_sdat_audio import SDAT
from sinnoh_bgm_arranger import (
    SR,
    load_onlinesequencer_proto,
    synth_swav_note,
    apply_sinnoh_hall_reverb,
    inject_ogg_loop_tags,
)

SDAT_PATH = r"K:\Platinum Vita\local-data\platinum\assets\data\sound\pl_sound_data.sdat"
BGM_DIR = r"K:\Platinum Vita\assets\custom\bgm"
SCRATCH_DIR = r"C:\Users\Sophie\.gemini\antigravity\brain\e0076fe5-d0ee-437b-9b22-05a99382bd6a\scratch"


def load_midi_notes(path, tempo_scale=1.0):
    """Parse single/multi-track MIDI -> (orig_bpm, list of (t_sec, dur_s, beat, dur_b, pitch, vel_norm))."""
    mid = mido.MidiFile(path)
    tpb = mid.ticks_per_beat
    tempo = 500000
    orig_bpm = 120.0
    got_bpm = False
    t_sec = 0.0
    t_tick = 0
    active = {}
    notes = []

    merged = mido.merge_tracks(mid.tracks)
    for msg in merged:
        if msg.time:
            t_sec += mido.tick2second(msg.time, tpb, tempo) / tempo_scale
            t_tick += msg.time
        if msg.type == "set_tempo":
            tempo = msg.tempo
            if not got_bpm:
                orig_bpm = 60e6 / tempo
                got_bpm = True
        elif msg.type == "note_on" and msg.velocity > 0:
            key = (getattr(msg, "channel", 0), msg.note)
            if key in active:
                s0, b0, vel = active.pop(key)
                notes.append((s0, max(0.05, t_sec - s0), b0, max(0.08, t_tick / tpb - b0), msg.note, vel / 127.0))
            active[key] = (t_sec, t_tick / tpb, msg.velocity)
        elif msg.type == "note_off" or (msg.type == "note_on" and msg.velocity == 0):
            key = (getattr(msg, "channel", 0), msg.note)
            if key in active:
                s0, b0, vel = active.pop(key)
                notes.append((s0, max(0.05, t_sec - s0), b0, max(0.08, t_tick / tpb - b0), msg.note, vel / 127.0))

    for (ch, pitch), (s0, b0, vel) in active.items():
        notes.append((s0, 0.5, b0, 0.5, pitch, vel / 127.0))
    notes.sort(key=lambda x: (x[0], x[4]))
    return orig_bpm, notes


def mix_add(mix, bank, t_sec, prog, key, dur_s, vel, pan=0.0, gain=1.0, **kw):
    s0 = int(t_sec * SR)
    total = len(mix)
    if s0 < 0 or s0 >= total:
        return
    res = synth_swav_note(bank, prog, key, dur_s, vel, pan=pan, gain=gain, **kw)
    if res is None:
        return
    L, R = res
    end = min(total, s0 + len(L))
    cnt = end - s0
    if cnt > 0:
        mix[s0:end, 0] += L[:cnt]
        mix[s0:end, 1] += R[:cnt]


def finalize_and_export(mix, loop_start_smp, loop_end_smp, out_ogg, out_preview_wav,
                        lp_hz=9000.0, hp_hz=32.0, wet=0.32, saturate=0.0,
                        target_peak=0.82, preview_slices=None):
    if wet > 0.0:
        mix = apply_sinnoh_hall_reverb(mix, wet=wet)

    sos_hp = butter(2, hp_hz / (SR * 0.5), btype="high", output="sos")
    sos_lp = butter(2, lp_hz / (SR * 0.5), btype="low", output="sos")
    for ch in range(2):
        mix[:, ch] = sosfilt(sos_lp, sosfilt(sos_hp, mix[:, ch])).astype(np.float32)

    # Seamless reverb tail wrap into loop_start
    if loop_end_smp < len(mix):
        tail_len = min(int(1.6 * SR), len(mix) - loop_end_smp, loop_end_smp - loop_start_smp)
        if tail_len > 0:
            fade = np.linspace(1.0, 0.0, tail_len, dtype=np.float32)[:, None]
            mix[loop_start_smp : loop_start_smp + tail_len] += mix[loop_end_smp : loop_end_smp + tail_len] * fade
        mix = mix[:loop_end_smp]

    peak = float(np.max(np.abs(mix)))
    if peak > 1e-6:
        mix = mix * (target_peak / peak)
    if saturate > 0.0:
        mix = np.tanh(mix * (1.0 + saturate)) / math.tanh(1.0 + saturate)
        mix *= target_peak / max(1e-6, float(np.max(np.abs(mix))))
    mix = np.clip(mix, -0.97, 0.97)

    os.makedirs(os.path.dirname(out_ogg), exist_ok=True)
    with sf.SoundFile(out_ogg, "w", samplerate=SR, channels=2, format="OGG", subtype="VORBIS") as f:
        for i in range(0, len(mix), 65536):
            f.write(mix[i : i + 65536])
    inject_ogg_loop_tags(out_ogg, loop_start_smp, loop_end_smp - loop_start_smp)
    print(f"Wrote OGG: {out_ogg} ({os.path.getsize(out_ogg)} B, dur={len(mix)/SR:.1f}s, loop={loop_start_smp}..{loop_end_smp})", flush=True)

    if out_preview_wav:
        os.makedirs(os.path.dirname(out_preview_wav), exist_ok=True)
        if preview_slices:
            parts = []
            for s_a, s_b in preview_slices:
                ia, ib = int(s_a * SR), min(len(mix), int(s_b * SR))
                if ib > ia + SR:
                    parts.append(mix[ia:ib].copy())
            if len(parts) == 1:
                prev = parts[0]
            else:
                xf = int(1.4 * SR)
                prev = parts[0]
                for nxt in parts[1:]:
                    w_out = np.linspace(1.0, 0.0, xf, dtype=np.float32)[:, None]
                    w_in = 1.0 - w_out
                    prev = np.concatenate([prev[:-xf], prev[-xf:] * w_out + nxt[:xf] * w_in, nxt[xf:]], axis=0)
            fo = min(int(1.6 * SR), len(prev) // 4)
            prev[-fo:] *= np.linspace(1.0, 0.0, fo, dtype=np.float32)[:, None]
        else:
            prev = mix
        pcm16 = (prev * 32767.0).astype("<i2")
        with wave.open(out_preview_wav, "wb") as wf:
            wf.setnchannels(2)
            wf.setsampwidth(2)
            wf.setframerate(SR)
            wf.writeframes(pcm16.tobytes())
        print(f"Wrote WAV: {out_preview_wav} ({len(prev)/SR:.1f}s)", flush=True)


# ==============================================================================
# 1. SONG OF THE ANCIENTS (DEVOLA) — CALM, SERENE SINNOH VILLAGE EDITION
# ==============================================================================
def render_song_of_the_ancients_calm(sdat):
    proto_path = os.path.join(SCRATCH_DIR, "os_3397196.proto.bin")
    _, all_notes = load_onlinesequencer_proto(proto_path)

    # Relaxed, peaceful Sinnoh night-village tempo (73 BPM)
    eff_bpm = 73.0
    step_sec = 60.0 / (eff_bpm * 4.0)
    LOOP_START_STEP = 24.0
    LOOP_END_STEP = 792.0

    notes = [n for n in all_notes if n[0] < LOOP_END_STEP]
    clusters = []
    for n in notes:
        if clusters and abs(n[0] - clusters[-1][0][0]) <= 0.18:
            clusters[-1].append(n)
        else:
            clusters.append([n])

    bank701 = sdat.load_bank(701)
    total_sec = (LOOP_END_STEP + 10.0) * step_sec
    mix = np.zeros((int(total_sec * SR), 2), dtype=np.float32)

    bar_pitches = {}
    for cl in clusters:
        t_step = cl[0][0]
        bar_idx = int(t_step // 6.0)
        bar_pitches.setdefault(bar_idx, []).extend([x[2] for x in cl])

        is_intro = t_step < 24.0
        is_v1 = 24.0 <= t_step < 216.0
        is_v2 = 216.0 <= t_step < 408.0
        is_c1 = 408.0 <= t_step < 600.0

        cl_sorted = sorted(cl, key=lambda x: x[2])
        lowest = cl_sorted[0]
        highest = cl_sorted[-1]

        for n in cl_sorted:
            st, dur, pitch, vel = n
            dur_s = max(0.22, dur * step_sec)
            nt_sec = st * step_sec
            # Softened expressive dynamics (never harsh)
            soft_vel = 0.55 + 0.35 * min(1.0, vel)

            is_lead = (not is_intro) and (n is highest) and (vel >= 0.84) and (pitch >= 60)
            is_bass = (n is lowest) and (pitch <= 55 or dur >= 8.0) and (not is_lead)

            if is_lead:
                # ONE pure calm lead voice per section — airy Sinnoh space!
                if is_v1:
                    # Tender solo Sinnoh Grand Piano (Twinleaf / Lake Verity)
                    mix_add(mix, bank701, nt_sec, 2, pitch, min(dur_s * 1.55, 2.2), soft_vel,
                            pan=-0.04, gain=0.46, atk_s=0.012, rel_s=0.50, sus_level=0.22)
                elif is_v2:
                    # Warm, intimate Sinnoh Acoustic Nylon Guitar (prog 24) — Devola's folk guitar, serene & airy
                    mix_add(mix, bank701, nt_sec, 24, pitch, min(max(dur_s * 1.45, 0.75), 2.0), soft_vel,
                            pan=0.05, gain=0.42, atk_s=0.008, rel_s=0.48, sus_level=0.18)
                elif is_c1:
                    # Soft lyrical Sinnoh Concert Flute (prog 73) floating peacefully
                    mix_add(mix, bank701, nt_sec, 73, pitch, dur_s * 1.08, soft_vel,
                            pan=-0.04, gain=0.36, atk_s=0.042, rel_s=0.38, sus_level=0.82,
                            vibrato_hz=4.6, vibrato_cents=7.0, vib_delay=0.28)
                else:
                    # Chorus 2: Peaceful Sinnoh Piano + delicate Celesta moonbeam
                    mix_add(mix, bank701, nt_sec, 2, pitch, min(dur_s * 1.55, 2.2), soft_vel,
                            pan=0.04, gain=0.42, atk_s=0.012, rel_s=0.52, sus_level=0.22)
                    if pitch >= 72:
                        mix_add(mix, bank701, nt_sec, 4, pitch, 1.0, soft_vel,
                                pan=0.28, gain=0.14, atk_s=0.006, rel_s=0.55, sus_level=0.02)

            elif is_bass:
                # Warm, round Acoustic Upright Bass (prog 32) — mellow, zero punch
                bass_p = pitch - 12 if pitch >= 52 else pitch
                mix_add(mix, bank701, nt_sec, 32, bass_p, max(dur_s, 0.85), soft_vel,
                        pan=0.0, gain=0.28, atk_s=0.028, rel_s=0.42, sus_level=0.55)

            else:
                # Whisper-light rippling Harp + soft Rhodes cushion (no busy guitar/percussion!)
                mix_add(mix, bank701, nt_sec, 46, pitch, min(max(dur_s * 1.5, 0.65), 1.6), soft_vel,
                        pan=-0.26, gain=0.24 if is_intro else 0.19, atk_s=0.008, rel_s=0.48, sus_level=0.05)
                if is_intro or (st % 2.0 < 0.25):
                    mix_add(mix, bank701, nt_sec, 5, pitch, min(max(dur_s * 1.35, 0.55), 1.4), soft_vel,
                            pan=0.24, gain=0.16 if is_intro else 0.11, atk_s=0.014, rel_s=0.45, sus_level=0.08)
                if is_intro and pitch >= 67:
                    mix_add(mix, bank701, nt_sec, 4, pitch, 0.85, soft_vel,
                            pan=0.36, gain=0.11, atk_s=0.005, rel_s=0.48, sus_level=0.02)

    # Whisper-soft, slow-breathing Sinnoh Warm Strings pad (starts gently in V2, stays hush!)
    DIATONIC_CHORDS = {
        0: (48, 55, 63),
        2: (50, 57, 62),
        3: (51, 55, 58),
        5: (53, 57, 60),
        7: (55, 58, 62),
        8: (56, 60, 63),
        9: (53, 57, 60),
        10: (50, 58, 62),
    }
    for bar_idx in sorted(bar_pitches.keys()):
        if bar_idx < 36:  # Intro + Verse 1 stay pure intimate Harp/Piano/Bass!
            continue
        t_step = bar_idx * 6.0
        t_sec = t_step * step_sec
        ps = bar_pitches[bar_idx]
        if not ps:
            continue
        triad = DIATONIC_CHORDS.get(min(ps) % 12, (55, 58, 62))
        pad_gain = 0.055 if t_step < 408 else 0.085
        bar_dur = 6.0 * step_sec
        for voicing in triad:
            mix_add(mix, bank701, t_sec, 48, voicing, bar_dur * 0.98, 0.72,
                    pan=-0.42, gain=pad_gain * 0.55, atk_s=0.65, rel_s=0.80, sus_level=0.82, detune_cents=-2.0)
            mix_add(mix, bank701, t_sec, 48, voicing, bar_dur * 0.98, 0.72,
                    pan=0.42, gain=pad_gain * 0.55, atk_s=0.65, rel_s=0.80, sus_level=0.82, detune_cents=+2.0)

    ls = int(LOOP_START_STEP * step_sec * SR)
    le = int(LOOP_END_STEP * step_sec * SR)
    finalize_and_export(
        mix, ls, le,
        out_ogg=os.path.join(BGM_DIR, "replicant_village.ogg"),
        out_preview_wav=os.path.join(SCRATCH_DIR, "preview_song_of_the_ancients_calm.wav"),
        lp_hz=8200.0, hp_hz=35.0, wet=0.35, saturate=0.0, target_peak=0.78,
        preview_slices=[(0.0, 28.0), (45.0, 68.0), (84.0, 108.0)],
    )


# ==============================================================================
# 2. KUROI UTA (DRAKENGARD 3) — DEPRESSING, CALM, SMOOTH ORCHESTRAL IN SILENCE
# ==============================================================================
def render_kuroi_uta_ruined_city(sdat):
    midi_path = r"C:\Users\Sophie\.gemini\antigravity\brain\e0076fe5-d0ee-437b-9b22-05a99382bd6a\.user_uploaded\media_1797216559537_8e82869a.mid"
    # Slow, melancholic contemplative breath (~70 BPM from 75 BPM)
    orig_bpm, notes = load_midi_notes(midi_path, tempo_scale=70.0 / 75.0)

    bank703 = sdat.load_bank(703)  # BANK_BGM_DUNGEON (Spear Pillar, Mt. Coronet, Distortion World!)
    # Shift start so there's 0.4s of quiet breath before first note
    t_offset = notes[0][0] - 0.40
    shifted = [(t - t_offset, d, b, db, p, v) for (t, d, b, db, p, v) in notes]

    # Group simultaneous notes (within 0.08s) to cleanly separate melody / harmony / deep bass
    clusters = []
    for n in shifted:
        if clusters and abs(n[0] - clusters[-1][0][0]) <= 0.08:
            clusters[-1].append(n)
        else:
            clusters.append([n])

    end_t = max(n[0] + n[1] for n in shifted)
    # Loop cleanly from opening breath (0.0s) to resonant final decay (end_t + 2.8s)
    loop_start_s = 0.0
    loop_end_s = end_t + 2.8
    mix = np.zeros((int((loop_end_s + 3.0) * SR), 2), dtype=np.float32)

    # Track sustained harmony notes per 4-beat bar for smooth hushed orchestral strings & choir
    bar_notes = {}
    for cl in clusters:
        t0 = cl[0][0]
        beat = cl[0][2]
        bar = int(beat // 4.0)
        bar_notes.setdefault(bar, []).extend(cl)

        cl_sorted = sorted(cl, key=lambda x: x[4])  # low -> high
        highest = cl_sorted[-1]
        lowest = cl_sorted[0]

        # Section arc (depressing -> hushed mourning -> quiet vast orchestral sorrow):
        # Sec A (beats 0..64):    Stark lonely piano + distant harp/celesta whispers in near-silence
        # Sec B (beats 64..128):  Mournful Solo Violin & hushed Smooth Strings emerge quietly
        # Sec C (beats 128..200): Deep tragic orchestral swell (still smooth, calm, never harsh!)
        is_a = beat < 64.0
        is_b = 64.0 <= beat < 128.0
        is_c = beat >= 128.0

        for n in cl_sorted:
            nt, dur_s, nb, dur_b, pitch, vel = n
            soft_v = 0.52 + 0.30 * vel

            is_melody = (n is highest) and (pitch >= 62) and (len(cl_sorted) == 1 or pitch - cl_sorted[-2][4] >= 3)
            is_deep_bass = (n is lowest) and (pitch <= 48)

            # 1. Core melancholic Sinnoh Grand Piano (soft hammer, long grieving tail)
            piano_gain = 0.42 if is_a else (0.36 if is_b else 0.33)
            mix_add(mix, bank703, nt, 2, pitch, min(max(dur_s * 1.45, 0.65), 3.4), soft_v,
                    pan=-0.06 if pitch >= 60 else -0.14, gain=piano_gain,
                    atk_s=0.016, rel_s=0.85, sus_level=0.22)

            # 2. Delicate Harp resonance on inner/arpeggio voices in Sec A & B
            if not is_deep_bass and not is_melody and pitch >= 50:
                mix_add(mix, bank703, nt, 46, pitch, min(max(dur_s * 1.5, 0.7), 2.2), soft_v,
                        pan=0.26, gain=0.14 if is_a else 0.11, atk_s=0.010, rel_s=0.65, sus_level=0.04)

            # 3. High crystalline music-box ghost echo on lonely high peaks
            if is_melody and pitch >= 74 and (is_a or is_c):
                mix_add(mix, bank703, nt + 0.015, 4, pitch, 1.4, soft_v,
                        pan=0.34, gain=0.09, atk_s=0.008, rel_s=0.75, sus_level=0.02)

            # 4. Weeping Solo Violin (prog 40) — enters gently on sustained melody notes in Sec B & C
            if is_melody and (is_b or is_c) and dur_b >= 0.75 and 62 <= pitch <= 86:
                vln_gain = 0.17 if is_b else 0.22
                mix_add(mix, bank703, nt, 40, pitch, max(dur_s * 1.08, 0.65), soft_v,
                        pan=0.08, gain=vln_gain, atk_s=0.14, rel_s=0.55, sus_level=0.82,
                        vibrato_hz=4.2, vibrato_cents=7.5, vib_delay=0.32)

            # 5. Deep orchestral cello/strings anchor on low bass notes
            if is_deep_bass:
                str_p = pitch + 12 if pitch < 40 else pitch
                mix_add(mix, bank703, nt, 48, str_p, max(dur_s * 1.2, 1.8), soft_v,
                        pan=-0.22, gain=0.15 if is_b else 0.20, atk_s=0.35, rel_s=0.95, sus_level=0.82)
                if is_c:
                    # Distant whisper of cathedral pipe organ pedal (prog 19) for vast ruined emptiness
                    mix_add(mix, bank703, nt, 19, str_p, max(dur_s * 1.15, 1.8), soft_v,
                            pan=0.0, gain=0.075, atk_s=0.45, rel_s=1.0, sus_level=0.80)

    # Smooth, hushed Orchestral Strings (prog 48) + Ghostly Sinnoh Choir (prog 53) floating in silence
    beat_sec = 60.0 / 70.0
    for bar in sorted(bar_notes.keys()):
        if bar < 8:  # First 8 bars stay stark, fragile, almost silent piano + harp!
            continue
        bn = bar_notes[bar]
        t_bar = bn[0][0]
        beat = bar * 4.0
        # Pick 2-3 most consonant held pitches from the bar (lowest root + middle 5th/3rd)
        pitches_sorted = sorted(set(x[4] for x in bn))
        if len(pitches_sorted) < 2:
            continue
        root = pitches_sorted[0]
        while root < 45:
            root += 12
        while root > 57:
            root -= 12
        # Find a consonant upper harmony tone (3rd, 4th, 5th, 6th, or octave above root)
        upper = None
        for p in pitches_sorted:
            iv = (p - root) % 12
            if iv in (3, 4, 7, 8, 9) and 52 <= p <= 70:
                upper = p
                break
        pad_pitches = [root, root + 7] if upper is None else [root, upper]

        is_c = beat >= 128.0
        str_g = 0.065 if beat < 64 else (0.10 if not is_c else 0.145)
        pad_dur = 4.0 * beat_sec * 0.96
        for vp in pad_pitches:
            mix_add(mix, bank703, t_bar, 48, vp, pad_dur, 0.72,
                    pan=-0.48, gain=str_g * 0.55, atk_s=0.75, rel_s=1.10, sus_level=0.85, detune_cents=-2.5)
            mix_add(mix, bank703, t_bar, 48, vp, pad_dur, 0.72,
                    pan=0.48, gain=str_g * 0.55, atk_s=0.75, rel_s=1.10, sus_level=0.85, detune_cents=+2.5)

        # Ethereal Spear Pillar / Distortion World Choir (prog 53) whisper on slow 2-bar phrases
        if bar >= 16 and bar % 2 == 0:
            choir_p = pad_pitches[-1]
            if choir_p < 57:
                choir_p += 12
            ch_g = 0.055 if not is_c else 0.095
            mix_add(mix, bank703, t_bar, 53, choir_p, pad_dur * 1.8, 0.68,
                    pan=0.0, gain=ch_g, atk_s=1.10, rel_s=1.35, sus_level=0.80)

        # Distant lonely Cathedral Bell (prog 14) once every 4 bars in Sec C
        if is_c and bar % 4 == 0:
            bell_p = root + 12
            mix_add(mix, bank703, t_bar, 14, bell_p, 2.5, 0.55,
                    pan=-0.36, gain=0.065, atk_s=0.015, rel_s=1.6, sus_level=0.10)

    finalize_and_export(
        mix, int(loop_start_s * SR), int(loop_end_s * SR),
        out_ogg=os.path.join(BGM_DIR, "ruined_city.ogg"),
        out_preview_wav=os.path.join(SCRATCH_DIR, "preview_kuroi_uta_sinnoh.wav"),
        lp_hz=7600.0, hp_hz=30.0, wet=0.44, saturate=0.0, target_peak=0.78,
        preview_slices=[(0.0, 26.0), (54.0, 82.0), (112.0, 144.0)],
    )


# ==============================================================================
# 3. GROWING WINGS (DRAKENGARD) — INTENSE ZERO ENDGAME BOSS THEME (SINNOH CHAMPION!)
# ==============================================================================
def render_growing_wings_zero_battle(sdat):
    midi_path = r"C:\Users\Sophie\.gemini\antigravity\brain\e0076fe5-d0ee-437b-9b22-05a99382bd6a\.user_uploaded\media_1797216606030_4a2b5549.mid"
    # Lift 119 BPM -> 128 BPM for sharp Sinnoh Champion / Giratina battle adrenaline!
    target_bpm = 128.0
    orig_bpm, all_notes = load_midi_notes(midi_path, tempo_scale=target_bpm / 119.0)
    beat_sec = 60.0 / target_bpm

    # Loop cleanly from beat 16 (Main Theme entry after 16-beat war-drum intro) to beat 400 (before quiet outro)
    LOOP_START_BEAT = 16.0
    LOOP_END_BEAT = 400.0
    notes = [n for n in all_notes if n[2] < LOOP_END_BEAT]

    bank702 = sdat.load_bank(702)  # BANK_BGM_BATTLE (Champion Cynthia, Frontier Brain, Giratina!)
    bank703 = sdat.load_bank(703)  # For Ethereal Choir (prog 53) tragic Drakengard drama!

    loop_start_s = LOOP_START_BEAT * beat_sec
    loop_end_s = LOOP_END_BEAT * beat_sec
    mix = np.zeros((int((loop_end_s + 3.0) * SR), 2), dtype=np.float32)

    clusters = []
    for n in notes:
        if clusters and abs(n[0] - clusters[-1][0][0]) <= 0.045:
            clusters[-1].append(n)
        else:
            clusters.append([n])

    bar_roots = {}
    for cl in clusters:
        t0 = cl[0][0]
        beat = cl[0][2]
        bar = int(beat // 4.0)

        is_intro = beat < 16.0
        is_verse1 = 16.0 <= beat < 112.0
        is_chorus1 = 112.0 <= beat < 240.0
        is_break = 240.0 <= beat < 288.0
        is_reprise = beat >= 288.0
        is_climax = is_chorus1 or (beat >= 336.0)

        cl_sorted = sorted(cl, key=lambda x: x[4])
        lowest = cl_sorted[0]
        highest = cl_sorted[-1]
        if lowest[4] <= 52:
            bar_roots.setdefault(bar, []).append(lowest[4])

        for n in cl_sorted:
            nt, dur_s, nb, dur_b, pitch, vel = n
            # Boost battle energy cleanly (MIDI avg vel ~55-68 -> punchy 0.72..0.96)
            bvel = min(1.0, 0.52 + vel * 0.75)

            is_bass = (n is lowest) and (pitch <= 50)
            is_lead = (not is_intro) and (n is highest) and (pitch >= 58) and (not is_bass)

            if is_intro:
                # Urgent low Sinnoh Champion intro: Overdriven Guitar + Picked Bass + Cynthia Piano + Timpani
                mix_add(mix, bank702, nt, 34, pitch, max(dur_s, 0.25), bvel,
                        pan=0.0, gain=0.38, atk_s=0.004, rel_s=0.14, sus_level=0.70)
                mix_add(mix, bank702, nt, 29, pitch + 12, max(dur_s, 0.22), bvel,
                        pan=-0.28, gain=0.26, atk_s=0.005, rel_s=0.14, sus_level=0.68)
                mix_add(mix, bank702, nt, 2, pitch + 12, max(dur_s, 0.30), bvel,
                        pan=0.22, gain=0.28, atk_s=0.002, rel_s=0.18, sus_level=0.25)

            elif is_break:
                # Haunting calm-before-the-storm Sinnoh tension drop (Cynthia Piano + Solo Violin + Choir)
                if is_lead:
                    mix_add(mix, bank702, nt, 2, pitch, min(max(dur_s * 1.35, 0.40), 1.8), bvel * 0.85,
                            pan=-0.05, gain=0.40, atk_s=0.005, rel_s=0.40, sus_level=0.22)
                    if dur_b >= 0.45:
                        mix_add(mix, bank702, nt, 40, pitch, dur_s * 1.05, bvel * 0.82,
                                pan=0.12, gain=0.24, atk_s=0.06, rel_s=0.30, sus_level=0.84,
                                vibrato_hz=5.0, vibrato_cents=10.0, vib_delay=0.20)
                elif is_bass:
                    mix_add(mix, bank702, nt, 38, pitch, max(dur_s, 0.55), bvel * 0.78,
                            pan=0.0, gain=0.30, atk_s=0.012, rel_s=0.26, sus_level=0.72)
                else:
                    mix_add(mix, bank702, nt, 2, pitch, min(max(dur_s * 1.25, 0.35), 1.4), bvel * 0.72,
                            pan=0.20, gain=0.24, atk_s=0.006, rel_s=0.32, sus_level=0.18)

            elif is_lead:
                # 1. Signature sharp Cynthia Grand Piano (prog 2) cutting through the mix!
                mix_add(mix, bank702, nt, 2, pitch, min(max(dur_s * 1.15, 0.25), 1.2), bvel,
                        pan=-0.06, gain=0.38 if not is_climax else 0.37, atk_s=0.002, rel_s=0.22, sus_level=0.24)
                # 2. Fierce Dramatic Solo Violin (prog 40) — urgent, tragic, slicing!
                mix_add(mix, bank702, nt, 40, pitch, max(dur_s * 1.02, 0.22), bvel,
                        pan=0.10, gain=0.29 if is_verse1 else 0.35, atk_s=0.018, rel_s=0.18, sus_level=0.88,
                        vibrato_hz=5.8, vibrato_cents=12.0, vib_delay=0.14)
                # 3. Heroic Sinnoh Champion Trumpet (prog 56) + Distorted Lead Guitar (prog 30) in Climax / Reprise!
                if is_climax or is_reprise:
                    if dur_b >= 0.40:
                        mix_add(mix, bank702, nt, 56, pitch, max(dur_s * 0.96, 0.24), bvel,
                                pan=-0.16, gain=0.27 if is_climax else 0.22, atk_s=0.014, rel_s=0.14, sus_level=0.86)
                    mix_add(mix, bank702, nt, 30, pitch, max(dur_s * 0.92, 0.20), bvel,
                            pan=0.24, gain=0.22 if is_climax else 0.17, atk_s=0.008, rel_s=0.14, sus_level=0.78)

            elif is_bass:
                # Driving Sinnoh Picked Battle Bass (prog 34) + Sub Synth Punch (prog 38)
                mix_add(mix, bank702, nt, 34, pitch, max(dur_s, 0.28), bvel,
                        pan=0.0, gain=0.38, atk_s=0.004, rel_s=0.15, sus_level=0.72)
                mix_add(mix, bank702, nt, 38, pitch, max(dur_s * 0.9, 0.24), bvel,
                        pan=0.0, gain=0.22, atk_s=0.006, rel_s=0.14, sus_level=0.68)

            else:
                # Relentless inner battle engine (tucked cleanly under the soaring lead in climax)
                mix_add(mix, bank702, nt, 29, pitch, min(max(dur_s, 0.18), 0.70), bvel,
                        pan=-0.38, gain=0.18, atk_s=0.005, rel_s=0.14, sus_level=0.68)
                mix_add(mix, bank702, nt, 48, pitch, min(max(dur_s * 1.1, 0.22), 0.90), bvel,
                        pan=0.38, gain=0.16, atk_s=0.020, rel_s=0.18, sus_level=0.80)
                if is_climax:
                    mix_add(mix, bank702, nt, 2, pitch, min(max(dur_s, 0.18), 0.65), bvel,
                            pan=0.14, gain=0.10, atk_s=0.002, rel_s=0.16, sus_level=0.20)

    # Dramatic Sinnoh Boss Harmonic Backing (Power Brass + Choir + Pipe Organ + Timpani) per bar
    num_bars = int(LOOP_END_BEAT // 4)
    for bar in range(num_bars):
        b0 = bar * 4.0
        t_bar = b0 * beat_sec
        roots = bar_roots.get(bar, [41])
        root = min(roots)
        while root < 37:
            root += 12
        while root > 49:
            root -= 12

        is_intro = b0 < 16.0
        is_break = 240.0 <= b0 < 288.0
        is_climax = (112.0 <= b0 < 240.0) or (b0 >= 336.0)
        is_reprise = b0 >= 288.0

        # Orchestra Hit + Crash on major section entries!
        if bar in (4, 28, 72, 84):
            mix_add(mix, bank702, t_bar, 55, root + 12, 0.55, 0.92, pan=0.0, gain=0.34, atk_s=0.002, rel_s=0.25)
            mix_add(mix, bank702, t_bar, 1, 49, 1.2, 0.92, pan=0.25, gain=0.34, atk_s=0.001, rel_s=0.45)

        if is_break:
            # Eerie Sinnoh Choir + slow Timpani heartbeat during breakdown
            if bar % 2 == 0:
                mix_add(mix, bank703, t_bar, 53, root + 24, 7.6 * beat_sec, 0.72,
                        pan=0.0, gain=0.16, atk_s=0.55, rel_s=0.70, sus_level=0.82)
            mix_add(mix, bank702, t_bar, 47, root, 0.65, 0.72, pan=-0.18, gain=0.22, atk_s=0.004, rel_s=0.30)
            # Explosive snare/tom build on last bar of breakdown (bar 71 -> beat 288!)
            if bar == 71:
                for step in range(8):
                    ts = t_bar + step * 0.5 * beat_sec
                    v = 0.50 + 0.065 * step
                    mix_add(mix, bank702, ts, 6, 38, 0.22, v, pan=-0.10, gain=0.32, atk_s=0.001, rel_s=0.10)
                    mix_add(mix, bank702, ts, 47, root, 0.25, v, pan=0.15, gain=0.24, atk_s=0.003, rel_s=0.12)
            continue

        # Sustained epic Drakengard Choir (703 prog 53) + Brass/Strings power fifths in Climax/Reprise
        if is_climax or is_reprise:
            for vp, pn in ((root + 12, -0.45), (root + 19, 0.45)):
                mix_add(mix, bank702, t_bar, 48, vp, 3.9 * beat_sec, 0.78,
                        pan=pn, gain=0.14, atk_s=0.12, rel_s=0.28, sus_level=0.84)
            if bar % 2 == 0:
                mix_add(mix, bank703, t_bar, 53, root + 24, 7.6 * beat_sec, 0.75,
                        pan=0.0, gain=0.14 if is_climax else 0.11, atk_s=0.35, rel_s=0.50, sus_level=0.82)
                mix_add(mix, bank702, t_bar, 61, root + 12, 1.4 * beat_sec, 0.80,
                        pan=-0.22, gain=0.18, atk_s=0.025, rel_s=0.22, sus_level=0.80)

        # REAL PLATINUM CHAMPION DRUM KIT (BANK 702 prog 1 + prog 6) + TIMPANI!
        if is_intro:
            # War-drum intro build (Timpani + Kick + rising Snare fill on bar 3)
            for b in range(4):
                tb = t_bar + b * beat_sec
                mix_add(mix, bank702, tb, 47, root, 0.45, 0.86, pan=-0.15, gain=0.28, atk_s=0.003, rel_s=0.22)
                mix_add(mix, bank702, tb, 1, 36, 0.25, 0.88, pan=0.0, gain=0.34, atk_s=0.001, rel_s=0.12)
                if b in (1, 3):
                    mix_add(mix, bank702, tb, 6, 38, 0.24, 0.78, pan=0.05, gain=0.26, atk_s=0.001, rel_s=0.12)
            if bar == 3:
                for step in range(8):
                    ts = t_bar + step * 0.5 * beat_sec
                    mix_add(mix, bank702, ts, 6, 38, 0.20, 0.52 + 0.06 * step, pan=0.0, gain=0.30, atk_s=0.001, rel_s=0.10)
        else:
            # Relentless Sinnoh Champion Rock/Orchestral Battle Groove!
            kick_beats = (0.0, 0.5, 2.0, 2.5, 3.5) if is_climax else (0.0, 1.5, 2.0, 3.5)
            for kb in kick_beats:
                mix_add(mix, bank702, t_bar + kb * beat_sec, 1, 36, 0.26, 0.90, pan=0.0, gain=0.38, atk_s=0.001, rel_s=0.12)
            # Crisp Battle Snare on 2 & 4 (layer prog 1 + prog 6 rock crack!)
            for sb in (1.0, 3.0):
                mix_add(mix, bank702, t_bar + sb * beat_sec, 1, 38, 0.24, 0.86, pan=-0.04, gain=0.26, atk_s=0.001, rel_s=0.12)
                mix_add(mix, bank702, t_bar + sb * beat_sec, 6, 38, 0.24, 0.84, pan=0.04, gain=0.24, atk_s=0.001, rel_s=0.12)
            # Driving 8th-note Hi-Hat / Ride shimmer
            for h in range(8):
                th = t_bar + h * 0.5 * beat_sec
                if is_climax:
                    key_hh = 51 if (h % 2 == 0) else 42
                    g_hh = 0.20 if (h % 2 == 0) else 0.14
                else:
                    key_hh = 46 if (h == 7) else 42
                    g_hh = 0.18 if (h % 2 == 0) else 0.12
                mix_add(mix, bank702, th, 1, key_hh, 0.22, 0.78, pan=0.26, gain=g_hh, atk_s=0.001, rel_s=0.12)
            # Timpani downbeat thunder
            mix_add(mix, bank702, t_bar, 47, root, 0.45, 0.84, pan=-0.20, gain=0.24, atk_s=0.003, rel_s=0.20)
            # Dramatic 8-bar turnaround Crash + Tom fill!
            if bar % 8 == 0 and bar > 4:
                mix_add(mix, bank702, t_bar, 1, 49, 1.0, 0.84, pan=0.30, gain=0.26, atk_s=0.001, rel_s=0.38)
            if bar % 8 == 7:
                for idx_t, (tb_off, tk) in enumerate([(3.0, 47), (3.25, 47), (3.5, 45), (3.75, 45)]):
                    mix_add(mix, bank702, t_bar + tb_off * beat_sec, 1, tk, 0.22, 0.82 + 0.04 * idx_t,
                            pan=-0.25 + 0.16 * idx_t, gain=0.28, atk_s=0.001, rel_s=0.12)

    finalize_and_export(
        mix, int(loop_start_s * SR), int(loop_end_s * SR),
        out_ogg=os.path.join(BGM_DIR, "battle_zero.ogg"),
        out_preview_wav=os.path.join(SCRATCH_DIR, "preview_growing_wings_zero_battle.wav"),
        lp_hz=12500.0, hp_hz=34.0, wet=0.20, saturate=0.18, target_peak=0.90,
        preview_slices=[(0.0, 24.0), (52.5, 78.0), (126.0, 152.0)],
    )


if __name__ == "__main__":
    sdat = SDAT(SDAT_PATH)
    which = sys.argv[1:] if len(sys.argv) > 1 else ["calm", "kuroi", "zero"]
    if "calm" in which:
        print("=== Rendering 1: Song of the Ancients (Calm Sinnoh Village) ===", flush=True)
        render_song_of_the_ancients_calm(sdat)
    if "kuroi" in which:
        print("=== Rendering 2: Kuroi Uta (Depressing Quiet Orchestral Sinnoh) ===", flush=True)
        render_kuroi_uta_ruined_city(sdat)
    if "zero" in which:
        print("=== Rendering 3: Growing Wings (Intense Zero Sinnoh Champion Battle) ===", flush=True)
        render_growing_wings_zero_battle(sdat)
