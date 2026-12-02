#!/usr/bin/env python3
"""
mid2xm.py - convert General MIDI files to FastTracker 2 .xm modules that Butano (Maxmod) can play,
with NO sample set needed: every instrument is synthesized and stored inside the .xm.

Usage
    python mid2xm.py song.mid                       -> song.xm next to the input
    python mid2xm.py *.mid -o audio/                -> write all into the folder audio/
    python mid2xm.py battle.mid -o out.xm --channels 10 --master 1.3 --report

Needs:  pip install numpy mido

How it works
    * Notes are snapped to a 16th-note grid (--rows-per-beat 4), 64 rows (4 bars of 4/4) per pattern.
    * XM speed/tempo are set so the MIDI BPM is reproduced (tempo changes in the MIDI are kept).
    * The module has --channels voices (default 8). Notes from all MIDI tracks share them, and when
      there are too many at once the least important notes are dropped (priorities below).
    * Chords are cut down to --chord-voices notes (default 2) per track per row, keeping the top note.
    * General MIDI programs are mapped to the built-in instruments (trumpet, muted trumpet, nylon /
      steel / clean / muted / overdriven guitar, basses, strings, organ, flute, synth). MIDI channel 10
      (drums) is mapped to synthesized kick, snare, hats, toms, crash, bongos, congas, cowbell, etc.
    * Ignored: pitch bend, modulation, expression, sustain pedal, reverb/chorus. Only note on/off,
      velocity, program change, tempo and (optionally) a 'loopEnd' marker are used.

Priorities (higher survives when voices run out), override with --prio "Track name=9" or "ch3=9":
    lead (most forceful single-note track) 10, bass 8, other single-note tracks 7, chord tracks 4,
    drums: kick/snare 8, toms 7, bongos/crash/clap 5-6, hats/shaker/tambourine 2-3.
Instrument override:  --inst "Track name=TRUMPET"  (see --list-instruments)

In Butano: put the .xm in your project's  audio/  folder, then  bn::music_items::<file_name>.play();
"""
import argparse
import math
import os
import struct
import sys

import numpy as np
import mido

SR = 8363            # XM C-4 sample rate
PSR = 16726          # percussion sample rate (relative note +12)
C4 = 261.6256


# =============================================================== synthesized instruments
def norm(x, peak=0.98):
    m = np.max(np.abs(x))
    return x / m * peak if m > 0 else x


def cents_to_ft(c):
    return int(round(max(-128, min(127, c * 1.28))))


def pitch_ft(p_eff):
    return cents_to_ft(1200 * math.log2(C4 * p_eff / SR))


def cyc(P, amps, bright=1.0):
    t = np.arange(P) / P
    y = np.zeros(P)
    for k, a in enumerate(amps, start=1):
        y += a * (bright ** (k - 1)) * np.sin(2 * np.pi * k * t + 0.3 * k)
    return y


def looped(amps, bright, intro_cycles=6, P=32, sat=None, ramp=(0.45, 1.0)):
    parts = []
    for i in range(intro_cycles):
        f = i / max(1, intro_cycles - 1)
        b = bright[0] + (bright[1] - bright[0]) * f
        parts.append(cyc(P, amps, b) * (ramp[0] + (ramp[1] - ramp[0]) * f))
    body = cyc(P, amps, bright[1])
    wave = np.concatenate(parts + [body, body])
    if sat:
        wave = np.tanh(sat * wave / np.max(np.abs(wave)))
    return norm(wave), (P * intro_cycles, 2 * P)


def ks(length, N=32, a=0.5, decay=0.997, smooth=0, seed=1):
    rng = np.random.default_rng(seed)
    buf = rng.uniform(-1, 1, N)
    for _ in range(smooth):
        buf = (buf + np.roll(buf, 1)) / 2
    buf -= buf.mean()
    y = np.zeros(length + N + 1)
    y[:N + 1] = np.concatenate([buf, [buf[-1]]])
    for i in range(N + 1, length + N + 1):
        y[i] = decay * (a * y[i - N] + (1 - a) * y[i - N - 1])
    return y[N + 1:], N + (1 - a)


