#!/usr/bin/env python3
"""
Project VITAnum - Authentic Nintendo DS SDAT / SWAR / SBNK / SSEQ Audio Engine
- Parses Pokémon Platinum's real pl_sound_data.sdat (read-only on originals!)
- Decodes DS SWAR (PCM8, PCM16, IMA-ADPCM) + PSG Pulse/Noise
- Renders SSEQ sequences using Platinum's REAL SBNK/SWAR samples to 16-bit stereo WAV
- Compiles Standard MIDI (.mid) -> Native Nintendo DS SSEQ (with JUMP loop points)
- Packs custom SSEQs into a sandbox copy of pl_sound_data.sdat
"""
import os
import struct
import math
import wave
import numpy as np

IMA_INDEX_TABLE = [-1, -1, -1, -1, 2, 4, 6, 8]
IMA_STEP_TABLE = [
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31,
    34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143,
    157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658,
    724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024,
    3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899,
    15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767
]


def decode_ima_adpcm(raw: bytes) -> np.ndarray:
    if len(raw) < 4:
        return np.zeros(0, dtype=np.float32)
    sample, idx, _ = struct.unpack_from('<hBB', raw, 0)
    idx = max(0, min(88, idx))
    body = raw[4:]
    out = np.empty(len(body) * 2, dtype=np.float32)
    o = 0
    for b in body:
        for nib in (b & 0x0F, (b >> 4) & 0x0F):
            step = IMA_STEP_TABLE[idx]
            diff = step >> 3
            if nib & 1: diff += step >> 2
            if nib & 2: diff += step >> 1
            if nib & 4: diff += step
            if nib & 8:
                sample -= diff
            else:
                sample += diff
            if sample > 32767: sample = 32767
            elif sample < -32768: sample = -32768
            idx += IMA_INDEX_TABLE[nib & 7]
            if idx < 0: idx = 0
            elif idx > 88: idx = 88
            out[o] = sample / 32768.0
            o += 1
    return out


class SWAV:
    def __init__(self, wave_type, loop, sr, loop_start, loop_len, pcm, tm=0):
        self.wave_type = wave_type
        self.loop = bool(loop)
        self.sr = sr
        self.tm = tm if tm > 0 else max(16, int(round(16756991.0 / max(100, sr))))
        self.loop_start = loop_start
        self.loop_len = loop_len
        self.pcm = pcm  # float32 [-1, 1]


