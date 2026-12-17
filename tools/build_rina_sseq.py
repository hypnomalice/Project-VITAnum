#!/usr/bin/env python3
"""
Compile Rina Tennoji's Battle Theme ("Tsunagaru Connect") into native
Pokémon Platinum Nintendo DS SSEQ using BANK_BGM_BATTLE (bank 702).
"""
import os, sys
import mido

sys.path.insert(0, r'K:\Platinum Vita\tools')
import platinum_sdat_audio as psa


def extract_midi_notes(track, scale_div=10.0):
    """Return list of (start_tick_48, dur_tick_48, note, vel)."""
    t = 0
    active = {}
    notes = []
    for msg in track:
        t += msg.time
        if msg.type == 'note_on' and msg.velocity > 0:
            active.setdefault(msg.note, []).append((t, msg.velocity))
        elif msg.type == 'note_off' or (msg.type == 'note_on' and msg.velocity == 0):
            if msg.note in active and active[msg.note]:
                st, vel = active[msg.note].pop(0)
                s48 = int(round(st / scale_div))
                d48 = max(2, int(round((t - st) / scale_div)))
                notes.append((s48, d48, msg.note, vel))
    notes.sort(key=lambda x: (x[0], x[2]))
    return notes


def split_top_voice(notes, tol_ticks=4):
    """Separate top melodic voice from inner chord accompaniment."""
    top = []
    inner = []
    i = 0
    while i < len(notes):
        t0 = notes[i][0]
        grp = []
        while i < len(notes) and notes[i][0] - t0 <= tol_ticks:
            grp.append(notes[i])
            i += 1
        grp.sort(key=lambda x: x[2])  # ascending pitch
        top.append(grp[-1])
        inner.extend(grp[:-1])
    return top, inner


def split_bottom_voice(notes, tol_ticks=4):
    """Separate lowest bass root from mid-range LH chords."""
    bass = []
    mid = []
    i = 0
    while i < len(notes):
        t0 = notes[i][0]
        grp = []
        while i < len(notes) and notes[i][0] - t0 <= tol_ticks:
            grp.append(notes[i])
            i += 1
        grp.sort(key=lambda x: x[2])
        bass.append(grp[0])
        mid.extend(grp[1:])
    return bass, mid


def pump_bassline(bass_notes, bar_len=192):
    """
    Turn sustained piano bass notes into a driving Platinum-style 8th-note battle bass
    during high-energy sections (Bars 6..13 dance riff, Bars 32..59 pre-chorus/chorus/turnaround).
    """
    out = []
    for idx, (st, dur, key, vel) in enumerate(bass_notes):
        bar = st // bar_len
        # Keep bass in punchy synth-bass sweet spot (MIDI 34..54)
        k = key
        while k < 33:
            k += 12
        while k > 55:
            k -= 12
        next_st = bass_notes[idx + 1][0] if idx + 1 < len(bass_notes) else st + dur
        span = min(dur, max(24, next_st - st))
        if (6 <= bar <= 13) or (32 <= bar <= 59):
            # Subdivide long notes (>= 48 ticks = 1 beat) into energetic pumping 8ths (24 ticks)
            if span >= 48:
                t = st
                step_i = 0
                while t < st + span - 8:
                    # Slight octave bounce on chorus off-beats for authentic Gen 4 battle energy!
                    nk = k + (12 if (40 <= bar <= 55 and step_i % 2 == 1 and k <= 43) else 0)
                    nv = min(127, int(vel * (1.05 if step_i % 2 == 0 else 0.88)))
                    d = min(20, (st + span) - t)
                    out.append((t, max(6, d), nk, nv))
                    t += 24
                    step_i += 1
            else:
                out.append((st, max(8, span - 2), k, min(127, int(vel * 1.05))))
        else:
            out.append((st, max(10, span - 2), k, min(127, int(vel * 0.98))))
    return out