def sust(name, wave_loop, pan, vib=None, envpts=None):
    w, lp = wave_loop
    return dict(name=name, wave=w, loop=lp, ft=pitch_ft(32), rel=0, pan=pan, env=True, vib=vib,
                envpts=envpts or [(0, 48), (2, 64), (6, 0)], role='sust')


def pluck(name, length, a, decay, smooth, pan, seed):
    y, p = ks(length, 32, a, decay, smooth, seed)
    return dict(name=name, wave=norm(y), loop=None, ft=pitch_ft(p), rel=0, pan=pan, env=False,
                vib=None, role='pluck')


def bassy(name, harm, tau, length=5000, pan=128):
    n = np.arange(length)
    t = n / SR
    y = sum(a * np.sin(2 * np.pi * k * (SR / 32) * t) for k, a in enumerate(harm, start=1))
    y = y * np.exp(-n / tau)
    y[:40] *= np.linspace(0.3, 1, 40)
    return dict(name=name, wave=norm(y), loop=None, ft=pitch_ft(32), rel=0, pan=pan, env=False,
                vib=None, role='pluck')


def _t(n):
    return np.arange(n) / PSR


def _noise(n, seed):
    return np.random.default_rng(seed).uniform(-1, 1, n)


def _hp(x):
    return np.diff(x, prepend=0)


def _lp(x, k=3):
    return np.convolve(x, np.ones(k) / k, 'same')


def perc(name, y, pan, hold=1):
    return dict(name=name, wave=norm(y), loop=None, ft=0, rel=12, pan=pan, env=False, vib=None,
                role='perc', hold=hold)


def _sweep(n, f0, f1, tf):
    t = _t(n)
    f = f1 + (f0 - f1) * np.exp(-t / tf)
    return 2 * np.pi * np.cumsum(f) / PSR


def mk_kick():
    n = 3200
    t = _t(n)
    return perc('Kick', np.sin(_sweep(n, 135, 45, 0.025)) * np.exp(-t / 0.11) + _noise(n, 1) * np.exp(-t / 0.002) * 0.3, 128)


def mk_snare():
    n = 3600
    t = _t(n)
    return perc('Snare', np.sin(2 * np.pi * 190 * t) * np.exp(-t / 0.04) * 0.6 + _hp(_noise(n, 2)) * np.exp(-t / 0.07) * 0.9, 124)


def mk_side():
    n = 900
    t = _t(n)
    return perc('Side Stick', np.sin(2 * np.pi * 420 * t) * np.exp(-t / 0.008) + _noise(n, 3) * np.exp(-t / 0.004) * 0.5, 120)


def mk_clap():
    n = 3000
    t = _t(n)
    env = sum(np.where(t >= d, np.exp(-(t - d) / 0.012), 0) for d in (0, 0.011, 0.022)) + np.where(t >= 0.03, np.exp(-(t - 0.03) / 0.06), 0)
    return perc('Clap', _lp(_noise(n, 4), 2) * env, 132)


def mk_hat_c():
    n = 1300
    return perc('Hat Closed', _hp(_hp(_noise(n, 5))) * np.exp(-_t(n) / 0.018), 150)


def mk_hat_o():
    n = 3200
    return perc('Hat Open', _hp(_hp(_noise(n, 6))) * np.exp(-_t(n) / 0.1), 150)


def mk_crash():
    n = 8200
    t = _t(n)
    met = sum(np.sin(2 * np.pi * f * t) for f in (2300, 3100, 4200, 5300, 6700)) * 0.12
    return perc('Crash', (_hp(_noise(n, 7)) * 0.8 + met) * np.exp(-t / 0.35), 100, hold=8)


def mk_ride():
    n = 6000
    t = _t(n)
    met = sum(np.sin(2 * np.pi * f * t) for f in (2000, 3300, 4700, 6100)) * 0.2
    return perc('Ride', (met + _hp(_noise(n, 8)) * 0.3) * np.exp(-t / 0.25), 156, hold=6)


def mk_tom():
    n = 3800
    t = _t(n)
    return perc('Tom', np.sin(_sweep(n, 200, 110, 0.02)) * np.exp(-t / 0.12) + _noise(n, 9) * np.exp(-t / 0.003) * 0.3, 128, hold=2)