class SDAT:
    def __init__(self, path: str):
        self.path = path
        with open(path, 'rb') as f:
            self.data = f.read()
        (self.symb_off, self.symb_sz,
         self.info_off, self.info_sz,
         self.fat_off, self.fat_sz,
         self.file_off, self.file_sz) = struct.unpack_from('<8I', self.data, 0x10)
        self.seq_names = self._read_symb_list(0)
        self.bank_names = self._read_symb_list(2)
        self.wave_names = self._read_symb_list(3)
        self._swar_cache = {}
        self._sbnk_cache = {}

    def _read_str(self, off):
        end = self.data.index(b'\x00', off)
        return self.data[off:end].decode('ascii', errors='replace')

    def _read_symb_list(self, which):
        rec_off = struct.unpack_from('<I', self.data, self.symb_off + 8 + which * 4)[0]
        cnt = struct.unpack_from('<I', self.data, self.symb_off + rec_off)[0]
        out = []
        for i in range(cnt):
            so = struct.unpack_from('<I', self.data, self.symb_off + rec_off + 4 + i * 4)[0]
            out.append(self._read_str(self.symb_off + so) if so else None)
        return out

    def get_fat(self, fid):
        return struct.unpack_from('<II', self.data, self.fat_off + 12 + fid * 16)

    def get_file(self, fid):
        off, sz = self.get_fat(fid)
        return self.data[off:off + sz]

    def get_seq_info(self, seq_id):
        list_off = struct.unpack_from('<I', self.data, self.info_off + 8)[0]
        eo = struct.unpack_from('<I', self.data, self.info_off + list_off + 4 + seq_id * 4)[0]
        if not eo:
            return None
        fid, unk, bank_id, vol, cpr, ppr, ply = struct.unpack_from('<HHHBBBB', self.data, self.info_off + eo)
        return {'fid': fid, 'bank_id': bank_id, 'vol': vol, 'cpr': cpr, 'ppr': ppr, 'ply': ply,
                'name': self.seq_names[seq_id] if seq_id < len(self.seq_names) else f'SEQ_{seq_id}'}

    def get_bank_info(self, bank_id):
        list_off = struct.unpack_from('<I', self.data, self.info_off + 8 + 8)[0]
        eo = struct.unpack_from('<I', self.data, self.info_off + list_off + 4 + bank_id * 4)[0]
        if not eo:
            return None
        fid, unk, w0, w1, w2, w3 = struct.unpack_from('<HHHHHH', self.data, self.info_off + eo)
        return {'fid': fid, 'waves': [w0, w1, w2, w3],
                'name': self.bank_names[bank_id] if bank_id < len(self.bank_names) else f'BANK_{bank_id}'}

    def get_wave_info(self, wave_id):
        list_off = struct.unpack_from('<I', self.data, self.info_off + 8 + 12)[0]
        eo = struct.unpack_from('<I', self.data, self.info_off + list_off + 4 + wave_id * 4)[0]
        if not eo:
            return None
        fid, unk = struct.unpack_from('<HH', self.data, self.info_off + eo)
        return {'fid': fid, 'name': self.wave_names[wave_id] if wave_id < len(self.wave_names) else f'WAVE_{wave_id}'}

    def load_swar(self, wave_id):
        if wave_id == 0xFFFF:
            return []
        if wave_id in self._swar_cache:
            return self._swar_cache[wave_id]
        wi = self.get_wave_info(wave_id)
        if not wi:
            return []
        buf = self.get_file(wi['fid'])
        cnt = struct.unpack_from('<I', buf, 0x38)[0]
        offs = struct.unpack_from(f'<{cnt}I', buf, 0x3C)
        swavs = []
        for idx, off in enumerate(offs):
            end = offs[idx + 1] if idx + 1 < cnt else len(buf)
            wtype, loop, sr, tm, lp_off, non_lp = struct.unpack_from('<BBHHHI', buf, off)
            raw = buf[off + 12:end]
            if wtype == 0:  # PCM8
                pcm = np.frombuffer(raw, dtype=np.int8).astype(np.float32) / 128.0
                ls = lp_off * 4
                ll = non_lp * 4
            elif wtype == 1:  # PCM16
                raw_aligned = raw[:len(raw) & ~1]
                pcm = np.frombuffer(raw_aligned, dtype='<i2').astype(np.float32) / 32768.0
                ls = lp_off * 2
                ll = non_lp * 2
            elif wtype == 2:  # IMA-ADPCM
                pcm = decode_ima_adpcm(raw)
                ls = max(0, (lp_off - 1) * 8) if lp_off > 0 else 0
                ll = non_lp * 8
            else:
                pcm = np.zeros(0, dtype=np.float32)
                ls = ll = 0
            if ls + ll > len(pcm):
                ll = max(0, len(pcm) - ls)
            swavs.append(SWAV(wtype, loop, sr, ls, ll, pcm, tm=tm))
        self._swar_cache[wave_id] = swavs
        return swavs

    def load_bank(self, bank_id):
        if bank_id in self._sbnk_cache:
            return self._sbnk_cache[bank_id]
        bi = self.get_bank_info(bank_id)
        buf = self.get_file(bi['fid'])
        swars = [self.load_swar(w) for w in bi['waves']]
        cnt = struct.unpack_from('<I', buf, 0x38)[0]
        progs = []
        for i in range(cnt):
            rec = struct.unpack_from('<I', buf, 0x3C + i * 4)[0]
            ft = rec & 0xFF
            off = (rec >> 8) & 0xFFFF
            if ft == 0:
                progs.append(None)
            elif ft in (1, 2, 3, 4):
                p = self._parse_note_param(buf, off, ft)
                progs.append({'type': ft, 'param': p})
            elif ft == 16:  # DRUM_SET
                lo, hi = buf[off], buf[off + 1]
                items = {}
                cur = off + 2
                for k in range(lo, hi + 1):
                    sub_t = buf[cur]
                    items[k] = self._parse_note_param(buf, cur + 2, sub_t)
                    cur += 12
                progs.append({'type': 16, 'lo': lo, 'hi': hi, 'items': items})
            elif ft == 17:  # KEY_SPLIT
                splits = []
                for s in range(8):
                    v = buf[off + s]
                    if v == 0:
                        break
                    splits.append(v)
                    if v == 127:
                        break
                items = []
                cur = off + 8
                for s in splits:
                    sub_t = buf[cur]
                    items.append((s, self._parse_note_param(buf, cur + 2, sub_t)))
                    cur += 12
                progs.append({'type': 17, 'items': items})
            else:
                progs.append(None)
        res = {'info': bi, 'swars': swars, 'progs': progs}
        self._sbnk_cache[bank_id] = res
        return res

    @staticmethod
    def _parse_note_param(buf, off, ft):
        swav, swar, root, atk, dec, sus, rel, pan = struct.unpack_from('<HHBBBBBB', buf, off)
        return {'ft': ft, 'swav': swav, 'swar': swar, 'root': root,
                'atk': atk, 'dec': dec, 'sus': sus, 'rel': rel, 'pan': pan}


def resolve_instrument(bank, prog_idx, key):
    progs = bank['progs']
    if prog_idx < 0 or prog_idx >= len(progs) or progs[prog_idx] is None:
        return None
    inst = progs[prog_idx]
    t = inst['type']
    if t in (1, 2, 3, 4):
        return inst['param']
    elif t == 16:  # DRUM_SET
        return inst['items'].get(key)
    elif t == 17:  # KEY_SPLIT
        for hi, param in inst['items']:
            if key <= hi:
                return param
        return inst['items'][-1][1] if inst['items'] else None
    return None


