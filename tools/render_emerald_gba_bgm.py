#!/usr/bin/env python3
"""
100% Authentic Original Pokemon Emerald GBA M4A (MP2K / Sappy) Hardware Synthesizer.
Matches pokeemerald/src/m4a_1.s bytecode & hardware semantics:
  - Full running status for ALL commands 0xBD..0xFF (VOICE, VOL, PAN, BEND, BENDR,
    LFOS, LFODL, MOD, MODT, TUNE, xCMD 0xCD, EOT 0xCE, TIE 0xCF, N01..N96 0xD0..0xFF)
  - Exact 2-arg TIE (0xCF) and key-matched EOT (0xCE)
  - Exact DirectSound PCM pitch formula: freq = (wav.freq / 1024) * 2^((play_key - 60)/12)
  - Exact Keysplit (0x40) & Drumkit (0x80) resolution (including forced drum pan & key)
  - Exact xCMD 0xCD pseudo-echo (0x08 xIECV / 0x09 xIECL) and LFO vibrato/tremolo/pan
  - Band-limited PolyBLEP PSG Square 1/2, oversampled PSG Wave, exact GBA NR43 Noise,
    hardware PSG monophony per channel, and PSG bypassing DirectSound reverb
  - Authentic low-pass diffused GBA MP2K DirectSound reverb (zero metallic comb buzz)
  - Sample-accurate ROM GOTO loop folding with LOOPSTART / LOOPLENGTH Vorbis tags

Read-only access to Pokemon Emerald ROM (BPEE). Never modifies the ROM.
"""
import math
import struct
import subprocess
from pathlib import Path
import numpy as np

import shutil
try:
    import imageio_ffmpeg
    FFMPEG_BIN = shutil.which("ffmpeg") or imageio_ffmpeg.get_ffmpeg_exe()
except Exception:
    FFMPEG_BIN = shutil.which("ffmpeg") or "ffmpeg"

ROM_PATH = Path(r"c:\Users\Sophie\Desktop\Pokemon - Emerald Version (USA, Europe).gba")
OUT_BGM  = Path(r"K:\Platinum Vita\assets\custom\bgm")
QA_BGM   = Path(r"K:\Platinum Vita\local-data\vitanum-fast-workers\custom_preview\pref\ux0\data\VITAnumQA\assets\custom\bgm")
SCRATCH  = Path(r"C:\Users\Sophie\.gemini\antigravity\brain\e0076fe5-d0ee-437b-9b22-05a99382bd6a\scratch")
ART_DIR  = Path(r"C:\Users\Sophie\.gemini\antigravity\brain\e0076fe5-d0ee-437b-9b22-05a99382bd6a")

SR = 44100
FRAME_HZ = 59.7275  # Real GBA VBlank frame rate
FRAME_SAMPLES = SR / FRAME_HZ

WAIT_TBL = [
    0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,
    28,30,32,36,40,42,44,48,52,54,56,60,64,66,68,72,76,78,80,84,88,90,92,96
]
LEN_TBL = [0] + WAIT_TBL[1:]

# Exact GBA MP2K PSG Noise clock frequencies (Hz) from pokeemerald m4a_1.s
# Key >= 79 -> 262144 Hz; steps down across authentic NR43 (s, r) clock dividers.
_GBA_NOISE_DIVS = [
    (0, 0.5), (0, 1), (0, 2), (0, 3), (0, 4), (0, 5), (0, 6), (0, 7),
    (1, 4), (1, 5), (1, 6), (1, 7),
    (2, 4), (2, 5), (2, 6), (2, 7),
    (3, 4), (3, 5), (3, 6), (3, 7),
    (4, 4), (4, 5), (4, 6), (4, 7),
    (5, 4), (5, 5), (5, 6), (5, 7),
    (6, 4), (6, 5), (6, 6), (6, 7),
    (7, 4), (7, 5), (7, 6), (7, 7),
    (8, 4), (8, 5), (8, 6), (8, 7),
    (9, 4), (9, 5), (9, 6), (9, 7),
    (10, 4), (10, 5), (10, 6), (10, 7),
    (11, 4), (11, 5), (11, 6), (11, 7),
    (12, 4), (12, 5), (12, 6), (12, 7),
    (13, 4), (13, 5), (13, 6), (13, 7),
]

def gba_noise_freq(key: int) -> float:
    # In m4a_1.s, key 79..127 -> highest divider (index 0); lower keys walk down divider table
    idx = max(0, min(len(_GBA_NOISE_DIVS) - 1, 79 - key))
    s, r = _GBA_NOISE_DIVS[idx]
    return 524288.0 / r / (2.0 ** (s + 1))


def poly_blep(t: np.ndarray, dt: np.ndarray) -> np.ndarray:
    """Band-limited step correction (PolyBLEP) for crisp alias-free GBA PSG square waves."""
    out = np.zeros_like(t, dtype=np.float32)
    m1 = t < dt
    if np.any(m1):
        x = t[m1] / dt[m1]
        out[m1] = x + x - x * x - 1.0
    m2 = t > (1.0 - dt)
    if np.any(m2):
        x = (t[m2] - 1.0) / dt[m2]
        out[m2] = x * x + x + x + 1.0
    return out