def build_drums_rina(total_bars=60, bar_len=192):
    """Build authentic 175 BPM J-Pop Idol / Platinum Battle drum track (prog 1)."""
    # prog[1] verified GM keys: 36=Kick, 38=Snare, 42=Closed HH, 46=Open HH, 49=Crash, 51=Ride, 45/47/48=Toms
    KICK, SNARE, CHH, OHH, CRASH, RIDE = 36, 38, 42, 46, 49, 51
    TOM_HI, TOM_MID, TOM_LO = 48, 45, 41
    notes = []

    def hit(bar, beat_ticks, key, vel):
        notes.append((bar * bar_len + beat_ticks, 14, key, vel))

    for b in range(total_bars):
        # Bars 0..2: Intro shimmer + pickup into Bar 3
        if b == 0:
            hit(b, 0, CRASH, 115)
            hit(b, 0, KICK, 110)
        elif b == 1:
            hit(b, 0, KICK, 95)
            hit(b, 96, KICK, 95)
        elif b == 2:
            # Snare pickup into Bar 3!
            for off, v in [(0, 90), (48, 95), (96, 102), (120, 106), (144, 112), (168, 120)]:
                hit(b, off, SNARE, v)
            hit(b, 0, KICK, 100)
            hit(b, 96, KICK, 105)
        # Bars 3..5: "Hazumu kokoro... saa konekuto shiyou!"
        elif 3 <= b <= 5:
            if b == 3:
                hit(b, 0, CRASH, 118)
            for off in (0, 72, 96, 144):
                hit(b, off, KICK, 110)
            hit(b, 48, SNARE, 112)
            hit(b, 144, SNARE, 115)
            for off in range(0, 192, 24):
                hit(b, off, CHH if off % 48 == 0 else CHH, 80 if off % 48 == 0 else 65)
            if b == 5:
                # Exciting turnaround fill into Bar 6 main dance riff!
                for off, k, v in [(120, SNARE, 115), (144, TOM_HI, 115), (156, TOM_MID, 118), (168, SNARE, 122), (180, SNARE, 125)]:
                    hit(b, off, k, v)
        # Bars 6..13: Main Dance Riff (LOOP START AT BAR 6!)
        elif 6 <= b <= 13:
            if b in (6, 10):
                hit(b, 0, CRASH, 122)
            for off in (0, 48, 96, 144):  # 4-on-the-floor idol battle drive!
                hit(b, off, KICK, 116)
            hit(b, 48, SNARE, 114)
            hit(b, 144, SNARE, 118)
            for off in range(0, 192, 24):
                hit(b, off, OHH if off in (72, 168) else CHH, 85 if off % 48 == 0 else 72)
            if b == 13:
                for off, k, v in [(96, SNARE, 108), (120, TOM_HI, 112), (144, TOM_MID, 114), (168, TOM_LO, 118)]:
                    hit(b, off, k, v)
        # Bars 14..31: Verse 1 (tight playful groove)
        elif 14 <= b <= 31:
            if b in (14, 22):
                hit(b, 0, CRASH, 108)
            for off in (0, 96, 120):
                hit(b, off, KICK, 104)
            hit(b, 48, SNARE, 102)
            hit(b, 144, SNARE, 106)
            for off in range(0, 192, 24):
                hit(b, off, CHH, 74 if off % 48 == 0 else 58)
            if b in (21, 31):
                for off, k, v in [(120, SNARE, 105), (144, SNARE, 112), (168, TOM_HI, 110), (180, SNARE, 118)]:
                    hit(b, off, k, v)
        # Bars 32..39: Pre-Chorus Build-up!
        elif 32 <= b <= 39:
            if b == 32:
                hit(b, 0, CRASH, 114)
            for off in (0, 48, 96, 144):
                hit(b, off, KICK, 112)
            if b < 38:
                hit(b, 48, SNARE, 110)
                hit(b, 144, SNARE, 114)
                for off in range(0, 192, 24):
                    hit(b, off, OHH if off % 48 == 24 else CHH, 82)
            elif b == 38:
                for off in range(0, 192, 24):
                    hit(b, off, SNARE, 95 + off // 8)
            else:  # Bar 39: rapid snare roll explosion into Bar 40 Chorus!
                for off in range(0, 192, 12):
                    hit(b, off, SNARE, min(127, 92 + off // 5))
                hit(b, 168, CRASH, 115)
        # Bars 40..55: Explosive Chorus!
        elif 40 <= b <= 55:
            if b in (40, 44, 48, 52):
                hit(b, 0, CRASH, 124)
            for off in (0, 48, 96, 120, 144):
                hit(b, off, KICK, 120)
            hit(b, 48, SNARE, 120)
            hit(b, 144, SNARE, 122)
            for off in range(0, 192, 24):
                hit(b, off, RIDE if off % 48 == 0 else OHH, 88 if off % 48 == 0 else 72)
            if b in (47, 55):
                for off, k, v in [(120, SNARE, 118), (144, TOM_HI, 118), (156, TOM_MID, 120), (168, SNARE, 124), (180, SNARE, 126)]:
                    hit(b, off, k, v)
        # Bars 56..59: Post-chorus ("Ima konekuto shiyou!") -> seamless turnaround into Bar 6!
        elif 56 <= b <= 59:
            if b == 56:
                hit(b, 0, CRASH, 120)
            for off in (0, 72, 96, 144):
                hit(b, off, KICK, 114)
            hit(b, 48, SNARE, 114)
            hit(b, 144, SNARE, 118)
            for off in range(0, 192, 24):
                hit(b, off, CHH, 82 if off % 48 == 0 else 66)
            if b == 59:
                for off, k, v in [(120, SNARE, 116), (144, TOM_HI, 118), (156, TOM_MID, 120), (168, SNARE, 124), (180, SNARE, 126)]:
                    hit(b, off, k, v)

    return notes


def build_rina_sseq():
    mid_path = r'C:\Users\Sophie\.gemini\antigravity\brain\e0076fe5-d0ee-437b-9b22-05a99382bd6a\scratch\Tsunagaru_Connect.mid'
    mid = mido.MidiFile(mid_path)
    rh = extract_midi_notes(mid.tracks[0], scale_div=10.0)
    lh = extract_midi_notes(mid.tracks[1], scale_div=10.0)

    bar_len = 192  # 4 beats * 48 ticks
    loop_start_tick = 6 * bar_len   # Bar 6 (8.23s) - exact start of main dance riff!
    loop_end_tick = 60 * bar_len    # Bar 60 (82.29s) - loops identically back to Bar 6!

    rh_top, rh_inner = split_top_voice(rh)
    lh_bass, lh_mid = split_bottom_voice(lh)

    # Track 0: Cynthia/Platinum Bright Battle Synth Lead (prog 77) - riffs, pre-chorus & chorus
    # Track 0b (Track 7): Warmer Lead Synth (prog 76) - cute verse singing melody!
    lead_bright = []
    lead_verse = []
    for st, dur, key, vel in rh_top:
        bar = st // bar_len
        # Soften ultra-high shrill register (>= 85) slightly on DS synth lead
        v_adj = int(vel * (0.76 if key >= 85 else 1.06))
        if 14 <= bar <= 31:
            lead_verse.append((st, max(8, dur), key, min(122, v_adj)))
        else:
            lead_bright.append((st, max(8, dur), key, min(124, v_adj)))

    # Track 1: DS PSG 25% Pulse Chiptune Sparkle (prog 62) - Rina-chan Board digital flair on riffs & chorus!
    psg_notes = []
    for st, dur, key, vel in rh_top:
        bar = st // bar_len
        if (0 <= bar <= 13) or (40 <= bar <= 59):
            k_psg = key - 12 if key >= 86 else key
            psg_notes.append((st, max(6, min(dur, 26)), k_psg, min(108, int(vel * 0.84))))

    # Track 2: Platinum Bright Acoustic Piano (prog 2) - full sparkling J-pop chords
    piano_notes = [(st, max(8, dur), key, min(122, int(vel * 0.96))) for (st, dur, key, vel) in (rh_inner + rh_top)]

    # Track 3: Lush String Ensemble (prog 48) - soaring chorus & pre-chorus harmony pad
    strings_notes = []
    for st, dur, key, vel in rh_inner:
        bar = st // bar_len
        if (0 <= bar <= 2) or (32 <= bar <= 55):
            strings_notes.append((st, max(24, min(dur + 20, 96)), key, min(112, int(vel * 0.92))))

    # Track 4: Platinum Signature Synth Battle Bass (prog 39)
    bass_notes = pump_bassline(lh_bass, bar_len=bar_len)

    # Track 5: Pop-Rock E-Piano Mid Comping (prog 4 = Warm Electric Keys)
    comp_notes = [(st, max(10, dur), key, min(114, int(vel * 0.95))) for (st, dur, key, vel) in lh_mid]

    # Track 6: Authentic Platinum Battle Drum Kit (prog 1)
    drum_notes = build_drums_rina(total_bars=60, bar_len=bar_len)

    tracks = [
        {'prog': 77, 'vol': 88,  'pan': 64, 'max_poly': 1, 'notes': lead_bright},
        {'prog': 76, 'vol': 102, 'pan': 64, 'max_poly': 1, 'notes': lead_verse},
        {'prog': 62, 'vol': 54,  'pan': 40, 'max_poly': 1, 'notes': psg_notes},
        {'prog': 2,  'vol': 96,  'pan': 82, 'max_poly': 3, 'notes': piano_notes},
        {'prog': 48, 'vol': 84,  'pan': 46, 'max_poly': 3, 'notes': strings_notes},
        {'prog': 39, 'vol': 114, 'pan': 64, 'max_poly': 1, 'notes': bass_notes},
        {'prog': 4,  'vol': 78,  'pan': 88, 'max_poly': 3, 'notes': comp_notes},
        {'prog': 1,  'vol': 108, 'pan': 64, 'max_poly': 4, 'notes': drum_notes},
    ]

    sseq_bytes = psa.compile_tracks_to_sseq(
        tracks, bpm=175, loop_start_tick=loop_start_tick, loop_end_tick=loop_end_tick, master_vol=125
    )

    out_sseq = r'K:\Platinum Vita\assets\custom\music\bgm_battle_rina.sseq'
    os.makedirs(os.path.dirname(out_sseq), exist_ok=True)
    with open(out_sseq, 'wb') as f:
        f.write(sseq_bytes)
    print(f"Compiled {out_sseq}: {len(sseq_bytes)} bytes (BPM=175, loop Bar 6 -> Bar 60)")

    # Round-trip verify: parse compiled SSEQ bytes back and render 95 seconds (crosses Bar 60 -> Bar 6 seam at 82.3s!)
    sdat = psa.SDAT(r'K:\Platinum Vita\local-data\platinum\assets\data\sound\pl_sound_data.sdat')
    bank = sdat.load_bank(702)
    events, tempos = psa.parse_sseq_to_events(sseq_bytes, max_ticks=72 * bar_len)
    print(f"Round-trip parsed: {len(events)} note events across 72 bars (includes seamless loop wrap!)")

    # Render full 96s preview (includes intro -> full song -> loop wrap into Bar 6..15!)
    ml, mr = psa.render_events_to_stereo(bank, events, tempos, seq_vol=98, max_sec=96.0)
    out_wav = r'C:\Users\Sophie\.gemini\antigravity\brain\e0076fe5-d0ee-437b-9b22-05a99382bd6a\scratch\preview_rina_platinum.wav'
    psa.save_wav(out_wav, ml, mr)
    print(f"Saved preview: {out_wav}")

    # Also save a tight 32s highlight clip (intro 0..16s + chorus & loop wrap 68..90s) for quick audition
    sr = 32768
    c1_l, c1_r = ml[:int(18 * sr)], mr[:int(18 * sr)]
    c2_l, c2_r = ml[int(70 * sr):int(92 * sr)], mr[int(70 * sr):int(92 * sr)]
    # 0.25s silence gap between intro clip and chorus->loop-seam clip
    gap = [0.0] * int(0.25 * sr)
    import numpy as np
    hl_l = np.concatenate([c1_l, np.zeros(int(0.25 * sr), dtype=np.float32), c2_l])
    hl_r = np.concatenate([c1_r, np.zeros(int(0.25 * sr), dtype=np.float32), c2_r])
    hl_wav = r'C:\Users\Sophie\.gemini\antigravity\brain\e0076fe5-d0ee-437b-9b22-05a99382bd6a\scratch\preview_rina_highlight.wav'
    psa.save_wav(hl_wav, hl_l, hl_r)
    print(f"Saved highlight clip: {hl_wav}")


if __name__ == '__main__':
    build_rina_sseq()
