#!/usr/bin/env python3
"""
Transcribe Evil★Twin Field Theme (Yu-Gi-Oh! Master Duel) from Demucs 6-stem WAVs
into a native Pokémon Platinum Nintendo DS SSEQ using BANK_BGM_BATTLE (bank 702)!
"""
import os, sys, subprocess
import numpy as np
import librosa
import imageio_ffmpeg

sys.path.insert(0, r'K:\Platinum Vita\tools')
import platinum_sdat_audio as psa
import stems_to_platinum as stp

STEM_DIR = r'C:\Users\Sophie\.gemini\antigravity\brain\e0076fe5-d0ee-437b-9b22-05a99382bd6a\scratch\stems_eviltwin'
MP3_PATH = r'C:\Users\Sophie\.gemini\antigravity\brain\e0076fe5-d0ee-437b-9b22-05a99382bd6a\.user_uploaded\uploaded_media_2_1797191876668.mp3'


def find_exact_loop_bars(mp3_path, bpm=136.0):
    """Find the exact bar count of the main loop using chroma correlation over first 200s."""
    tmp = os.path.join(STEM_DIR, 'loop_probe_200s.wav')
    if not os.path.exists(tmp):
        ffmpeg = imageio_ffmpeg.get_ffmpeg_exe()
        subprocess.run([ffmpeg, '-y', '-hide_banner', '-loglevel', 'error',
                        '-i', mp3_path, '-t', '200', '-ar', '22050', '-ac', '1', tmp], check=True)
    y, sr = librosa.load(tmp, sr=22050, mono=True)
    chroma = librosa.feature.chroma_stft(y=y, sr=sr, hop_length=512)
    fps = sr / 512.0
    # Reference window: 12s..28s (inside main groove)
    f1 = int(12.0 * fps)
    flen = int(16.0 * fps)
    ref = chroma[:, f1:f1 + flen]
    ref /= (np.linalg.norm(ref) + 1e-9)
    best_sc, best_dt = -1.0, 0.0
    for s in range(int(80 * fps), chroma.shape[1] - flen):
        cand = chroma[:, s:s + flen]
        sc = float(np.sum(ref * (cand / (np.linalg.norm(cand) + 1e-9))))
        if sc > best_sc:
            best_sc, best_dt = sc, (s - f1) / fps
    bar_sec = 4.0 * 60.0 / bpm
    bars = best_dt / bar_sec
    print(f"Exact loop match: dt={best_dt:.3f}s = {bars:.3f} bars (corr={best_sc:.4f})")
    return int(round(bars)), best_dt