def mk_conga():
    n = 2800
    t = _t(n)
    ph = _sweep(n, 380, 300, 0.01)
    return perc('Conga', np.sin(ph) * np.exp(-t / 0.07) + 0.25 * np.sin(2.4 * ph) * np.exp(-t / 0.03) + _noise(n, 10) * np.exp(-t / 0.002) * 0.4, 112, hold=2)


def mk_cow():
    n = 2600
    t = _t(n)
    y = np.sign(np.sin(2 * np.pi * 540 * t)) + np.sign(np.sin(2 * np.pi * 800 * t))
    return perc('Cowbell', _lp(y, 2) * np.exp(-t / 0.08), 136, hold=2)


def mk_tamb():
    n = 2400
    t = _t(n)
    return perc('Tambourine', (_hp(_noise(n, 11)) + 0.4 * np.sin(2 * np.pi * 7000 * t)) * np.exp(-t / 0.05), 160)


def mk_claves():
    n = 900
    t = _t(n)
    return perc('Claves', np.sin(2 * np.pi * 2400 * t) * np.exp(-t / 0.012), 118)


def mk_shaker():
    n = 1500
    t = _t(n)
    y = np.concatenate([[0], np.diff(np.convolve(_noise(n, 5), [0.25, 0.5, 0.25], 'same'))])
    return perc('Shaker', y * np.minimum(t / 0.006, 1) * np.exp(-t / 0.02), 165)


def mk_bongo(name, f0, f1, tau, pan, seed):
    def f():
        n = 2600
        t = _t(n)
        ph = _sweep(n, f0, f1, 0.012)
        y = np.sin(ph) * np.exp(-t / tau) + 0.25 * np.sin(2.3 * ph) * np.exp(-t / (tau * 0.5))
        y += _noise(n, seed) * np.exp(-t / 0.003) * 0.3
        return perc(name, y, pan)
    return f


FACTORY = {
    # melodic
    'TRUMPET': lambda: sust('Trumpet', looped([1.0 / k ** 0.95 for k in range(1, 8)], (0.3, 0.85), 6, ramp=(0.4, 1.0)), 128),
    'MUTED':   lambda: sust('Muted Trumpet', looped([0.35, 0.7, 1.0, 1.0, 0.7, 0.4, 0.2], (0.6, 1.0), 4, ramp=(0.6, 1.0)), 118, vib=(0, 40, 3, 22)),
    'NYLON':   lambda: pluck('Nylon Guitar', 6000, 0.55, 0.9975, 2, 90, 2),
    'STEEL':   lambda: pluck('Steel Guitar', 7000, 0.5, 0.9985, 0, 80, 1),
    'MGTR':    lambda: pluck('Muted Guitar', 2600, 0.5, 0.992, 1, 100, 4),
    'CLEAN':   lambda: pluck('Clean Electric', 9000, 0.52, 0.9993, 1, 170, 3),
    'OD':      lambda: sust('Overdriven Guitar', looped([1.0 / k ** 1.2 for k in range(1, 6)], (0.8, 0.6), 5, sat=2.0, ramp=(1.0, 0.85)), 150),
    'BASS':    lambda: bassy('Bass', [1.0, 0.55, 0.3, 0.15], 3200),
    'ABASS':   lambda: bassy('Acoustic Bass', [1.0, 0.4, 0.15], 3800),
    'STRINGS': lambda: sust('Strings', looped([1.0 / k for k in range(1, 8)], (0.4, 0.8), 8, ramp=(0.2, 1.0)), 128, vib=(0, 60, 2, 20), envpts=[(0, 16), (6, 64), (12, 0)]),
    'ORGAN':   lambda: sust('Organ', looped([1.0, 0.5, 0.35, 0.25, 0.15, 0.1], (1.0, 1.0), 2, ramp=(1.0, 1.0)), 128, envpts=[(0, 64), (1, 64), (3, 0)]),
    'FLUTE':   lambda: sust('Flute', looped([1.0, 0.25, 0.12, 0.05], (0.7, 1.0), 4, ramp=(0.5, 1.0)), 128, vib=(0, 50, 2, 24)),
    'SYNTH':   lambda: sust('Synth Saw', looped([1.0 / k for k in range(1, 9)], (0.7, 1.0), 3, ramp=(0.8, 1.0)), 128, envpts=[(0, 40), (1, 64), (4, 0)]),
    # percussion
    'KICK': mk_kick, 'SNARE': mk_snare, 'SIDE': mk_side, 'CLAP': mk_clap, 'HAT_C': mk_hat_c,
    'HAT_O': mk_hat_o, 'CRASH': mk_crash, 'RIDE': mk_ride, 'TOM': mk_tom, 'CONGA': mk_conga,
    'COW': mk_cow, 'TAMB': mk_tamb, 'CLAVES': mk_claves, 'SHAKER': mk_shaker,
    'BONGO_HI': mk_bongo('Bongo Hi', 560, 430, 0.045, 112, 3),
    'BONGO_LO': mk_bongo('Bongo Lo', 340, 255, 0.065, 100, 4),
}
_cache = {}