def ds_adsr_to_sec(val, kind):
    """Approximate Nintendo DS Nitro Sound ADSR table to seconds."""
    if kind == 'atk':
        if val >= 127: return 0.002
        if val <= 0: return 2.0
        # Exponential mapping: 127=instant, 110=~0.03s, 90=~0.18s, 70=~0.6s
        return max(0.002, 0.002 * (1.075 ** (127 - val)))
    elif kind == 'dec':
        if val >= 127: return 0.005
        # In DS, higher decay value = faster decay (127=instant, 120=~0.15s, 100=~0.8s, 60=~3s)
        return max(0.01, 0.015 * (1.06 ** (127 - val)))
    elif kind == 'rel':
        if val >= 127: return 0.008
        return max(0.01, 0.012 * (1.065 ** (127 - val)))
    return 0.05


def parse_sseq_to_events(sseq_bytes: bytes, max_ticks: int = 48 * 300):
    """
    Accurate Nitro SSEQ interpreter -> list of note events + tempo changes.
    Ticks are in DS SSEQ ticks (48 ticks per quarter note).
    """
    base = struct.unpack_from('<I', sseq_bytes, 0x18)[0]
    body = sseq_bytes[base:]

    def read_vlq(pos):
        val = 0
        while pos < len(body):
            b = body[pos]
            pos += 1
            val = (val << 7) | (b & 0x7F)
            if not (b & 0x80):
                break
        return val, pos

    # Track state
    tracks = {
        0: {
            'pc': 0, 'wait': 0, 'active': True, 'call_stack': [], 'loop_stack': [],
            'prog': 0, 'vol': 127, 'expr': 127, 'pan': 64, 'transpose': 0,
            'pitch_bend': 0, 'bend_range': 2, 'note_wait': False, 'tie': False,
            'prio': 64, 'mod_depth': 0, 'mod_speed': 16, 'mod_delay': 0,
            'atk_ov': None, 'dec_ov': None, 'sus_ov': None, 'rel_ov': None,
            'porta_time': 0,
        }
    }

    def clone_track(src_id, pc):
        return {
            'pc': pc, 'wait': 0, 'active': True, 'call_stack': [], 'loop_stack': [],
            'prog': 0, 'vol': 127, 'expr': 127, 'pan': 64, 'transpose': 0,
            'pitch_bend': 0, 'bend_range': 2, 'note_wait': False, 'tie': False,
            'prio': 64, 'mod_depth': 0, 'mod_speed': 16, 'mod_delay': 0,
            'atk_ov': None, 'dec_ov': None, 'sus_ov': None, 'rel_ov': None,
            'porta_time': 0,
        }

    master_vol = 127
    tempo = 120
    tempo_events = [(0, 120)]
    notes = []  # (start_tick, dur_tick, track_id, prog, key, vel, vol, expr, pan, bend_semitones, adsr_ov)
    tick = 0

    def step_track(tid, tr):
        nonlocal master_vol, tempo
        guard = 0
        while tr['active'] and tr['wait'] == 0 and guard < 2000:
            guard += 1
            pc = tr['pc']
            if pc >= len(body):
                tr['active'] = False
                break
            op = body[pc]
            pc += 1
            if op < 0x80:
                vel = body[pc]; pc += 1
                dur, pc = read_vlq(pc)
                key = max(0, min(127, op + tr['transpose']))
                bend_semi = (tr['pitch_bend'] / 128.0) * tr['bend_range']
                notes.append((
                    tick, max(1, dur), tid, tr['prog'], key, vel,
                    (tr['vol'] * master_vol) / 127.0, tr['expr'], tr['pan'],
                    bend_semi, (tr['atk_ov'], tr['dec_ov'], tr['sus_ov'], tr['rel_ov'])
                ))
                if tr['note_wait']:
                    tr['wait'] = dur
            elif op == 0x80:  # REST
                dur, pc = read_vlq(pc)
                tr['wait'] = dur
            elif op == 0x81:  # PROG CHANGE
                val, pc = read_vlq(pc)
                tr['prog'] = val & 0x7FFF
            elif op == 0x93:  # OPEN_TRACK
                new_id = body[pc]
                addr = body[pc + 1] | (body[pc + 2] << 8) | (body[pc + 3] << 16)
                pc += 4
                tracks[new_id] = clone_track(tid, addr)
            elif op == 0x94:  # JUMP
                addr = body[pc] | (body[pc + 1] << 8) | (body[pc + 2] << 16)
                pc = addr
            elif op == 0x95:  # CALL
                addr = body[pc] | (body[pc + 1] << 8) | (body[pc + 2] << 16)
                pc += 3
                if len(tr['call_stack']) < 8:
                    tr['call_stack'].append(pc)
                    pc = addr
            elif op == 0xA0:  # RANDOM (skip opcode + min + max)
                sub = body[pc]; pc += 1
                # consume sub opcode's first arg if needed, plus 4 bytes
                if sub < 0x80: pc += 1
                pc += 4
            elif op == 0xA1:  # FROM VAR
                sub = body[pc]; pc += 1
                if sub < 0x80: pc += 1
                pc += 1
            elif op == 0xA2:  # IF (ignore conditional)
                pass
            elif op == 0xB0 <= op <= 0xBD:
                pc += 3
            elif op == 0xC0:  # PAN
                tr['pan'] = body[pc]; pc += 1
            elif op == 0xC1:  # VOL
                tr['vol'] = body[pc]; pc += 1
            elif op == 0xC2:  # MASTER VOL
                master_vol = body[pc]; pc += 1
            elif op == 0xC3:  # TRANSPOSE
                v = body[pc]; pc += 1
                tr['transpose'] = v - 256 if v >= 128 else v
            elif op == 0xC4:  # PITCH BEND
                v = body[pc]; pc += 1
                tr['pitch_bend'] = v - 256 if v >= 128 else v
            elif op == 0xC5:  # BEND RANGE
                tr['bend_range'] = body[pc]; pc += 1
            elif op == 0xC6:  # PRIO
                tr['prio'] = body[pc]; pc += 1
            elif op == 0xC7:  # NOTE WAIT
                tr['note_wait'] = bool(body[pc]); pc += 1
            elif op == 0xC8:  # TIE
                tr['tie'] = bool(body[pc]); pc += 1
            elif op == 0xC9:  # PORTA KEY
                pc += 1
            elif op == 0xCA:  # MOD DEPTH
                tr['mod_depth'] = body[pc]; pc += 1
            elif op == 0xCB:  # MOD SPEED
                tr['mod_speed'] = body[pc]; pc += 1
            elif op == 0xCC:  # MOD TYPE
                pc += 1
            elif op == 0xCD:  # MOD RANGE
                pc += 1
            elif op == 0xCE:  # PORTA ON/OFF
                pc += 1
            elif op == 0xCF:  # PORTA TIME
                tr['porta_time'] = body[pc]; pc += 1
            elif op == 0xD0:  # ATTACK
                tr['atk_ov'] = body[pc]; pc += 1
            elif op == 0xD1:  # DECAY
                tr['dec_ov'] = body[pc]; pc += 1
            elif op == 0xD2:  # SUSTAIN
                tr['sus_ov'] = body[pc]; pc += 1
            elif op == 0xD3:  # RELEASE
                tr['rel_ov'] = body[pc]; pc += 1
            elif op == 0xD4:  # LOOP START
                cnt = body[pc]; pc += 1
                tr['loop_stack'].append([pc, cnt])
            elif op == 0xD5:  # EXPRESSION
                tr['expr'] = body[pc]; pc += 1
            elif op == 0xD6:  # PRINT VAR
                pc += 1
            elif op == 0xE0:  # MOD DELAY
                tr['mod_delay'] = struct.unpack_from('<H', body, pc)[0]; pc += 2
            elif op == 0xE1:  # TEMPO
                tempo = struct.unpack_from('<H', body, pc)[0]; pc += 2
                if tempo < 10: tempo = 120
                tempo_events.append((tick, tempo))
            elif op == 0xE3:  # SWEEP PITCH
                pc += 2
            elif op == 0xFC:  # LOOP END
                if tr['loop_stack']:
                    lp_addr, cnt = tr['loop_stack'][-1]
                    if cnt == 0:
                        pc = lp_addr  # infinite
                    elif cnt > 1:
                        tr['loop_stack'][-1][1] = cnt - 1
                        pc = lp_addr
                    else:
                        tr['loop_stack'].pop()
            elif op == 0xFD:  # RETURN
                if tr['call_stack']:
                    pc = tr['call_stack'].pop()
            elif op == 0xFE:  # ALLOC TRACKS
                pc += 2
            elif op == 0xFF:  # FIN
                tr['active'] = False
                break
            else:
                # Unknown opcode safety
                if 0xB0 <= op <= 0xBD:
                    pc += 3
            tr['pc'] = pc

    while tick < max_ticks:
        any_active = False
        # Step ALL active tracks with wait == 0, including newly opened tracks on the same tick!
        progressed = True
        while progressed:
            progressed = False
            for tid in sorted(list(tracks.keys())):
                tr = tracks[tid]
                if tr['active']:
                    any_active = True
                    if tr['wait'] == 0:
                        progressed = True
                        step_track(tid, tr)
        if not any_active:
            break
        # Find min positive wait across active tracks
        waits = [tr['wait'] for tr in tracks.values() if tr['active'] and tr['wait'] > 0]
        if not waits:
            break
        dt = min(waits)
        tick += dt
        for tr in tracks.values():
            if tr['active'] and tr['wait'] > 0:
                tr['wait'] -= dt

    return notes, tempo_events