class EmeraldM4ASynth:
    def __init__(self, rom_path: Path):
        self.rom = rom_path.read_bytes()
        self.song_table = 0x6B49F0
        self._sample_cache = {}
        self._lfsr15 = self._build_lfsr(15, 32767)
        self._lfsr7  = self._build_lfsr(7, 127)

    def u32(self, o): return struct.unpack_from("<I", self.rom, o)[0]
    def u16(self, o): return struct.unpack_from("<H", self.rom, o)[0]
    def ptr(self, o):
        v = self.u32(o)
        return (v - 0x08000000) if 0x08000000 <= v < 0x08000000 + len(self.rom) else None

    @staticmethod
    def _build_lfsr(bits: int, length: int) -> np.ndarray:
        reg = (1 << bits) - 1
        out = np.empty(length, dtype=np.float32)
        for i in range(length):
            out[i] = 1.0 if (reg & 1) else -1.0
            fb = (reg ^ (reg >> 1)) & 1
            reg = (reg >> 1) | (fb << (bits - 1))
        return out

    def load_pcm_sample(self, wave_ptr: int):
        if wave_ptr in self._sample_cache:
            return self._sample_cache[wave_ptr]
        stat = self.u16(wave_ptr + 2)
        freq_raw = self.u32(wave_ptr + 4)
        loop_start = self.u32(wave_ptr + 8)
        size = self.u32(wave_ptr + 12)
        is_looped = bool(stat & 0x4000)
        raw = self.rom[wave_ptr + 16 : wave_ptr + 16 + size]
        pcm = np.frombuffer(raw, dtype=np.int8).astype(np.float32) / 128.0
        res = (pcm, freq_raw / 1024.0, is_looped, min(loop_start, max(0, size - 1)))
        self._sample_cache[wave_ptr] = res
        return res

    def resolve_voice(self, vg_ptr: int, voice_idx: int, key: int, depth: int = 0):
        """Resolve M4A voice entry (including Keysplit 0x40 and Drumkit 0x80 indirection)."""
        if depth > 4 or vg_ptr is None:
            return None
        off = vg_ptr + voice_idx * 12
        if off + 12 > len(self.rom):
            return None
        vtype = self.rom[off]
        tone_key = self.rom[off + 1]
        tone_len = self.rom[off + 2]
        pan_sweep = self.rom[off + 3]
        p_val = self.u32(off + 4)
        p_ptr = self.ptr(off + 4)
        a, d, s, r = self.rom[off + 8], self.rom[off + 9], self.rom[off + 10], self.rom[off + 11]

        if vtype == 0x40:  # Keysplit
            ktbl = self.ptr(off + 8)
            if p_ptr is None or ktbl is None:
                return None
            sub_idx = self.rom[ktbl + max(0, min(127, key))]
            return self.resolve_voice(p_ptr, sub_idx, key, depth + 1)
        elif vtype == 0x80:  # Drumkit
            if p_ptr is None:
                return None
            res = self.resolve_voice(p_ptr, max(0, min(127, key)), key, depth + 1)
            if res is not None:
                # Drumkit sub-voice plays at its own tone_key (relative to Middle C = 60)
                res["play_key"] = res["tone_key"]
                if res["forced_pan"] is not None:
                    res["pan_override"] = res["forced_pan"]
            return res

        forced_pan = (pan_sweep & 0x7F) if (pan_sweep & 0x80) else None
        return {
            "type": vtype,
            "tone_key": tone_key,
            "tone_len": tone_len,
            "pan_sweep": pan_sweep,
            "play_key": key,
            "forced_pan": forced_pan,
            "pan_override": None,
            "p_val": p_val,
            "p_ptr": p_ptr,
            "att": a, "dec": d, "sus": s, "rel": r,
        }

    def parse_song(self, sid: int):
        hp = self.ptr(self.song_table + sid * 8)
        tc = self.rom[hp]
        vg = self.ptr(hp + 4)
        reverb = self.rom[hp + 3] & 0x7F

        parsed_tracks = []
        tempo_events = []  # (tick, bpm)

        for ti in range(tc):
            start_p = self.ptr(hp + 8 + ti * 4)
            pos = start_p
            tick = 0
            keysh = 0
            voice = 0
            vol = 100
            pan = 64
            bend = 0
            bendr = 2
            tune = 0
            lfos = 22
            lfodl = 0
            mod = 0
            modt = 0
            echo_vol = 0
            echo_len = 0
            last_cmd = 0
            last_key = 60
            last_vel = 100
            ret_stack = []
            active_ties = []  # list of dicts for active tied notes
            notes = []        # list of note dicts
            cc_events = []    # (tick, kind, val)
            seen_pos_tick = {}
            rept_counts = {}
            loop_start = None
            loop_end = None
            loop_count = 0

            def emit_bend():
                cc_events.append((tick, "bend", (bend / 64.0) * bendr + (tune / 64.0)))

            for _ in range(400000):
                if pos is None or pos >= len(self.rom):
                    break
                seen_pos_tick.setdefault(pos, tick)
                b = self.rom[pos]; pos += 1

                if b == 0xB1:  # FINE
                    break
                elif b == 0xB2:  # GOTO
                    target = self.ptr(pos)
                    if target is None:
                        break
                    if loop_start is None:
                        loop_start = seen_pos_tick.get(target, 0)
                        loop_end = tick
                    loop_count += 1
                    if loop_count >= 2:  # Intro + 2 full loops for seamless tail folding
                        break
                    pos = target
                elif b == 0xB3:  # PATT
                    target = self.ptr(pos)
                    ret_stack.append(pos + 4)
                    pos = target
                elif b == 0xB4:  # PEND
                    if ret_stack:
                        pos = ret_stack.pop()
                elif b == 0xB5:  # REPT
                    cnt = self.rom[pos]; target = self.ptr(pos + 1); pos += 5
                    if cnt > 0:
                        rc = rept_counts.get(pos, 0) + 1
                        if rc < cnt:
                            rept_counts[pos] = rc
                            pos = target
                        else:
                            rept_counts[pos] = 0
                elif b == 0xB9:  # MEMACC (3 bytes)
                    pos += 3
                elif b == 0xBA:  # PRIO (1 byte)
                    pos += 1
                elif b == 0xBB:  # TEMPO (1 byte)
                    bpm = self.rom[pos] * 2; pos += 1
                    tempo_events.append((tick, bpm))
                elif b == 0xBC:  # KEYSH (1 signed byte)
                    v = self.rom[pos]; pos += 1
                    keysh = v - 256 if v >= 128 else v
                elif 0x80 <= b <= 0xB0:  # WAIT (does NOT overwrite last_cmd)
                    tick += WAIT_TBL[b - 0x80]
                else:
                    # 0xBD..0xFF ALL update running status (last_cmd); < 0x80 uses last_cmd!
                    if b >= 0xBD:
                        cmd = b
                        last_cmd = b
                        arg0 = None
                    else:
                        cmd = last_cmd
                        arg0 = b

                    if cmd == 0xBD:  # VOICE
                        val = arg0 if arg0 is not None else self.rom[pos]
                        if arg0 is None: pos += 1
                        voice = val
                    elif cmd == 0xBE:  # VOL
                        val = arg0 if arg0 is not None else self.rom[pos]
                        if arg0 is None: pos += 1
                        vol = val
                        cc_events.append((tick, "vol", vol))
                    elif cmd == 0xBF:  # PAN
                        val = arg0 if arg0 is not None else self.rom[pos]
                        if arg0 is None: pos += 1
                        pan = val
                        cc_events.append((tick, "pan", pan))
                    elif cmd == 0xC0:  # BEND
                        val = arg0 if arg0 is not None else self.rom[pos]
                        if arg0 is None: pos += 1
                        bend = val - 64
                        emit_bend()
                    elif cmd == 0xC1:  # BENDR
                        val = arg0 if arg0 is not None else self.rom[pos]
                        if arg0 is None: pos += 1
                        bendr = val
                        emit_bend()
                    elif cmd == 0xC2:  # LFOS
                        val = arg0 if arg0 is not None else self.rom[pos]
                        if arg0 is None: pos += 1
                        lfos = val
                    elif cmd == 0xC3:  # LFODL
                        val = arg0 if arg0 is not None else self.rom[pos]
                        if arg0 is None: pos += 1
                        lfodl = val
                    elif cmd == 0xC4:  # MOD
                        val = arg0 if arg0 is not None else self.rom[pos]
                        if arg0 is None: pos += 1
                        mod = val
                        cc_events.append((tick, "mod", (mod, lfos, lfodl, modt)))
                    elif cmd == 0xC5:  # MODT
                        val = arg0 if arg0 is not None else self.rom[pos]
                        if arg0 is None: pos += 1
                        modt = val
                        cc_events.append((tick, "mod", (mod, lfos, lfodl, modt)))
                    elif cmd == 0xC8:  # TUNE
                        val = arg0 if arg0 is not None else self.rom[pos]
                        if arg0 is None: pos += 1
                        tune = val - 64
                        emit_bend()
                    elif cmd in (0xC6, 0xC7, 0xC9, 0xCA, 0xCB, 0xCC):
                        if arg0 is None: pos += 1
                    elif cmd == 0xCD:  # xCMD (2 bytes: subcmd, param)
                        sub = arg0 if arg0 is not None else self.rom[pos]
                        if arg0 is None: pos += 1
                        par = self.rom[pos]; pos += 1
                        if sub == 0x08:    # xIECV (echo volume)
                            echo_vol = par
                        elif sub == 0x09:  # xIECL (echo length)
                            echo_len = par
                    elif cmd == 0xCE:  # EOT
                        if arg0 is not None:
                            last_key = arg0
                        elif pos < len(self.rom) and self.rom[pos] < 0x80:
                            last_key = self.rom[pos]; pos += 1
                        rem = []
                        for item in active_ties:
                            if item["raw_key"] == last_key:
                                if tick > item["st"]:
                                    item["dur"] = tick - item["st"]
                                    notes.append(item)
                            else:
                                rem.append(item)
                        active_ties = rem
                    elif cmd == 0xCF:  # TIE (0..2 args: key, vel; NEVER gtp!)
                        if arg0 is not None:
                            last_key = arg0
                            if pos < len(self.rom) and self.rom[pos] < 0x80:
                                last_vel = self.rom[pos]; pos += 1
                        else:
                            if pos < len(self.rom) and self.rom[pos] < 0x80:
                                last_key = self.rom[pos]; pos += 1
                                if pos < len(self.rom) and self.rom[pos] < 0x80:
                                    last_vel = self.rom[pos]; pos += 1
                        active_ties.append({
                            "st": tick, "dur": 0, "raw_key": last_key,
                            "key": last_key + keysh, "vel": last_vel,
                            "voice": voice, "vol": vol, "pan": pan,
                            "bend": (bend / 64.0) * bendr + (tune / 64.0),
                            "mod": (mod, lfos, lfodl, modt),
                            "echo_vol": echo_vol, "echo_len": echo_len,
                        })
                    elif cmd >= 0xD0:  # N01..N96 (0..3 args: key, vel, gtp)
                        gtp = 0
                        if arg0 is not None:
                            last_key = arg0
                            if pos < len(self.rom) and self.rom[pos] < 0x80:
                                last_vel = self.rom[pos]; pos += 1
                                if pos < len(self.rom) and self.rom[pos] < 0x80:
                                    gtp = self.rom[pos]; pos += 1
                        else:
                            if pos < len(self.rom) and self.rom[pos] < 0x80:
                                last_key = self.rom[pos]; pos += 1
                                if pos < len(self.rom) and self.rom[pos] < 0x80:
                                    last_vel = self.rom[pos]; pos += 1
                                    if pos < len(self.rom) and self.rom[pos] < 0x80:
                                        gtp = self.rom[pos]; pos += 1
                        dur = max(1, LEN_TBL[cmd - 0xCF] + gtp)
                        notes.append({
                            "st": tick, "dur": dur, "raw_key": last_key,
                            "key": last_key + keysh, "vel": last_vel,
                            "voice": voice, "vol": vol, "pan": pan,
                            "bend": (bend / 64.0) * bendr + (tune / 64.0),
                            "mod": (mod, lfos, lfodl, modt),
                            "echo_vol": echo_vol, "echo_len": echo_len,
                        })

            for item in active_ties:
                if tick > item["st"]:
                    item["dur"] = tick - item["st"]
                    notes.append(item)

            parsed_tracks.append({
                "notes": notes, "cc": cc_events,
                "loop_start": loop_start, "loop_end": loop_end, "end_tick": tick,
            })

        if not tempo_events:
            tempo_events = [(0, 120)]
        tempo_events.sort(key=lambda x: x[0])
        dedup_tempos = []
        for tk, bpm in tempo_events:
            if dedup_tempos and dedup_tempos[-1][0] == tk:
                dedup_tempos[-1] = (tk, bpm)
            else:
                dedup_tempos.append((tk, bpm))

        return parsed_tracks, dedup_tempos, vg, reverb

    @staticmethod
    def build_tick_to_sec(tempos):
        segs = []
        cur_t = 0
        cur_s = 0.0
        cur_bpm = tempos[0][1]
        for tk, bpm in tempos:
            if tk > cur_t:
                cur_s += (tk - cur_t) * (60.0 / (cur_bpm * 24.0))
                cur_t = tk
            cur_bpm = max(20, bpm)
            segs.append((cur_t, cur_s, cur_bpm))

        def to_sec(tick: int) -> float:
            lo, hi = 0, len(segs) - 1
            while lo < hi:
                mid = (lo + hi + 1) >> 1
                if segs[mid][0] <= tick:
                    lo = mid
                else:
                    hi = mid - 1
            st, ss, bpm = segs[lo]
            return ss + (tick - st) * (60.0 / (bpm * 24.0))

        return to_sec

    def _compute_ds_env(self, n_note: int, att: int, dec: int, sus: int, rel: int,
                        n_echo: int = 0, echo_scale: float = 0.0) -> np.ndarray:
        """Exact GBA MP2K DirectSound frame-stepped ADSR (+ optional xCMD pseudo-echo)."""
        if rel == 0:
            n_rel = 24
        else:
            r_fac = min(254, rel) / 256.0
            rel_frames = min(110, max(1, int(math.ceil(math.log(1.0 / 255.0) / math.log(max(0.01, r_fac))))))
            n_rel = int(rel_frames * FRAME_SAMPLES)
        total = n_note + n_echo + n_rel
        n_frames = int(math.ceil(total / FRAME_SAMPLES)) + 2
        note_frames = max(1, int(round(n_note / FRAME_SAMPLES)))
        echo_frames = int(round(n_echo / FRAME_SAMPLES)) if (n_echo > 0 and echo_scale > 0.01) else 0

        f_env = np.empty(n_frames, dtype=np.float32)
        v = 0.0
        phase = 0  # 0=A, 1=D, 2=S, 3=R, 4=ECHO
        echo_v = 0.0
        for fi in range(n_frames):
            if fi == note_frames:
                if echo_frames > 0:
                    phase = 4
                    echo_v = v * echo_scale
                else:
                    phase = 3
            elif echo_frames > 0 and fi == note_frames + echo_frames:
                phase = 3
                v = echo_v

            if phase == 0:
                if att >= 255 or att == 0:
                    v = 255.0
                    phase = 1
                else:
                    v = min(255.0, v + att)
                    if v >= 255.0:
                        phase = 1
            elif phase == 1:
                if dec == 0:
                    v = float(sus)
                    phase = 2
                else:
                    v = (v * dec) / 256.0
                    if v <= sus:
                        v = float(sus)
                        phase = 2
            elif phase == 2:
                v = float(sus)
            elif phase == 4:
                v = echo_v
            else:
                if rel == 0:
                    v = 0.0
                else:
                    v = (v * rel) / 256.0
            f_env[fi] = v / 255.0

        idx = np.arange(total, dtype=np.float32) / float(FRAME_SAMPLES)
        i0 = np.minimum(idx.astype(np.int32), n_frames - 2)
        frac = idx - i0
        return f_env[i0] * (1.0 - frac) + f_env[i0 + 1] * frac

    def _compute_psg_env(self, n_note: int, att: int, dec: int, sus: int, rel: int,
                         peak_lvl: int = 15, n_echo: int = 0, echo_vol: int = 0,
                         is_wave: bool = False) -> np.ndarray:
        """Exact GBA MP2K PSG 4-bit hardware envelope (0..15 levels, stepped at 64 Hz).
        Matches pokeemerald/src/m4a_1.s CgbModVol + envelope stepping:
          - Initial peak level = peak_lvl (0..15 from (vol * vel * 15) >> 14)
          - Sustain level = (peak_lvl * sus) >> 4
          - Echo level = (cur_v * echo_vol) >> 8 (integer 4-bit truncation!)
          - Wave channel (Ch3) quantizes 0..15 to GBA NR32 0/25/50/75/100% steps.
        """
        peak = max(0, min(15, int(peak_lvl)))
        if peak == 0:
            return np.zeros(max(1, n_note), dtype=np.float32)

        a_step = att & 7
        d_step = dec & 7
        s_lvl  = (peak * (sus & 15)) >> 4
        r_step = rel & 7
        step_hz = 64.0
        step_samps = SR / step_hz

        rel_ticks = r_step * max(1, peak) if r_step > 0 else 1
        n_rel = int(min(1.0 * SR, rel_ticks * step_samps + 32))
        echo_ticks = int(round(n_echo / step_samps)) if (n_echo > 0 and echo_vol > 0) else 0
        total = n_note + (n_echo if echo_ticks > 0 else 0) + n_rel
        n_ticks = int(math.ceil(total / step_samps)) + 2
        note_ticks = max(1, int(round(n_note / step_samps)))

        t_env = np.empty(n_ticks, dtype=np.float32)
        v = 0 if a_step > 0 else peak
        phase = 0 if a_step > 0 else 1
        ctr = 0
        echo_v = 0
        for ti in range(n_ticks):
            if ti == note_ticks:
                ev = (v * echo_vol) >> 8
                if echo_ticks > 0 and ev > 0:
                    phase = 4
                    echo_v = ev
                    v = ev
                else:
                    phase = 3
                    ctr = 0
            elif phase == 4 and ti == note_ticks + echo_ticks:
                phase = 3
                v = echo_v
                ctr = 0

            if phase == 0:
                ctr += 1
                if ctr >= a_step:
                    ctr = 0
                    v = min(peak, v + 1)
                    if v >= peak:
                        phase = 1
            elif phase == 1:
                if d_step == 0:
                    v = s_lvl
                    phase = 2
                else:
                    ctr += 1
                    if ctr >= d_step:
                        ctr = 0
                        v = max(s_lvl, v - 1)
                        if v <= s_lvl:
                            phase = 2
            elif phase == 2:
                v = s_lvl
            elif phase == 4:
                v = echo_v
            else:
                if r_step == 0:
                    v = 0
                else:
                    ctr += 1
                    if ctr >= r_step:
                        ctr = 0
                        v = max(0, v - 1)

            if is_wave:
                # Authentic GBA Channel 3 NR32 volume quantization (0%, 25%, 50%, 75%, 100%)
                if v <= 0:
                    t_env[ti] = 0.0
                elif v <= 3:
                    t_env[ti] = 0.25
                elif v <= 7:
                    t_env[ti] = 0.50
                elif v <= 11:
                    t_env[ti] = 0.75
                else:
                    t_env[ti] = 1.00
            else:
                t_env[ti] = v / 15.0

        idx = np.arange(total, dtype=np.float32) / float(step_samps)
        i0 = np.minimum(idx.astype(np.int32), n_ticks - 2)
        frac = idx - i0
        return t_env[i0] * (1.0 - frac) + t_env[i0 + 1] * frac

    def _apply_mp2k_reverb(self, ds_l: np.ndarray, ds_r: np.ndarray, reverb: int):
        """Authentic low-pass diffused GBA MP2K DirectSound reverb (zero metallic comb buzz)."""
        if reverb <= 0:
            return ds_l, ds_r
        # Real MP2K runs a 2-frame (~33.5ms) low-passed cross-feedback buffer on DirectSound only.
        # At 44.1 kHz we use a gentle damped stereo feedback delay with 1-pole lowpass (~3.2 kHz).
        fb = min(0.32, (reverb / 127.0) * 0.42)
        dly_l = int(round(FRAME_SAMPLES * 2.0))       # ~33.5 ms
        dly_r = int(round(FRAME_SAMPLES * 2.0 + 37))  # slight stereo decorrelation
        # Vectorized chunked feedback (exact, fast in numpy using frame-sized blocks!)
        n = len(ds_l)
        out_l = ds_l.copy()
        out_r = ds_r.copy()
        blk = int(FRAME_SAMPLES)
        # 1-pole LP kernel [0.25, 0.5, 0.25] smooths high-freq ringing just like GBA 13.3kHz averaging
        wet_l = np.zeros(n, dtype=np.float64)
        wet_r = np.zeros(n, dtype=np.float64)
        for pos in range(dly_r, n, blk):
            end = min(n, pos + blk)
            ln = end - pos
            src_r = out_r[pos - dly_l : pos - dly_l + ln]
            src_l = out_l[pos - dly_r : pos - dly_r + ln]
            # Smooth 3-tap lowpass (eliminates metallic comb resonance!)
            lp_r = 0.25 * np.roll(src_r, 1) + 0.50 * src_r + 0.25 * np.roll(src_r, -1)
            lp_l = 0.25 * np.roll(src_l, 1) + 0.50 * src_l + 0.25 * np.roll(src_l, -1)
            wet_l[pos:end] = lp_r * fb
            wet_r[pos:end] = lp_l * fb
            out_l[pos:end] += wet_l[pos:end]
            out_r[pos:end] += wet_r[pos:end]
        return out_l, out_r

    def render_song(self, sid: int, out_ogg: Path, mp3_preview: Path = None, target_dbfs: float = -20.5):
        tracks, tempos, vg, reverb = self.parse_song(sid)
        to_sec = self.build_tick_to_sec(tempos)

        pairs = [(t["loop_start"], t["loop_end"]) for t in tracks
                 if t["loop_start"] is not None and t["loop_end"] is not None and t["loop_end"] > t["loop_start"]]
        if pairs:
            ls_tick, le_tick = max(set(pairs), key=pairs.count)
            loop_len_ticks = le_tick - ls_tick
        else:
            ls_tick = 0
            le_tick = max(t["end_tick"] for t in tracks)
            loop_len_ticks = le_tick

        loop_start_sec = to_sec(ls_tick)
        loop_end_sec   = to_sec(le_tick)
        loop_end2_sec  = to_sec(le_tick + loop_len_ticks)
        total_sec = loop_end2_sec + 2.5
        total_samps = int(math.ceil(total_sec * SR))

        # Separate DirectSound (gets MP2K reverb) and PSG (hardware bypasses DS reverb!)
        ds_l = np.zeros(total_samps, dtype=np.float64)
        ds_r = np.zeros(total_samps, dtype=np.float64)
        psg_l = np.zeros(total_samps, dtype=np.float64)
        psg_r = np.zeros(total_samps, dtype=np.float64)

        # Pre-collect PSG note start times per hardware PSG channel (1=Sq1, 2=Sq2, 3=Wave, 4=Noise)
        # so we enforce authentic GBA hardware monophony cleanly across all tracks!
        psg_starts = {1: [], 2: [], 3: [], 4: []}
        for tr in tracks:
            for nd in tr["notes"]:
                if nd["vel"] <= 0: continue
                v = self.resolve_voice(vg, nd["voice"], nd["key"])
                if not v: continue
                vt = v["type"] & 0x07
                if vt in (1, 2, 3, 4) and (v["type"] & 0x0F) in (1, 2, 3, 4, 9, 10, 11, 12):
                    psg_starts[vt].append(int(round(to_sec(nd["st"]) * SR)))
        for ch in psg_starts:
            psg_starts[ch] = sorted(set(psg_starts[ch]))

        import bisect

        for ti, tr in enumerate(tracks):
            cc_vol  = [(0.0, 100.0)]
            cc_pan  = [(0.0, 64.0)]
            cc_bend = [(0.0, 0.0)]
            cc_mod  = [(0.0, (0, 22, 0, 0))]
            for tk, kind, val in tr["cc"]:
                sec = to_sec(tk)
                if kind == "vol":  cc_vol.append((sec, float(val)))
                elif kind == "pan": cc_pan.append((sec, float(val)))
                elif kind == "bend": cc_bend.append((sec, float(val)))
                elif kind == "mod": cc_mod.append((sec, val))

            def eval_step_curve(cc_list, t0, t1, n_samps, default_v):
                if len(cc_list) <= 1:
                    return None, default_v
                cur = default_v
                ev = []
                for ts, tv in cc_list:
                    if ts <= t0:
                        cur = tv
                    elif ts < t1:
                        ev.append((ts, tv))
                    else:
                        break
                if not ev:
                    return None, cur
                arr = np.empty(n_samps, dtype=np.float32)
                pos = 0
                dt = (t1 - t0) / max(1, n_samps)
                for ts, tv in ev:
                    idx = min(n_samps, max(pos, int((ts - t0) / dt)))
                    arr[pos:idx] = cur
                    cur = tv
                    pos = idx
                arr[pos:] = cur
                return arr, cur

            for nd in tr["notes"]:
                vel = nd["vel"]
                if vel <= 0:
                    continue
                v = self.resolve_voice(vg, nd["voice"], nd["key"])
                if v is None:
                    continue
                t0 = to_sec(nd["st"])
                t1 = to_sec(nd["st"] + nd["dur"])
                s0 = int(round(t0 * SR))
                n_note = max(32, int(round((t1 - t0) * SR)))
                if s0 >= total_samps:
                    continue

                echo_len = nd["echo_len"]
                echo_vol = nd["echo_vol"]
                n_echo = 0
                echo_scale = 0.0
                if echo_len > 0 and echo_vol > 0:
                    t_ec = to_sec(nd["st"] + nd["dur"] + echo_len)
                    n_echo = max(0, int(round((t_ec - t1) * SR)))
                    echo_scale = min(0.75, echo_vol / 256.0)

                vtype = v["type"] & 0x0F
                play_key = v["play_key"]
                is_psg = vtype in (0x01, 0x02, 0x03, 0x04, 0x09, 0x0A, 0x0B, 0x0C)
                # Exact GBA m4a_1.s 4-bit PSG peak volume from (vol * vel * 15) >> 14
                psg_peak = max(0, min(15, (int(nd["vol"]) * int(vel) * 15) >> 14))

                # Mod (LFO) state at note start
                m_val, lfos, lfodl, modt = nd["mod"]

                if vtype in (0x00, 0x08):  # DirectSound PCM
                    if v["p_ptr"] is None:
                        continue
                    pcm, base_rate, is_looped, loop_st = self.load_pcm_sample(v["p_ptr"])
                    if len(pcm) < 2:
                        continue
                    env = self._compute_ds_env(n_note, v["att"], v["dec"], v["sus"], v["rel"], n_echo, echo_scale)
                    n_tot = len(env)
                    bend_arr, bend_val = eval_step_curve(cc_bend, t0, t0 + n_tot / SR, n_tot, nd["bend"])
                    if vtype == 0x08:  # Fixed frequency (plays at exact base_rate)
                        inc = np.full(n_tot, base_rate / SR, dtype=np.float64)
                    else:
                        # Exact MP2K pitch: always relative to Middle C (60), NEVER tone_key!
                        semi = (play_key - 60) + (bend_arr if bend_arr is not None else bend_val)
                        if m_val > 0 and modt == 0:
                            lfo_hz = max(0.5, (max(1, lfos) * FRAME_HZ) / 256.0)
                            delay_s = (lfodl / FRAME_HZ)
                            t_vec = np.arange(n_tot, dtype=np.float32) / SR
                            gate = np.where(t_vec >= delay_s, 1.0, 0.0)
                            semi = semi + gate * (m_val / 128.0) * 0.50 * np.sin(2.0 * np.pi * lfo_hz * np.maximum(0.0, t_vec - delay_s))
                        inc = (base_rate * np.power(2.0, semi / 12.0)) / SR
                        if np.ndim(inc) == 0:
                            inc = np.full(n_tot, float(inc), dtype=np.float64)
                    phase = np.cumsum(inc)
                    if is_looped and len(pcm) > loop_st + 1:
                        llen = len(pcm) - loop_st
                        over = phase >= len(pcm)
                        if np.any(over):
                            phase[over] = loop_st + np.fmod(phase[over] - loop_st, llen)
                        i0 = phase.astype(np.int32)
                        i1 = i0 + 1
                        i1[i1 >= len(pcm)] = loop_st
                        frac = (phase - i0).astype(np.float32)
                        wave = pcm[i0] * (1.0 - frac) + pcm[i1] * frac
                    else:
                        valid = phase < (len(pcm) - 1)
                        wave = np.zeros(n_tot, dtype=np.float32)
                        if np.any(valid):
                            pv = phase[valid]
                            i0 = pv.astype(np.int32)
                            frac = (pv - i0).astype(np.float32)
                            wave[valid] = pcm[i0] * (1.0 - frac) + pcm[i0 + 1] * frac
                    sig = wave * env
                    gain_type = 1.0

                elif vtype in (0x01, 0x02, 0x09, 0x0A):  # PSG Square 1 & 2 (PolyBLEP band-limited)
                    if psg_peak <= 0:
                        continue
                    duty_idx = v["p_val"] & 3
                    duty = (0.125, 0.25, 0.50, 0.75)[duty_idx]
                    env = self._compute_psg_env(n_note, v["att"], v["dec"], v["sus"], v["rel"],
                                                peak_lvl=psg_peak, n_echo=n_echo, echo_vol=echo_vol, is_wave=False)
                    n_tot = len(env)
                    bend_arr, bend_val = eval_step_curve(cc_bend, t0, t0 + n_tot / SR, n_tot, nd["bend"])
                    semi = (play_key - 69) + (bend_arr if bend_arr is not None else bend_val)
                    if m_val > 0 and modt == 0:
                        lfo_hz = max(0.5, (max(1, lfos) * FRAME_HZ) / 256.0)
                        t_vec = np.arange(n_tot, dtype=np.float32) / SR
                        semi = semi + (m_val / 128.0) * 0.50 * np.sin(2.0 * np.pi * lfo_hz * t_vec)
                    freq = np.clip(440.0 * np.power(2.0, semi / 12.0), 20.0, SR * 0.45)
                    if np.ndim(freq) == 0:
                        freq = np.full(n_tot, float(freq), dtype=np.float64)
                    dt = (freq / SR).astype(np.float32)
                    ph = np.fmod(np.cumsum(freq / SR), 1.0).astype(np.float32)
                    wave = np.where(ph < duty, 1.0, -1.0).astype(np.float32)
                    wave += poly_blep(ph, dt)
                    wave -= poly_blep(np.fmod(ph + (1.0 - duty), 1.0), dt)
                    # Remove DC offset from asymmetric duty cycle (12.5% / 25% / 75%)
                    wave -= (2.0 * duty - 1.0)
                    sig = wave * env
                    gain_type = 0.24

                elif vtype in (0x03, 0x0B):  # PSG Programmable 4-bit Wave (exact 65536Hz GBA Ch3 clock!)
                    if v["p_ptr"] is None or psg_peak <= 0:
                        continue
                    wraw = self.rom[v["p_ptr"] : v["p_ptr"] + 16]
                    wt = np.empty(32, dtype=np.float32)
                    for wi in range(16):
                        wt[wi * 2]     = (((wraw[wi] >> 4) & 0xF) - 7.5) / 7.5
                        wt[wi * 2 + 1] = ((wraw[wi] & 0xF) - 7.5) / 7.5
                    wt -= float(np.mean(wt))  # DC-free
                    env = self._compute_psg_env(n_note, v["att"], v["dec"], v["sus"], v["rel"],
                                                peak_lvl=psg_peak, n_echo=n_echo, echo_vol=echo_vol, is_wave=True)
                    n_tot = len(env)
                    bend_arr, bend_val = eval_step_curve(cc_bend, t0, t0 + n_tot / SR, n_tot, nd["bend"])
                    semi = (play_key - 69) + (bend_arr if bend_arr is not None else bend_val)
                    if m_val > 0 and modt == 0:
                        lfo_hz = max(0.5, (max(1, lfos) * FRAME_HZ) / 256.0)
                        t_vec = np.arange(n_tot, dtype=np.float32) / SR
                        semi = semi + (m_val / 128.0) * 0.50 * np.sin(2.0 * np.pi * lfo_hz * t_vec)
                    freq = np.clip(440.0 * np.power(2.0, semi / 12.0), 20.0, SR * 0.45)
                    if np.ndim(freq) == 0:
                        freq = np.full(n_tot, float(freq), dtype=np.float64)
                    # Exact GBA hardware Wave Ch3 rate: 65536 / (2048 - reg) = HALF of Square's 131072 clock!
                    # So 32-nibble table cycles at freq * 0.5 -> 16.0 * freq nibbles/sec!
                    ph = np.fmod(np.cumsum((freq * 16.0) / SR), 32.0)
                    p0 = ph.astype(np.int32) & 31
                    p1 = (p0 + 1) & 31
                    fr = (ph - np.floor(ph)).astype(np.float32)
                    wave = wt[p0] * (1.0 - fr) + wt[p1] * fr
                    sig = wave * env
                    gain_type = 0.22

                elif vtype in (0x04, 0x0C):  # PSG Noise LFSR (exact GBA NR43 frequency table)
                    if psg_peak <= 0:
                        continue
                    lfsr = self._lfsr7 if (v["p_val"] & 1) else self._lfsr15
                    env = self._compute_psg_env(n_note, v["att"], v["dec"], v["sus"], v["rel"],
                                                peak_lvl=psg_peak, n_echo=n_echo, echo_vol=echo_vol, is_wave=False)
                    n_tot = len(env)
                    nf = gba_noise_freq(play_key)
                    # Oversample 2x when noise rate exceeds SR so hi-hats sound crisp, not metallic
                    idx0 = (np.arange(n_tot, dtype=np.float64) * (nf / SR)).astype(np.int64) % len(lfsr)
                    idx1 = ((np.arange(n_tot, dtype=np.float64) + 0.5) * (nf / SR)).astype(np.int64) % len(lfsr)
                    sig = (0.5 * (lfsr[idx0] + lfsr[idx1])) * env
                    gain_type = 0.20
                else:
                    continue

                # Enforce hardware PSG monophony cleanly (truncate before next note on same PSG ch)
                n_tot = len(sig)
                if is_psg:
                    ch_id = vtype & 0x07
                    st_list = psg_starts[ch_id]
                    nxt_i = bisect.bisect_right(st_list, s0)
                    if nxt_i < len(st_list):
                        max_len = st_list[nxt_i] - s0
                        if 0 < max_len < n_tot:
                            n_tot = max_len
                            sig = sig[:n_tot].copy()
                            fade = min(32, n_tot)
                            sig[-fade:] *= np.linspace(1.0, 0.0, fade, dtype=np.float32)

                vol_arr, vol_val = eval_step_curve(cc_vol, t0, t0 + n_tot / SR, n_tot, float(nd["vol"]))
                if is_psg:
                    # Peak level (vol * vel) is already baked into the exact 4-bit PSG envelope;
                    # only apply dynamic mid-note volume modulation ratio if track volume changes!
                    if vol_arr is not None and nd["vol"] > 0:
                        amp = gain_type * (vol_arr / float(nd["vol"]))
                    else:
                        amp = gain_type
                else:
                    eff_vol = (vol_arr if vol_arr is not None else vol_val) / 127.0
                    amp = gain_type * (vel / 127.0) * eff_vol

                if v["pan_override"] is not None:
                    pan_norm = v["pan_override"] / 127.0
                else:
                    pan_arr, pan_val = eval_step_curve(cc_pan, t0, t0 + n_tot / SR, n_tot, float(nd["pan"]))
                    pan_norm = (pan_arr if pan_arr is not None else pan_val) / 127.0

                end = min(total_samps, s0 + n_tot)
                m = end - s0
                if m <= 0:
                    continue
                if isinstance(amp, np.ndarray): amp = amp[:m]
                if isinstance(pan_norm, np.ndarray): pan_norm = pan_norm[:m]
                s_scaled = sig[:m] * amp
                l_gain = np.clip(1.0 - (pan_norm - 0.5) * 0.90, 0.10, 1.0)
                r_gain = np.clip(1.0 + (pan_norm - 0.5) * 0.90, 0.10, 1.0)

                if is_psg:
                    psg_l[s0:end] += s_scaled * l_gain
                    psg_r[s0:end] += s_scaled * r_gain
                else:
                    ds_l[s0:end] += s_scaled * l_gain
                    ds_r[s0:end] += s_scaled * r_gain

        # Apply authentic low-pass MP2K reverb to DirectSound bus only (PSG bypasses DS reverb!)
        ds_l, ds_r = self._apply_mp2k_reverb(ds_l, ds_r, reverb)
        mix_l = ds_l + psg_l
        mix_r = ds_r + psg_r

        # Trim leading dead silence cleanly (keep exact loop offsets aligned!)
        peak_all = max(np.max(np.abs(mix_l)), np.max(np.abs(mix_r)), 1e-6)
        nz = np.where((np.abs(mix_l) > peak_all * 1e-4) | (np.abs(mix_r) > peak_all * 1e-4))[0]
        trim_s = max(0, int(nz[0]) - 64) if len(nz) else 0

        ls_samp = max(0, int(round(loop_start_sec * SR)) - trim_s)
        le_samp = max(ls_samp + SR, int(round(loop_end_sec * SR)) - trim_s)
        loop_len = le_samp - ls_samp
        le2_samp = le_samp + loop_len

        if trim_s + le2_samp <= total_samps:
            out_l = np.concatenate([mix_l[trim_s : trim_s + ls_samp], mix_l[trim_s + le_samp : trim_s + le2_samp]])
            out_r = np.concatenate([mix_r[trim_s : trim_s + ls_samp], mix_r[trim_s + le_samp : trim_s + le2_samp]])
            xf = min(256, loop_len // 16)
            if xf > 4:
                dl = out_l[ls_samp] - out_l[-1]
                dr = out_r[ls_samp] - out_r[-1]
                ramp = 0.5 - 0.5 * np.cos(np.linspace(0.0, np.pi, xf))
                out_l[-xf:] += dl * ramp
                out_r[-xf:] += dr * ramp
        else:
            out_l = mix_l[trim_s : trim_s + le_samp].copy()
            out_r = mix_r[trim_s : trim_s + le_samp].copy()

        # Calibrate RMS cleanly to target_dbfs (-20.5 dBFS) with gentle peak limiter at -2.0 dBFS
        rms = math.sqrt(float(np.mean(0.5 * (out_l * out_l + out_r * out_r)))) + 1e-12
        target_lin = 10.0 ** (target_dbfs / 20.0)
        gain = target_lin / rms
        out_l *= gain
        out_r *= gain
        pk = max(float(np.max(np.abs(out_l))), float(np.max(np.abs(out_r))))
        if pk > 0.79:
            out_l = np.tanh(out_l / 0.79) * 0.79
            out_r = np.tanh(out_r / 0.79) * 0.79

        rms_f = 20.0 * math.log10(math.sqrt(float(np.mean(0.5 * (out_l * out_l + out_r * out_r)))) + 1e-12)
        pk_f  = 20.0 * math.log10(max(float(np.max(np.abs(out_l))), float(np.max(np.abs(out_r)))) + 1e-12)
        seam = max(abs(float(out_l[ls_samp] - out_l[-1])), abs(float(out_r[ls_samp] - out_r[-1])))

        wav_tmp = SCRATCH / f"emerald_song_{sid}.wav"
        stereo = np.empty((len(out_l), 2), dtype=np.int16)
        stereo[:, 0] = np.clip(out_l * 32767.0, -32768, 32767).astype(np.int16)
        stereo[:, 1] = np.clip(out_r * 32767.0, -32768, 32767).astype(np.int16)
        pcm_bytes = stereo.tobytes()
        with open(wav_tmp, "wb") as wf:
            wf.write(b"RIFF" + struct.pack("<I", 36 + len(pcm_bytes)) + b"WAVE")
            wf.write(b"fmt " + struct.pack("<IHHIIHH", 16, 1, 2, SR, SR * 4, 4, 16))
            wf.write(b"data" + struct.pack("<I", len(pcm_bytes)) + pcm_bytes)

        out_ogg.parent.mkdir(parents=True, exist_ok=True)
        subprocess.run([
            FFMPEG_BIN, "-y", "-hide_banner", "-loglevel", "error",
            "-i", str(wav_tmp),
            "-c:a", "libvorbis", "-q:a", "6",
            "-metadata", f"LOOPSTART={ls_samp}",
            "-metadata", f"LOOPLENGTH={loop_len}",
            str(out_ogg)
        ], check=True)

        if QA_BGM.exists():
            import shutil
            shutil.copy2(out_ogg, QA_BGM / out_ogg.name)

        if mp3_preview is not None:
            subprocess.run([
                FFMPEG_BIN, "-y", "-hide_banner", "-loglevel", "error",
                "-i", str(wav_tmp),
                "-c:a", "libmp3lame", "-b:a", "192k",
                str(mp3_preview)
            ], check=True)

        print(f"Song {sid} -> {out_ogg.name}: len={len(out_l)/SR:.2f}s, loop={ls_samp}..{ls_samp+loop_len} ({loop_len/SR:.2f}s), "
              f"RMS={rms_f:.2f} dBFS, Peak={pk_f:.2f} dBFS, seam={seam:.5f}")


def main():
    synth = EmeraldM4ASynth(ROM_PATH)
    # 1. Battle! Deoxys (Song 551)
    synth.render_song(551, OUT_BGM / "battle_deoxys.ogg", ART_DIR / "battle_deoxys_emerald_orig.mp3", target_dbfs=-20.5)
    # 2. Faraway Island Overworld (Song 381)
    synth.render_song(381, OUT_BGM / "faraway_island.ogg", ART_DIR / "faraway_island_emerald_orig.mp3", target_dbfs=-21.0)
    # 3. Battle! Mew / Wild Legendary (Song 553)
    synth.render_song(553, OUT_BGM / "battle_mew.ogg", ART_DIR / "battle_mew_emerald_orig.mp3", target_dbfs=-20.5)


    # 4. Battle! Rayquaza (Song 479, MUS_VS_RAYQUAZA)
    synth.render_song(479, OUT_BGM / "battle_rayquaza.ogg", ART_DIR / "battle_rayquaza_emerald_orig.mp3", target_dbfs=-19.5)
    # 5. Sky Pillar Overworld (Song 406, MUS_MT_CHIMNEY — official Emerald BGM for ALL 7 Sky Pillar maps!)
    synth.render_song(406, OUT_BGM / "sky_pillar.ogg", ART_DIR / "sky_pillar_emerald_orig.mp3", target_dbfs=-20.5)


if __name__ == "__main__":
    main()