def get_inst(key):
    if key not in _cache:
        _cache[key] = FACTORY[key]()
    return _cache[key]


# calibrated sample volumes (0-64) so the instruments sit at similar loudness
MEL_VOL = {'TRUMPET': 40, 'MUTED': 48, 'NYLON': 57, 'STEEL': 64, 'MGTR': 64, 'CLEAN': 64, 'OD': 24,
           'BASS': 29, 'ABASS': 38, 'STRINGS': 36, 'ORGAN': 40, 'FLUTE': 44, 'SYNTH': 28}
PERC_W = {'KICK': 1.3, 'SNARE': 1.0, 'SIDE': 0.9, 'CLAP': 0.9, 'HAT_C': 0.7, 'HAT_O': 0.7, 'CRASH': 0.7,
          'RIDE': 0.6, 'TOM': 1.1, 'CONGA': 1.0, 'COW': 0.8, 'TAMB': 0.7, 'SHAKER': 0.8,
          'BONGO_HI': 1.0, 'BONGO_LO': 1.0, 'CLAVES': 0.9}


def _rms(key):
    w = get_inst(key)['wave']
    seg = w[:int(0.05 * PSR)]
    return float(np.sqrt(np.mean(seg ** 2)))


def sample_volume(key):
    if key in MEL_VOL:
        return MEL_VOL[key]
    ref = _rms('BONGO_LO')
    return int(round(max(8, min(64, 64 * PERC_W.get(key, 1.0) * ref / _rms(key)))))


# =============================================================== General MIDI mapping
def gm_to_inst(prog):
    if prog == 59:
        return 'MUTED'
    if 56 <= prog <= 63:
        return 'TRUMPET'
    if prog == 24:
        return 'NYLON'
    if prog in (25, 26):
        return 'STEEL'
    if prog == 28:
        return 'MGTR'
    if prog in (27, 31):
        return 'CLEAN'
    if prog in (29, 30):
        return 'OD'
    if prog in (32, 35):
        return 'ABASS'
    if 33 <= prog <= 39:
        return 'BASS'
    if 40 <= prog <= 55:
        return 'STRINGS'
    if prog <= 15:
        return 'CLEAN'
    if 16 <= prog <= 23:
        return 'ORGAN'
    if 64 <= prog <= 79:
        return 'FLUTE'
    if 80 <= prog <= 87:
        return 'SYNTH'
    if 88 <= prog <= 95:
        return 'STRINGS'
    return 'CLEAN'