def render_events_to_stereo(bank, notes, tempo_events, seq_vol=100, sr=32768, max_sec=25.0):
    """Render note events through Platinum's real SBNK/SWAR samples."""
    # Build tick -> seconds map (48 ticks per quarter note)
    tempo_events = sorted(tempo_events, key=lambda x: x[0])
    # Deduplicate same-tick tempos (keep last)
    clean_t = []
    for tk, bpm in tempo_events:
        if clean_t and clean_t[-1][0] == tk:
            clean_t[-1] = (tk, bpm)
        else:
            clean_t.append((tk, bpm))
    if not clean_t or clean_t[0][0] != 0:
        clean_t.insert(0, (0, 120))

    t_ticks = [x[0] for x in clean_t]
    t_bpms = [x[1] for x in clean_t]
    t_secs = [0.0]
    for i in range(1, len(clean_t)):
        dt = t_ticks[i] - t_ticks[i - 1]
        t_secs.append(t_secs[-1] + (dt / 48.0) * (60.0 / t_bpms[i - 1]))

    def tick_to_sec(tk):
        # binary search
        lo, hi = 0, len(t_ticks) - 1
        while lo < hi:
            mid = (lo + hi + 1) // 2
            if t_ticks[mid] <= tk:
                lo = mid
            else:
                hi = mid - 1
        return t_secs[lo] + ((tk - t_ticks[lo]) / 48.0) * (60.0 / t_bpms[lo])

    total_samples = int(sr * max_sec)
    mix_l = np.zeros(total_samples, dtype=np.float32)
    mix_r = np.zeros(total_samples, dtype=np.float32)

    # Precompute PSG pulse waves
    psg_duties = [0.125, 0.25, 0.375, 0.5, 0.625, 0.75, 0.875, 0.5]
    rng = np.random.default_rng(12345)
    noise_buf = (rng.integers(0, 2, size=sr * 2) * 2 - 1).astype(np.float32) * 0.35

    master_gain = (seq_vol / 127.0) * 0.28

    for (st_tk, dur_tk, tid, prog, key, vel, tr_vol, expr, tr_pan, bend_semi, adsr_ov) in notes:
        t0 = tick_to_sec(st_tk)
        if t0 >= max_sec:
            continue
        t1 = tick_to_sec(st_tk + dur_tk)
        note_dur = max(0.015, t1 - t0)

        param = resolve_instrument(bank, prog, key)
        if param is None:
            continue

        ft = param['ft']
        atk = ds_adsr_to_sec(adsr_ov[0] if adsr_ov[0] is not None else param['atk'], 'atk')
        dec = ds_adsr_to_sec(adsr_ov[1] if adsr_ov[1] is not None else param['dec'], 'dec')
        sus_val = (adsr_ov[2] if adsr_ov[2] is not None else param['sus']) / 127.0
        rel = ds_adsr_to_sec(adsr_ov[3] if adsr_ov[3] is not None else param['rel'], 'rel')
        rel = min(rel, 1.5)

        start_idx = int(t0 * sr)
        n_hold = int(note_dur * sr)
        n_rel = int(rel * sr)
        n_tot = min(n_hold + n_rel, total_samples - start_idx)
        if n_tot <= 0:
            continue

        # Pitch ratio
        semis = (key - param['root']) + bend_semi
        pitch_ratio = 2.0 ** (semis / 12.0)

        if ft in (1, 4):  # PCM
            swar_slot = param['swar']
            swav_idx = param['swav']
            if swar_slot >= len(bank['swars']) or swav_idx >= len(bank['swars'][swar_slot]):
                continue
            swav = bank['swars'][swar_slot][swav_idx]
            if len(swav.pcm) < 2:
                continue
            step = (swav.sr / sr) * pitch_ratio
            pos = np.arange(n_tot, dtype=np.float64) * step
            if swav.loop and swav.loop_len > 1:
                ls = swav.loop_start
                ll = swav.loop_len
                mask = pos >= ls
                pos[mask] = ls + np.mod(pos[mask] - ls, ll)
                valid_n = n_tot
            else:
                valid_mask = pos < (len(swav.pcm) - 1)
                valid_n = int(np.sum(valid_mask))
                if valid_n <= 0:
                    continue
                pos = pos[:valid_n]
            idx0 = pos.astype(np.int32)
            frac = (pos - idx0).astype(np.float32)
            idx1 = np.minimum(idx0 + 1, len(swav.pcm) - 1)
            sig = swav.pcm[idx0] * (1.0 - frac) + swav.pcm[idx1] * frac
        elif ft == 2:  # PSG Pulse
            freq = 440.0 * (2.0 ** ((key + bend_semi - 69) / 12.0))
            duty = psg_duties[param['swav'] & 7]
            phase = (np.arange(n_tot, dtype=np.float64) * (freq / sr)) % 1.0
            sig = np.where(phase < duty, 0.42, -0.42).astype(np.float32)
            valid_n = n_tot
        elif ft == 3:  # PSG Noise
            step = max(0.05, 0.5 * pitch_ratio)
            pos = (np.arange(n_tot, dtype=np.float64) * step).astype(np.int32) % len(noise_buf)
            sig = noise_buf[pos]
            valid_n = n_tot
        else:
            continue

        # ADSR envelope
        env = np.empty(valid_n, dtype=np.float32)
        n_atk = max(1, int(atk * sr))
        n_dec = max(1, int(dec * sr))
        t_idx = np.arange(valid_n, dtype=np.float32)
        # Attack
        env[:] = sus_val
        m_a = t_idx < n_atk
        env[m_a] = t_idx[m_a] / n_atk
        # Decay
        m_d = (t_idx >= n_atk) & (t_idx < n_atk + n_dec)
        if np.any(m_d):
            d_frac = (t_idx[m_d] - n_atk) / n_dec
            env[m_d] = 1.0 - (1.0 - sus_val) * d_frac
        # Release
        if valid_n > n_hold and n_rel > 0:
            r_idx = np.arange(valid_n - n_hold, dtype=np.float32)
            r_mult = np.maximum(0.0, 1.0 - r_idx / max(1, n_rel))
            env[n_hold:] *= r_mult

        # Gain (DS uses ~squared/logarithmic velocity & volume scaling)
        g_vel = (vel / 127.0) ** 1.5
        g_vol = (tr_vol / 127.0) * (expr / 127.0)
        gain = master_gain * g_vel * g_vol

        # Combine track pan + instrument pan
        pan = max(0, min(127, tr_pan + (param['pan'] - 64))) / 127.0
        gl = gain * math.cos(pan * math.pi * 0.5) * 1.414
        gr = gain * math.sin(pan * math.pi * 0.5) * 1.414

        out_sig = sig * env
        mix_l[start_idx:start_idx + valid_n] += out_sig * gl
        mix_r[start_idx:start_idx + valid_n] += out_sig * gr

    # Soft limiter so nothing hard-clips
    peak = max(float(np.max(np.abs(mix_l))), float(np.max(np.abs(mix_r))), 1e-6)
    if peak > 0.92:
        mix_l = np.tanh(mix_l / peak * 1.15) * 0.92
        mix_r = np.tanh(mix_r / peak * 1.15) * 0.92
    return mix_l, mix_r