def main():
    bpm = 135.0  # Exact Master Duel Evil★Twin BPM (82 bars = 145.778s vs 145.775s chroma match!)
    bar_len = 192  # 4 beats * 48 ticks
    loop_bars = 82

    # Find exact beat-0 offset on drums at true 135.0 BPM (fine 128-sample hop!)
    yd, sr = librosa.load(os.path.join(STEM_DIR, 'drums.wav'), sr=22050, mono=True)
    oenv = librosa.onset.onset_strength(y=yd, sr=sr, hop_length=128)
    _, beats = librosa.beat.beat_track(onset_envelope=oenv, sr=sr, hop_length=128, start_bpm=bpm)
    bt = librosa.frames_to_time(beats, sr=sr, hop_length=128)
    beat_dur = 60.0 / bpm
    phases = (bt[16:48] % beat_dur)
    ang = np.angle(np.mean(np.exp(1j * 2 * np.pi * phases / beat_dur)))
    if ang < 0:
        ang += 2 * np.pi
    t0 = (ang / (2 * np.pi)) * beat_dur
    print(f"Exact BPM={bpm}, grid phase t0={t0:.4f}s, intro=4 bars, loop_bars={loop_bars} ({loop_bars*4*beat_dur:.3f}s)")

    intro_bars = 4
    total_bars = intro_bars + loop_bars
    max_ticks = total_bars * bar_len
    # Ensure our separated stems cover total_bars * bar_sec!
    need_sec = t0 + total_bars * 4 * beat_dur
    print(f"Need {need_sec:.2f}s of separated audio (have 166.0s)")
    if need_sec > 165.5:
        print("Re-separating slightly longer slice to cover full loop cleanly...")
        import separate_stems
        separate_stems.separate_stems(MP3_PATH, STEM_DIR, 0.0, need_sec + 2.0, 'htdemucs_6s')

    # Transcribe each melodic stem via Basic-Pitch ONNX!
    print("Transcribing bass.wav via Basic-Pitch ONNX...")
    ev_bass = stp.transcribe_wav_onnx(
        os.path.join(STEM_DIR, 'bass.wav'),
        onset_thresh=0.45, frame_thresh=0.30, min_note_len_ms=65, min_freq=32, max_freq=360
    )
    print(f"  bass raw notes: {len(ev_bass)}")

    print("Transcribing other.wav (chiptune lead + sax + brass) via Basic-Pitch ONNX...")
    ev_other = stp.transcribe_wav_onnx(
        os.path.join(STEM_DIR, 'other.wav'),
        onset_thresh=0.48, frame_thresh=0.32, min_note_len_ms=60, min_freq=130, max_freq=2600
    )
    print(f"  other raw notes: {len(ev_other)}")

    print("Transcribing guitar.wav via Basic-Pitch ONNX...")
    ev_guitar = stp.transcribe_wav_onnx(
        os.path.join(STEM_DIR, 'guitar.wav'),
        onset_thresh=0.52, frame_thresh=0.36, min_note_len_ms=70, min_freq=100, max_freq=1600
    )
    print(f"  guitar raw notes: {len(ev_guitar)}")

    print("Transcribing piano.wav via Basic-Pitch ONNX...")
    ev_piano = stp.transcribe_wav_onnx(
        os.path.join(STEM_DIR, 'piano.wav'),
        onset_thresh=0.52, frame_thresh=0.36, min_note_len_ms=70, min_freq=110, max_freq=1800
    )
    print(f"  piano raw notes: {len(ev_piano)}")

    # Quantize to 16th-note grid (quant_div=12 at 48 TPQN)
    q_bass = stp.quantize_events_to_ticks(ev_bass, bpm, t0, max_ticks, quant_div=12, min_amp=0.24,
                                          vel_scale=(95, 124), pitch_min=28, pitch_max=56)
    q_other = stp.quantize_events_to_ticks(ev_other, bpm, t0, max_ticks, quant_div=12, min_amp=0.28,
                                           vel_scale=(84, 122), pitch_min=48, pitch_max=96)
    q_guitar = stp.quantize_events_to_ticks(ev_guitar, bpm, t0, max_ticks, quant_div=12, min_amp=0.34,
                                            vel_scale=(70, 108), pitch_min=44, pitch_max=84)
    q_piano = stp.quantize_events_to_ticks(ev_piano, bpm, t0, max_ticks, quant_div=12, min_amp=0.34,
                                           vel_scale=(70, 108), pitch_min=46, pitch_max=86)

    # Split `other` into:
    #  - Top melodic voice: split by section!
    #    - Bars 0..27 (intro + chiptune groove) & 48..70 -> DS PSG 25% Pulse (prog 62) + Synth Lead (prog 77)
    #    - Bars 28..40 (~50s..70s: jazzy sax/brass solo!) -> Alto Sax (prog 65) + Brass Section (prog 61)
    #  - Harmony/inner notes -> Brass Section (prog 61) / Bright Keys (prog 4)
    lead_chip = []
    lead_sax = []
    brass_harm = []

    i = 0
    while i < len(q_other):
        tk = q_other[i][0]
        grp = []
        while i < len(q_other) and q_other[i][0] == tk:
            grp.append(q_other[i])
            i += 1
        grp.sort(key=lambda x: x[2])
        top = grp[-1]
        inner = grp[:-1]
        sec = tk * (60.0 / bpm) / 48.0
        # 50s..66s is the iconic jazzy sax & brass horn solo; 98s..132s is the climax horn/lead section!
        if 49.0 <= sec <= 66.0:
            lead_sax.append(top)
            brass_harm.extend(inner)
        elif 98.0 <= sec <= 132.0:
            lead_sax.append(top)
            lead_chip.append((top[0], min(top[1], 18), top[2], int(top[3] * 0.78)))
            brass_harm.extend(inner)
        else:
            lead_chip.append(top)
            brass_harm.extend(inner)

    print("Extracting beat-locked Platinum drums from drums.wav...")
    q_drums = stp.extract_drums_from_stem(
        os.path.join(STEM_DIR, 'drums.wav'), bpm=bpm, t0_offset=t0, max_ticks=max_ticks, quant_div=12
    )
    print(f"  drums quantized hits: {len(q_drums)}")
    print(f"  lead_chip={len(lead_chip)}, lead_sax={len(lead_sax)}, brass={len(brass_harm)}, bass={len(q_bass)}, gtr={len(q_guitar)}, pno={len(q_piano)}")

    # Assemble 7-track Platinum BANK_BGM_BATTLE SSEQ!
    tracks = [
        {'prog': 62, 'vol': 92,  'pan': 56, 'max_poly': 1, 'notes': lead_chip},   # DS PSG 25% Chiptune Lead!
        {'prog': 65, 'vol': 112, 'pan': 68, 'max_poly': 1, 'notes': lead_sax},    # Platinum Alto Sax Solo!
        {'prog': 61, 'vol': 86,  'pan': 78, 'max_poly': 3, 'notes': brass_harm},  # Brass Section Stabs & Harmony!
        {'prog': 37, 'vol': 118, 'pan': 64, 'max_poly': 1, 'notes': q_bass},      # Funky Slap Bass!
        {'prog': 29, 'vol': 76,  'pan': 42, 'max_poly': 3, 'notes': q_guitar},    # Funk / Overdrive Guitar!
        {'prog': 4,  'vol': 76,  'pan': 86, 'max_poly': 3, 'notes': q_piano},     # Electric Keys / Chords!
        {'prog': 1,  'vol': 108, 'pan': 64, 'max_poly': 4, 'notes': q_drums},     # Platinum Battle Drums!
    ]

    loop_start_tick = intro_bars * bar_len
    loop_end_tick = total_bars * bar_len
    sseq_bytes = psa.compile_tracks_to_sseq(
        tracks, bpm=int(round(bpm)), loop_start_tick=loop_start_tick, loop_end_tick=loop_end_tick, master_vol=125
    )

    out_sseq = r'K:\Platinum Vita\assets\custom\music\bgm_battle_eviltwin.sseq'
    os.makedirs(os.path.dirname(out_sseq), exist_ok=True)
    with open(out_sseq, 'wb') as f:
        f.write(sseq_bytes)
    print(f"Compiled {out_sseq}: {len(sseq_bytes)} bytes (BPM={bpm}, loop Bar {intro_bars} -> Bar {total_bars})")

    # Round-trip render through Platinum's real BANK_BGM_BATTLE!
    sdat = psa.SDAT(r'K:\Platinum Vita\local-data\platinum\assets\data\sound\pl_sound_data.sdat')
    bank = sdat.load_bank(702)
    events, tempos = psa.parse_sseq_to_events(sseq_bytes, max_ticks=(total_bars + 10) * bar_len)
    print(f"Round-trip parsed: {len(events)} note events (including loop wrap!)")

    total_sec = (total_bars + 10) * 4 * beat_dur
    ml, mr = psa.render_events_to_stereo(bank, events, tempos, seq_vol=98, max_sec=min(total_sec, 180.0))
    out_wav = r'C:\Users\Sophie\.gemini\antigravity\brain\e0076fe5-d0ee-437b-9b22-05a99382bd6a\scratch\preview_eviltwin_platinum.wav'
    psa.save_wav(out_wav, ml, mr)
    print(f"Saved full preview: {out_wav}")

    # Save a tight 45s highlight clip: Intro+Groove (0..18s) + Sax Solo (49..64s) + Loop Seam!
    sr_out = 32768
    loop_sec = total_bars * 4 * beat_dur
    c1_l, c1_r = ml[:int(18 * sr_out)], mr[:int(18 * sr_out)]
    c2_l, c2_r = ml[int(49 * sr_out):int(64 * sr_out)], mr[int(49 * sr_out):int(64 * sr_out)]
    s0 = max(0, int((loop_sec - 6) * sr_out))
    s1 = min(len(ml), int((loop_sec + 8) * sr_out))
    c3_l, c3_r = ml[s0:s1], mr[s0:s1]
    gap = np.zeros(int(0.25 * sr_out), dtype=np.float32)
    hl_l = np.concatenate([c1_l, gap, c2_l, gap, c3_l])
    hl_r = np.concatenate([c1_r, gap, c2_r, gap, c3_r])
    hl_wav = r'C:\Users\Sophie\.gemini\antigravity\brain\e0076fe5-d0ee-437b-9b22-05a99382bd6a\scratch\preview_eviltwin_highlight.wav'
    psa.save_wav(hl_wav, hl_l, hl_r)
    print(f"Saved highlight clip: {hl_wav}")


if __name__ == '__main__':
    main()