GM_DRUMS = {
    35: ('KICK', 0), 36: ('KICK', 0), 37: ('SIDE', 0), 38: ('SNARE', 0), 39: ('CLAP', 0), 40: ('SNARE', 0),
    41: ('TOM', -8), 43: ('TOM', -5), 45: ('TOM', -3), 47: ('TOM', 0), 48: ('TOM', 2), 50: ('TOM', 4),
    42: ('HAT_C', 0), 44: ('HAT_C', 0), 46: ('HAT_O', 0),
    49: ('CRASH', 0), 52: ('CRASH', 0), 55: ('CRASH', 0), 57: ('CRASH', 0),
    51: ('RIDE', 0), 53: ('RIDE', 0), 59: ('RIDE', 0),
    54: ('TAMB', 0), 56: ('COW', 0), 60: ('BONGO_HI', 0), 61: ('BONGO_LO', 0),
    62: ('CONGA', 3), 63: ('CONGA', 0), 64: ('CONGA', -5), 65: ('CONGA', 8), 66: ('CONGA', 4),
    67: ('COW', 5), 68: ('COW', 1), 69: ('SHAKER', 0), 70: ('SHAKER', 0),
    75: ('CLAVES', 0), 76: ('CLAVES', 4), 77: ('CLAVES', -2),
}
PERC_PRIO = {'KICK': 8, 'SNARE': 8, 'TOM': 7, 'CLAP': 6, 'BONGO_LO': 6, 'BONGO_HI': 5, 'CONGA': 5,
             'CRASH': 6, 'RIDE': 3, 'SIDE': 5, 'COW': 4, 'CLAVES': 4, 'TAMB': 3, 'HAT_C': 3,
             'HAT_O': 3, 'SHAKER': 2}


# =============================================================== MIDI reading
def read_midi(path):
    mid = mido.MidiFile(path)
    tpb = mid.ticks_per_beat
    evs, names = [], {}
    for ti, tr in enumerate(mid.tracks):
        t = 0
        for m in tr:
            t += m.time
            if m.type == 'track_name' and ti not in names:
                names[ti] = m.name
            order = 2 if (m.type == 'note_on' and m.velocity > 0) else (1 if m.type in ('note_off', 'note_on') else 0)
            evs.append((t, order, ti, m))
    evs.sort(key=lambda e: (e[0], e[1]))
    prog = [0] * 16
    active, notes, tempos, loop_end, end_tick = {}, [], [], None, 0
    for t, _, ti, m in evs:
        end_tick = max(end_tick, t)
        if m.type == 'program_change':
            prog[m.channel] = m.program
        elif m.type == 'set_tempo':
            tempos.append((t, mido.tempo2bpm(m.tempo)))
        elif m.type == 'marker' and m.text == 'loopEnd':
            loop_end = t
        elif m.type == 'note_on' and m.velocity > 0:
            k = (ti, m.channel, m.note)
            if k in active:
                s, v, p = active.pop(k)
                notes.append((ti, m.channel, m.note, s, t, v, p))
            active[k] = (t, m.velocity, prog[m.channel])
        elif m.type in ('note_off', 'note_on') and hasattr(m, 'note'):
            k = (ti, m.channel, m.note)
            if k in active:
                s, v, p = active.pop(k)
                notes.append((ti, m.channel, m.note, s, t, v, p))
    for (ti, ch, n), (s, v, p) in active.items():
        notes.append((ti, ch, n, s, end_tick, v, p))
    total = loop_end if loop_end else end_tick
    if not tempos or tempos[0][0] > 0:
        tempos.insert(0, (0, 120.0))
    return dict(tpb=tpb, notes=notes, names=names, tempos=tempos, total=total)


# =============================================================== conversion to cells
def pick_speed(bpms, rpb):
    for speed in (6, 5, 4, 3, 2, 1, 7, 8):
        ts = [b * rpb * speed / 24 for b in bpms]
        if min(ts) >= 32 and max(ts) <= 255:
            return speed
    return 6


def parse_overrides(items):
    out = {}
    for it in items or []:
        if '=' in it:
            k, v = it.rsplit('=', 1)
            out[k.strip().lower()] = v.strip()
    return out