def save_wav(path, mix_l, mix_r, sr=32768):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    stereo = np.empty(len(mix_l) * 2, dtype=np.int16)
    stereo[0::2] = np.clip(mix_l * 32767.0, -32767, 32767).astype(np.int16)
    stereo[1::2] = np.clip(mix_r * 32767.0, -32767, 32767).astype(np.int16)
    with wave.open(path, 'wb') as wf:
        wf.setnchannels(2)
        wf.setsampwidth(2)
        wf.setframerate(sr)
        wf.writeframes(stereo.tobytes())


def write_vlq(val: int) -> bytes:
    """Encode non-negative integer as MIDI/SSEQ variable-length quantity."""
    val = max(0, int(val))
    out = [val & 0x7F]
    val >>= 7
    while val > 0:
        out.append((val & 0x7F) | 0x80)
        val >>= 7
    out.reverse()
    return bytes(out)


def _prune_track_notes(notes_in, max_poly=3):
    """
    Clean a track's notes: (start_tick, dur_tick, key, vel).
    - Clamps keys/vels to valid DS ranges
    - Prevents identical-pitch overlaps
    - Enforces max simultaneous polyphony (keeps highest/loudest notes)
    """
    cleaned = []
    for st, dur, key, vel in notes_in:
        st = max(0, int(round(st)))
        dur = max(2, int(round(dur)))
        key = max(12, min(115, int(key)))
        vel = max(15, min(127, int(vel)))
        cleaned.append([st, dur, key, vel])
    cleaned.sort(key=lambda x: (x[0], -x[2], -x[3]))

    # Deduplicate same-tick same-key
    dedup = []
    seen = {}
    for n in cleaned:
        k = (n[0], n[2])
        if k in seen:
            if n[3] > seen[k][3]:
                seen[k][3] = n[3]
                seen[k][1] = max(seen[k][1], n[1])
        else:
            seen[k] = n
            dedup.append(n)

    # Prevent same-key overlap
    last_by_key = {}
    for n in dedup:
        prev = last_by_key.get(n[2])
        if prev is not None and prev[0] + prev[1] > n[0]:
            prev[1] = max(1, n[0] - prev[0] - 1)
        last_by_key[n[2]] = n

    # Cap polyphony per start tick + active overlap
    if max_poly == 1:
        # Strict monophonic: trim any previous note when a new note starts
        mono = []
        by_tick = {}
        for n in dedup:
            # Keep highest pitch (for melody) or lowest if bass? Caller sorts/handles; keep highest vel*weight
            if n[0] not in by_tick or n[3] > by_tick[n[0]][3]:
                by_tick[n[0]] = n
        ordered = [by_tick[t] for t in sorted(by_tick.keys())]
        for i in range(len(ordered) - 1):
            gap = ordered[i + 1][0] - ordered[i][0]
            if ordered[i][1] > gap:
                ordered[i][1] = max(1, gap)
        return [(a, b, c, d) for a, b, c, d in ordered]

    # Polyphonic cap
    out = []
    active = []
    i = 0
    while i < len(dedup):
        t = dedup[i][0]
        batch = []
        while i < len(dedup) and dedup[i][0] == t:
            batch.append(dedup[i])
            i += 1
        active = [a for a in active if a[0] + a[1] > t]
        # Keep top notes in batch
        batch.sort(key=lambda x: (-x[3], -x[2]))
        avail = max(1, max_poly - len(active))
        # If active notes already fill polyphony, shorten oldest active notes
        if len(batch) > avail and active:
            active.sort(key=lambda x: x[0])
            need = min(len(batch), max_poly) - avail
            for a in active[:need]:
                a[1] = max(1, t - a[0])
            active = active[need:]
        chosen = batch[:max_poly]
        out.extend(chosen)
        active.extend(chosen)
    out.sort(key=lambda x: (x[0], x[2]))
    return [(a, b, c, d) for a, b, c, d in out]


def compile_tracks_to_sseq(track_specs, bpm: int, loop_start_tick: int, loop_end_tick: int,
                           master_vol: int = 127) -> bytes:
    """
    Compile structured tracks into a native Nintendo DS Nitro SSEQ binary.
    All ticks are at 48 TPQN (standard DS SSEQ timing).
    Every track loops sample-accurately from loop_end_tick -> loop_start_tick via 0x94 JUMP!

    track_specs: list of dicts:
      {
        'prog': int (BANK_BGM_BATTLE program 0..81),
        'vol': int (0..127),
        'pan': int (0..127, 64=center),
        'max_poly': int (1..4),
        'notes': list of (start_tick, dur_tick, key, vel)
        'adsr': optional tuple (atk, dec, sus, rel) with None for default
      }
    """
    assert 1 <= len(track_specs) <= 16, "DS SSEQ supports 1..16 tracks"
    loop_start_tick = max(0, int(round(loop_start_tick)))
    loop_end_tick = max(loop_start_tick + 48, int(round(loop_end_tick)))
    bpm = max(40, min(255, int(round(bpm))))

    # Prepare cleaned notes clipped cleanly at loop_end_tick
    prepared = []
    for sp in track_specs:
        raw_notes = []
        for st, dur, key, vel in sp['notes']:
            st = int(round(st))
            if st < 0 or st >= loop_end_tick:
                continue
            dur = min(int(round(dur)), loop_end_tick - st)
            if dur < 1:
                continue
            raw_notes.append((st, dur, key, vel))
        cleaned = _prune_track_notes(raw_notes, max_poly=sp.get('max_poly', 3))
        prepared.append((sp, cleaned))

    def emit_track_body(sp, cleaned, is_track0, track_addrs=None, loop_addr_placeholder=0):
        buf = bytearray()
        if is_track0:
            mask = (1 << len(prepared)) - 1
            buf += struct.pack('<BH', 0xFE, mask)
            for ti in range(1, len(prepared)):
                addr = track_addrs[ti] if track_addrs else 0
                buf += bytes([0x93, ti, addr & 0xFF, (addr >> 8) & 0xFF, (addr >> 16) & 0xFF])
            buf += bytes([0xC2, max(0, min(127, master_vol))])
            buf += struct.pack('<BH', 0xE1, bpm)

        # Track setup
        buf += bytes([0x81]) + write_vlq(sp['prog'])
        buf += bytes([0xC1, max(0, min(127, sp.get('vol', 100)))])
        buf += bytes([0xC0, max(0, min(127, sp.get('pan', 64)))])
        buf += bytes([0xC7, 0])  # NOTE_WAIT = OFF (explicit REST allows chords!)
        adsr = sp.get('adsr')
        if adsr:
            for op, val in zip((0xD0, 0xD1, 0xD2, 0xD3), adsr):
                if val is not None:
                    buf += bytes([op, max(0, min(127, int(val)))])

        # Split intro vs loop notes
        intro_notes = [n for n in cleaned if n[0] < loop_start_tick]
        loop_notes = [n for n in cleaned if loop_start_tick <= n[0] < loop_end_tick]

        cur_tick = 0
        for st, dur, key, vel in intro_notes:
            if st > cur_tick:
                buf += bytes([0x80]) + write_vlq(st - cur_tick)
                cur_tick = st
            d = min(dur, loop_start_tick - st) if (st + dur > loop_start_tick) else dur
            buf += bytes([key & 0x7F, vel & 0x7F]) + write_vlq(max(1, d))
        if cur_tick < loop_start_tick:
            buf += bytes([0x80]) + write_vlq(loop_start_tick - cur_tick)
            cur_tick = loop_start_tick

        loop_rel_off = len(buf)
        # Re-assert prog/vol/pan at loop start for rock-solid state
        buf += bytes([0x81]) + write_vlq(sp['prog'])
        buf += bytes([0xC1, max(0, min(127, sp.get('vol', 100)))])
        buf += bytes([0xC0, max(0, min(127, sp.get('pan', 64)))])

        for st, dur, key, vel in loop_notes:
            if st > cur_tick:
                buf += bytes([0x80]) + write_vlq(st - cur_tick)
                cur_tick = st
            d = min(dur, loop_end_tick - st)
            buf += bytes([key & 0x7F, vel & 0x7F]) + write_vlq(max(1, d))
        if cur_tick < loop_end_tick:
            buf += bytes([0x80]) + write_vlq(loop_end_tick - cur_tick)
            cur_tick = loop_end_tick

        # JUMP back to loop start!
        j = loop_addr_placeholder
        buf += bytes([0x94, j & 0xFF, (j >> 8) & 0xFF, (j >> 16) & 0xFF])
        buf += bytes([0xFF])
        return bytes(buf), loop_rel_off

    # Pass 1: measure sizes
    chunks1 = []
    loop_rels = []
    for idx, (sp, cleaned) in enumerate(prepared):
        ch, lr = emit_track_body(sp, cleaned, is_track0=(idx == 0))
        chunks1.append(ch)
        loop_rels.append(lr)

    track_addrs = []
    off = 0
    for ch in chunks1:
        track_addrs.append(off)
        off += len(ch)

    # Pass 2: emit with exact addresses
    body = bytearray()
    for idx, (sp, cleaned) in enumerate(prepared):
        loop_abs = track_addrs[idx] + loop_rels[idx]
        ch, _ = emit_track_body(sp, cleaned, is_track0=(idx == 0),
                                track_addrs=track_addrs, loop_addr_placeholder=loop_abs)
        assert len(ch) == len(chunks1[idx]), f"Track {idx} size mismatch across passes"
        body += ch

    # Pad to 4-byte alignment
    while len(body) % 4 != 0:
        body += b'\x00'

    data_hdr = struct.pack('<4sII', b'DATA', 12 + len(body), 0x1C)
    total_sz = 16 + len(data_hdr) + len(body)
    sseq_hdr = struct.pack('<4sHHIHH', b'SSEQ', 0xFEFF, 0x0100, total_sz, 0x10, 1)
    return sseq_hdr + data_hdr + bytes(body)