def convert(path, args):
    data = read_midi(path)
    tpb, notes = data['tpb'], data['notes']
    if not notes:
        raise SystemExit('%s: no notes found' % path)
    rpb = args.rows_per_beat
    tpr = tpb / rpb
    total_rows = max(1, int(round(data['total'] / tpr)))
    speed = pick_speed([b for _, b in data['tempos']], rpb)
    tempo_of = lambda b: int(round(max(32, min(255, b * rpb * speed / 24))))
    inst_over = parse_overrides(args.inst)
    prio_over = parse_overrides(args.prio)

    # ---- parts (track, channel)
    parts = {}
    for (ti, ch, p, s, e, v, pg) in notes:
        parts.setdefault((ti, ch), []).append((p, s, e, v, pg))

    def pname(ti, ch):
        return data['names'].get(ti) or 'track%d' % ti

    def ovr(table, ti, ch):
        for key in (pname(ti, ch).lower(), 'ch%d' % (ch + 1), 'track%d' % ti):
            if key in table:
                return table[key]
        return None

    # ---- melodic part classification (monophonic? bass? mean velocity)
    info = {}
    for (ti, ch), lst in parts.items():
        if ch == 9:
            continue
        ev = sorted([(s, 1) for (_, s, e, _, _) in lst] + [(e, -1) for (_, s, e, _, _) in lst])
        cur = mx = 0
        for _, d in ev:
            cur += d
            mx = max(mx, cur)
        keys = [gm_to_inst(pg) for (_, _, _, _, pg) in lst]
        info[(ti, ch)] = dict(mono=mx <= 1, bass=sum(k in ('BASS', 'ABASS') for k in keys) > len(keys) / 2,
                              vel=sum(v for (_, _, _, v, _) in lst) / len(lst))
    monos = sorted([k for k, i in info.items() if i['mono'] and not i['bass']], key=lambda k: -info[k]['vel'])
    lead = monos[0] if monos else None

    def part_prio(ti, ch):
        o = ovr(prio_over, ti, ch)
        if o is not None:
            return int(o)
        i = info[(ti, ch)]
        if i['bass']:
            return 8
        if (ti, ch) == lead:
            return 10
        return 7 if i['mono'] else 4

    items, stats = [], dict(dropped=0, unsupported=set(), clamped=0, chordcut=0, by_prio={})
    cv = max(1, args.chord_voices)
    for (ti, ch), lst in parts.items():
        groups = {}
        for (p, s, e, v, pg) in lst:
            row = int(round(s / tpr))
            if row >= total_rows:
                continue
            er = max(row + 1, int(round(e / tpr)))
            if ch == 9:
                if p not in GM_DRUMS:
                    stats['unsupported'].add(p)
                    continue
                key, off = GM_DRUMS[p]
                hold = get_inst(key).get('hold', 1)
                pr = PERC_PRIO[key] + (1 if v >= 100 else 0) - (3 if v < 45 else 0)
                items.append(dict(row=row, end=row + hold, prio=max(1, pr), key=key, note=49 + off, vel=v, sust=False))
            else:
                o = ovr(inst_over, ti, ch)
                key = o.upper() if o else gm_to_inst(pg)
                if key not in FACTORY or key in PERC_PRIO:
                    key = gm_to_inst(pg)
                groups.setdefault(row, []).append((p, er, v, key))
        for row, g in groups.items():
            g.sort()
            if len(g) > cv:
                stats['chordcut'] += len(g) - cv
                if cv == 1:
                    g = [g[-1]]
                elif cv == 2:
                    g = [g[1], g[-1]]
                else:
                    idx = sorted({0, (len(g) - 1) // 2, len(g) - 1})[:cv]
                    g = [g[i] for i in idx]
            for (p, er, v, key) in g:
                q = p
                while q - 11 < 1:
                    q += 12
                    stats['clamped'] += 1
                while q - 11 > 96:
                    q -= 12
                    stats['clamped'] += 1
                pr = part_prio(ti, ch) - (2 if v < 35 else 0)
                items.append(dict(row=row, end=er, prio=max(1, pr), key=key, note=q - 11, vel=v,
                                  sust=get_inst(key)['role'] == 'sust'))

    # ---- voice allocation
    N = args.channels
    used = []

    def inst_idx(k):
        if k not in used:
            used.append(k)
        return used.index(k) + 1

    for it in items:
        inst_idx(it['key'])
    cells = [[None] * N for _ in range(total_rows)]
    byrow = {}
    for it in items:
        byrow.setdefault(it['row'], []).append(it)
    state, last_end = [None] * N, [-1] * N
    peak_demand = 0
    for row in range(total_rows):
        for c in range(N):
            s = state[c]
            if s and s['end'] <= row:
                if s['sust'] and cells[row][c] is None:
                    cells[row][c] = dict(note=97)
                state[c] = None
        new = sorted(byrow.get(row, []), key=lambda x: -x['prio'])
        peak_demand = max(peak_demand, len(new) + sum(1 for s in state if s))
        for it in new:
            free = [c for c in range(N) if state[c] is None]
            if free:
                c = min(free, key=lambda x: last_end[x])
            else:
                cand = min(range(N), key=lambda c: (state[c]['prio'], state[c]['end']))
                if state[cand]['prio'] <= it['prio']:
                    c = cand
                else:
                    stats['dropped'] += 1
                    stats['by_prio'][it['prio']] = stats['by_prio'].get(it['prio'], 0) + 1
                    continue
            vol = int(round(min(64, it['vel'] / 127 * 64 * args.master)))
            cells[row][c] = dict(note=it['note'], inst=inst_idx(it['key']), vol=0x10 + max(1, vol))
            state[c] = it
            last_end[c] = it['end']
    for c in range(N):
        s = state[c]
        if s and s['sust'] and cells[total_rows - 1][c] is None:
            cells[total_rows - 1][c] = dict(note=97)      # stop sustained notes before the loop point

    # ---- speed / tempo effects
    t0 = tempo_of(data['tempos'][0][1])
    for ch, (fx, fp) in ((0, (0xF, speed)), (min(1, N - 1), (0xF, t0))):
        c = cells[0][ch] or {}
        if ch == 0 or N > 1:
            c.update(fx=fx, fp=fp)
        cells[0][ch] = c
    for (tick, bpm) in data['tempos'][1:]:
        r = int(round(tick / tpr))
        if 0 < r < total_rows:
            c = cells[r][0] or {}
            c.update(fx=0xF, fp=tempo_of(bpm))
            cells[r][0] = c
    return dict(bpm=data['tempos'][0][1], tempo=t0, speed=speed, rows=total_rows, used=used, cells=cells,
                stats=stats, peak=peak_demand, nitems=len(items), N=N)


# =============================================================== XM writer
def pack_cell(c):
    if not c:
        return b'\x80'
    flags, d = 0x80, b''
    if c.get('note'):
        flags |= 1
        d += bytes([c['note']])
    if c.get('inst'):
        flags |= 2
        d += bytes([c['inst']])
    if c.get('vol'):
        flags |= 4
        d += bytes([c['vol']])
    if c.get('fx') or c.get('fp'):
        flags |= 24
        d += bytes([c.get('fx', 0), c.get('fp', 0)])
    return bytes([flags]) + d


def delta8(w):
    q = np.clip(np.round(w * 127), -127, 127).astype(np.int16)
    d = np.diff(q, prepend=0)
    return (((d + 128) % 256 - 128).astype(np.int8)).tobytes()


def write_xm(path, title, res, pat_rows):
    N, rows, used, cells = res['N'], res['rows'], res['used'], res['cells']
    npat = math.ceil(rows / pat_rows)
    if npat > 255:
        raise SystemExit('song too long for XM (%d patterns); raise --pattern-rows' % npat)
    out = bytearray()
    out += b'Extended Module: ' + title.encode('ascii', 'replace')[:20].ljust(20, b'\0') + b'\x1a'
    out += b'FastTracker v2.00   ' + struct.pack('<H', 0x0104)
    hdr = struct.pack('<HHHHHHHH', npat, 0, N, npat, len(used), 1, res['speed'], res['tempo'])
    hdr += bytes(list(range(npat)) + [0] * (256 - npat))
    out += struct.pack('<I', 4 + len(hdr)) + hdr
    for p in range(npat):
        r0, r1 = p * pat_rows, min(rows, (p + 1) * pat_rows)
        pk = bytearray()
        for r in range(r0, r1):
            for c in range(N):
                pk += pack_cell(cells[r][c])
        out += struct.pack('<IBHH', 9, 0, r1 - r0, len(pk)) + pk
    for key in used:
        i = get_inst(key)
        ins = bytearray(struct.pack('<I', 263))
        ins += i['name'].encode()[:22].ljust(22, b'\0') + b'\0' + struct.pack('<H', 1)
        ins += struct.pack('<I', 40) + bytes(96)
        env = bytearray(48)
        nvol = sus = vtype = 0
        if i['env']:
            pts = i['envpts']
            for n, (x, y) in enumerate(pts):
                struct.pack_into('<HH', env, n * 4, x, y)
            nvol, sus, vtype = len(pts), 1, 3
        ins += env + bytes(48)
        vt, vsw, vd, vr = i['vib'] or (0, 0, 0, 0)
        ins += bytes([nvol, 0, sus, 0, 0, 0, 0, 0, vtype, 0, vt, vsw, vd, vr])
        ins += struct.pack('<H', 0) + bytes(22)
        data = delta8(i['wave'])
        ls, ll = i['loop'] if i['loop'] else (0, 0)
        ins += struct.pack('<IIIBbBBbB', len(data), ls, ll, sample_volume(key), i['ft'],
                           1 if i['loop'] else 0, i['pan'], i['rel'], 0)
        ins += i['name'].encode()[:22].ljust(22, b'\0')
        out += ins + data
    with open(path, 'wb') as f:
        f.write(out)
    return len(out)


# =============================================================== command line
def main():
    ap = argparse.ArgumentParser(description='Convert MIDI to Butano/Maxmod-friendly XM with built-in synth instruments.')
    ap.add_argument('inputs', nargs='*', help='.mid files')
    ap.add_argument('-o', '--output', help='output file (single input) or folder')
    ap.add_argument('--channels', type=int, default=8, help='XM channels / voices (default 8; try 10-12 for busy songs)')
    ap.add_argument('--rows-per-beat', type=int, default=4, help='grid resolution: 4 = 16th notes (default)')
    ap.add_argument('--pattern-rows', type=int, default=64, help='rows per XM pattern (default 64 = 4 bars)')
    ap.add_argument('--chord-voices', type=int, default=2, help='max notes per track per row (default 2)')
    ap.add_argument('--master', type=float, default=1.2, help='note volume multiplier (default 1.2)')
    ap.add_argument('--inst', action='append', help='"Track name=TRUMPET" (or chN=KEY); repeatable')
    ap.add_argument('--prio', action='append', help='"Track name=9" (or chN=9); repeatable')
    ap.add_argument('--report', action='store_true', help='print details about dropped notes etc.')
    ap.add_argument('--list-instruments', action='store_true')
    args = ap.parse_args()

    if args.list_instruments:
        print('melodic:', ', '.join(k for k in FACTORY if k not in PERC_PRIO))
        print('drums  :', ', '.join(k for k in FACTORY if k in PERC_PRIO))
        return
    if not args.inputs:
        ap.error('give at least one .mid file')
    one_file = args.output and args.output.lower().endswith('.xm') and len(args.inputs) == 1
    if args.output and not one_file:
        os.makedirs(args.output, exist_ok=True)
    for src in args.inputs:
        base = os.path.splitext(os.path.basename(src))[0]
        dst = args.output if one_file else os.path.join(args.output or os.path.dirname(src) or '.', base + '.xm')
        res = convert(src, args)
        size = write_xm(dst, base, res, args.pattern_rows)
        st = res['stats']
        print('%s -> %s | %.1f BPM (XM tempo %d, speed %d) | %d rows | %d instruments | %d bytes' % (
            os.path.basename(src), dst, res['bpm'], res['tempo'], res['speed'], res['rows'], len(res['used']), size))
        warn = []
        if st['dropped']:
            warn.append('%d notes dropped (not enough channels; peak demand %d of %d); by priority: %s' % (st['dropped'], res['peak'], res['N'], dict(sorted(st['by_prio'].items()))))
        if st['chordcut']:
            warn.append('%d chord notes trimmed' % st['chordcut'])
        if st['unsupported']:
            warn.append('unmapped drum notes ignored: %s' % sorted(st['unsupported']))
        if st['clamped']:
            warn.append('%d notes moved by octaves into the XM range' % st['clamped'])
        if args.report or st['dropped'] > 0.05 * res['nitems']:
            for w in warn:
                print('   -', w)
            if st['dropped'] > 0.05 * res['nitems']:
                print('   - tip: try --channels %d' % min(16, res['N'] + 2))


if __name__ == '__main__':
    main()