def patch_sdat_sseq(src_sdat_path: str, dst_sdat_path: str, replacements: dict):
    """
    Create a patched copy of pl_sound_data.sdat with replaced SSEQ entries.
    NEVER mutates src_sdat_path; unlinks dst_sdat_path first if hardlinked!
    replacements: { seq_id: (sseq_bytes, bank_id, vol) }
    """
    assert os.path.abspath(src_sdat_path) != os.path.abspath(dst_sdat_path), "Refusing to overwrite original SDAT!"
    with open(src_sdat_path, 'rb') as f:
        buf = bytearray(f.read())

    symb_off, symb_sz, info_off, info_sz, fat_off, fat_sz, file_off, file_sz = struct.unpack_from('<8I', buf, 0x10)
    info_seq_off = struct.unpack_from('<I', buf, info_off + 8)[0]

    for seq_id, (sseq_bytes, bank_id, vol) in replacements.items():
        eo = struct.unpack_from('<I', buf, info_off + info_seq_off + 4 + seq_id * 4)[0]
        assert eo != 0, f"SEQ {seq_id} does not exist in INFO!"
        fid, unk, old_bank, old_vol, cpr, ppr, ply = struct.unpack_from('<HHHBBBB', buf, info_off + eo)
        # Align end of SDAT to 32 bytes and append new SSEQ into FILE block
        while len(buf) % 32 != 0:
            buf += b'\x00'
        new_off = len(buf)
        buf += sseq_bytes
        while len(buf) % 32 != 0:
            buf += b'\x00'

        # Update FAT entry for fid
        struct.pack_into('<II', buf, fat_off + 12 + fid * 16, new_off, len(sseq_bytes))
        # Update INFO entry bank_id & vol
        struct.pack_into('<HHHBBBB', buf, info_off + eo, fid, unk, bank_id, vol, cpr, ppr, ply)

    # Update SDAT total file size & FILE block size
    new_total = len(buf)
    new_file_sz = new_total - file_off
    struct.pack_into('<I', buf, 0x08, new_total)
    struct.pack_into('<I', buf, 0x2C, new_file_sz)
    struct.pack_into('<I', buf, file_off + 4, new_file_sz)

    if os.path.exists(dst_sdat_path):
        os.remove(dst_sdat_path)  # Break any hardlinks!
    os.makedirs(os.path.dirname(dst_sdat_path), exist_ok=True)
    with open(dst_sdat_path, 'wb') as f:
        f.write(buf)
    return new_total


if __name__ == '__main__':
    sdat = SDAT(r'K:\Platinum Vita\local-data\platinum\assets\data\sound\pl_sound_data.sdat')
    # Self-test: render first 18 seconds of Cynthia's battle theme (SEQ_BA_CHANP = 1122)
    info = sdat.get_seq_info(1122)
    bank = sdat.load_bank(info['bank_id'])
    sseq = sdat.get_file(info['fid'])
    notes, tempos = parse_sseq_to_events(sseq, max_ticks=48 * 80)
    print(f"Parsed {info['name']}: {len(notes)} notes, tempos={tempos[:5]}")
    ml, mr = render_events_to_stereo(bank, notes, tempos, seq_vol=info['vol'], max_sec=18.0)
    out_wav = r'C:\Users\Sophie\.gemini\antigravity\brain\e0076fe5-d0ee-437b-9b22-05a99382bd6a\scratch\test_cynthia_platinum.wav'
    save_wav(out_wav, ml, mr)
    print(f"Rendered {out_wav} (peak={max(np.max(np.abs(ml)), np.max(np.abs(mr))):.3f})")
