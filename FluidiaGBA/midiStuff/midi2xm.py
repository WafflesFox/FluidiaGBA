#!/usr/bin/env python3
"""
Convert a Standard MIDI File (.mid) to a FastTracker II (.xm) module
with embedded 8-bit retro/chiptune waveforms for Butano / Maxmod (GBA).

Usage:
    python3 midi_to_xm.py input.mid audio/output.xm
    python3 midi_to_xm.py input.mid audio/output.xm --channels 10 --rpb 4
"""

import argparse
import math
import os
import random
import struct
from pathlib import Path


# ---------------------------------------------------------------------------
# Standard MIDI File (SMF) Parser
# ---------------------------------------------------------------------------
def read_vlq(data: bytes, pos: int) -> tuple[int, int]:
    val = 0
    while True:
        b = data[pos]
        pos += 1
        val = (val << 7) | (b & 0x7F)
        if not (b & 0x80):
            return val, pos


def parse_midi(path: Path):
    data = path.read_bytes()
    if data[:4] != b"MThd":
        raise ValueError(f"{path}: Not a valid MIDI file (missing MThd)")

    hdr_len, fmt, ntrks, division = struct.unpack_from(">IHHH", data, 4)
    if division & 0x8000:
        raise ValueError("SMPTE timecode MIDI division is not supported; use PPQN MIDI.")
    tpqn = division
    pos = 8 + hdr_len

    raw_events = []  # (tick, track_idx, kind, ch, a, b)
    for trk_idx in range(ntrks):
        if pos + 8 > len(data) or data[pos : pos + 4] != b"MTrk":
            break
        trk_len = struct.unpack_from(">I", data, pos + 4)[0]
        pos += 8
        end = pos + trk_len
        tick = 0
        running_status = 0

        while pos < end:
            delta, pos = read_vlq(data, pos)
            tick += delta
            if pos >= end:
                break

            b = data[pos]
            if b < 0x80:
                status = running_status
            else:
                status = b
                pos += 1
                if status < 0xF0:
                    running_status = status

            if status == 0xFF:
                meta_type = data[pos]
                pos += 1
                mlen, pos = read_vlq(data, pos)
                mdata = data[pos : pos + mlen]
                pos += mlen
                if meta_type == 0x51 and len(mdata) == 3:
                    us_per_q = (mdata[0] << 16) | (mdata[1] << 8) | mdata[2]
                    raw_events.append((tick, trk_idx, "tempo", 0, us_per_q, 0))
                elif meta_type == 0x2F:
                    break
            elif status in (0xF0, 0xF7):
                slen, pos = read_vlq(data, pos)
                pos += slen
            else:
                ev_type = status & 0xF0
                ch = status & 0x0F
                if ev_type in (0xC0, 0xD0):
                    d1 = data[pos]
                    pos += 1
                    if ev_type == 0xC0:
                        raw_events.append((tick, trk_idx, "prog", ch, d1, 0))
                elif ev_type in (0x80, 0x90, 0xA0, 0xB0, 0xE0):
                    d1 = data[pos]
                    d2 = data[pos + 1]
                    pos += 2
                    if ev_type == 0x90 and d2 > 0:
                        raw_events.append((tick, trk_idx, "on", ch, d1, d2))
                    elif ev_type == 0x80 or (ev_type == 0x90 and d2 == 0):
                        raw_events.append((tick, trk_idx, "off", ch, d1, 0))
                else:
                    raise ValueError(f"Unsupported MIDI status byte: 0x{status:02X}")

        pos = end

    # Keep only meaningful events and sort by MIDI tick
    raw_events.sort(key=lambda e: (e[0], 0 if e[2] == "tempo" else (1 if e[2] == "prog" else (2 if e[2] == "off" else 3))))
    return tpqn, raw_events


# ---------------------------------------------------------------------------
# Embedded 8-bit GBA-Friendly Instrument & Drum Synthesis
# ---------------------------------------------------------------------------
def clamp_i8(v: float) -> int:
    return max(-127, min(127, int(round(v))))


def delta_encode(samples: list[int]) -> bytes:
    out = bytearray(len(samples))
    prev = 0
    for i, s in enumerate(samples):
        s_i8 = clamp_i8(s) & 0xFF
        out[i] = (s_i8 - prev) & 0xFF
        prev = s_i8
    return bytes(out)


def make_cycle_wave(fn, length=64, amp=105.0) -> bytes:
    pcm = [clamp_i8(fn(i / length) * amp) for i in range(length)]
    return delta_encode(pcm)


def make_oneshot_kick(length=1800) -> bytes:
    pcm = []
    phase = 0.0
    sr = 16726.0
    for i in range(length):
        t = i / length
        freq = 135.0 * (0.28 ** (t ** 0.7)) + 42.0
        phase += 2.0 * math.pi * freq / sr
        env = (1.0 - t) ** 1.4
        click = 0.25 * (1.0 - min(1.0, i / 45.0))
        pcm.append(clamp_i8((math.sin(phase) + click) * env * 115.0))
    return delta_encode(pcm)


def make_oneshot_snare(length=2000) -> bytes:
    rng = random.Random(1337)
    pcm = []
    phase = 0.0
    sr = 16726.0
    lp = 0.0
    for i in range(length):
        t = i / length
        freq = 195.0 - 70.0 * t
        phase += 2.0 * math.pi * freq / sr
        body = math.sin(phase) * ((1.0 - t) ** 2.6) * 0.55
        n = rng.uniform(-1.0, 1.0)
        lp = lp * 0.35 + n * 0.65
        noise = lp * ((1.0 - t) ** 1.6) * 0.75
        pcm.append(clamp_i8((body + noise) * 110.0))
    return delta_encode(pcm)


def make_oneshot_hat(length=950, decay=2.4) -> bytes:
    rng = random.Random(4242)
    pcm = []
    prev_n = 0.0
    for i in range(length):
        t = i / length
        n = rng.uniform(-1.0, 1.0)
        hp = (n - prev_n) * 0.65
        prev_n = n
        env = (1.0 - t) ** decay
        pcm.append(clamp_i8(hp * env * 105.0))
    return delta_encode(pcm)


def make_oneshot_tom(length=2000) -> bytes:
    pcm = []
    phase = 0.0
    sr = 16726.0
    for i in range(length):
        t = i / length
        freq = 220.0 * (0.55 ** t) + 75.0
        phase += 2.0 * math.pi * freq / sr
        env = (1.0 - t) ** 1.5
        pcm.append(clamp_i8(math.sin(phase) * env * 110.0))
    return delta_encode(pcm)


def build_instruments(gain: float):
    # (name, pcm_bytes, loop, rel_note, finetune, vol_env_points, sustain_pt, fadeout)
    # 64-sample cycle at rel_note=12, finetune=+2 plays at ~16726/64 = 261.58 Hz on C-4!
    def sc(x):
        return max(0.2, min(1.2, gain)) * x

    insts = [
        # 1: Keys / Piano (25% pulse + subtle triangle)
        (
            "Keys",
            make_cycle_wave(lambda p: (0.75 if p < 0.25 else -0.25) * 0.75 + math.sin(2 * math.pi * p) * 0.35, 64, sc(102)),
            True, 12, 2,
            [(0, 64), (10, 46), (48, 22), (72, 0)], 2, 700,
        ),
        # 2: Pluck / Guitar (12.5% pulse + triangle)
        (
            "Pluck",
            make_cycle_wave(lambda p: (0.85 if p < 0.125 else -0.15) * 0.70 + (1.0 - 4.0 * abs(p - 0.5)) * 0.40, 64, sc(100)),
            True, 12, 2,
            [(0, 64), (6, 44), (28, 16), (44, 0)], 2, 900,
        ),
        # 3: Bass (sawtooth + strong fundamental)
        (
            "Bass",
            make_cycle_wave(lambda p: (1.0 - 2.0 * p) * 0.55 + math.sin(2 * math.pi * p) * 0.55, 64, sc(108)),
            True, 12, 2,
            [(0, 64), (12, 54), (48, 44), (64, 0)], 2, 800,
        ),
        # 4: Pad / Strings (warm triangle + 2nd harmonic)
        (
            "Pad",
            make_cycle_wave(lambda p: (1.0 - 4.0 * abs(p - 0.5)) * 0.75 + math.sin(4 * math.pi * p) * 0.22, 64, sc(92)),
            True, 12, 2,
            [(0, 0), (8, 60), (20, 60), (42, 0)], 2, 450,
        ),
        # 5: Lead / Brass (50% square + slight harmonic edge)
        (
            "Lead",
            make_cycle_wave(lambda p: (1.0 if p < 0.5 else -1.0) * 0.70 + math.sin(2 * math.pi * p) * 0.25, 64, sc(96)),
            True, 12, 2,
            [(0, 64), (6, 56), (36, 52), (52, 0)], 2, 600,
        ),
        # 6: Kick
        ("Kick", make_oneshot_kick(), False, 12, 0, [(0, 64), (14, 0)], None, 0),
        # 7: Snare
        ("Snare", make_oneshot_snare(), False, 12, 0, [(0, 64), (16, 0)], None, 0),
        # 8: Closed Hat
        ("HatClosed", make_oneshot_hat(900, 2.8), False, 12, 0, [(0, 56), (9, 0)], None, 0),
        # 9: Open Hat / Crash
        ("HatOpen", make_oneshot_hat(2600, 1.5), False, 12, 0, [(0, 52), (24, 0)], None, 0),
        # 10: Tom / Perc
        ("Tom", make_oneshot_tom(), False, 12, 0, [(0, 64), (16, 0)], None, 0),
    ]
    return insts


def gm_program_to_inst(prog: int) -> int:
    if 0 <= prog <= 23:
        return 1  # Keys
    if 24 <= prog <= 31 or prog in (46,) or 104 <= prog <= 111:
        return 2  # Pluck / Guitar
    if 32 <= prog <= 39:
        return 3  # Bass
    if 40 <= prog <= 55 or 88 <= prog <= 103:
        return 4  # Strings / Pad
    return 5      # Lead / Brass


def drum_note_to_inst_and_note(midi_note: int) -> tuple[int, int]:
    if midi_note in (35, 36):
        return 6, 49
    if midi_note in (38, 39, 40):
        return 7, 49
    if midi_note in (42, 44, 54, 69, 70):
        return 8, 49
    if midi_note in (46, 49, 51, 52, 55, 57, 59):
        return 9, 49
    # Toms / misc perc
    pitch = max(37, min(61, midi_note - 11))
    return 10, pitch


def midi_note_to_xm(midi_note: int) -> int:
    n = midi_note - 11  # MIDI 60 (C4) -> XM 49 (C-4)
    while n < 1:
        n += 12
    while n > 96:
        n -= 12
    return n


# ---------------------------------------------------------------------------
# XM Binary Packing & Writer
# ---------------------------------------------------------------------------
def pack_pattern(rows: list[list[tuple[int, int, int, int, int]]], n_channels: int) -> bytes:
    buf = bytearray()
    for row in rows:
        for ch in range(n_channels):
            note, inst, vol, fx, param = row[ch]
            if note == 0 and inst == 0 and vol == 0 and fx == 0 and param == 0:
                buf.append(0x80)
            else:
                mask = 0x80
                if note:  mask |= 0x01
                if inst:  mask |= 0x02
                if vol:   mask |= 0x04
                if fx:    mask |= 0x08
                if param: mask |= 0x10
                buf.append(mask)
                if note:  buf.append(note & 0xFF)
                if inst:  buf.append(inst & 0xFF)
                if vol:   buf.append(vol & 0xFF)
                if fx:    buf.append(fx & 0xFF)
                if param: buf.append(param & 0xFF)
    return bytes(buf)


def build_xm(midi_path: Path, xm_path: Path, max_channels: int, rpb: int, gain: float):
    tpqn, events = parse_midi(midi_path)
    if not events:
        raise ValueError("MIDI file contains no events.")

    ticks_per_row = max(1.0, tpqn / float(rpb))
    speed = 6 if rpb <= 4 else 3  # 4 rpb @ speed 6 -> XM BPM == MIDI BPM; 8 rpb @ speed 3 -> XM BPM == MIDI BPM

    # Determine initial BPM from any tick-0 tempo event, else 120 BPM
    init_bpm = 120
    for tick, _, kind, _, a, _ in events:
        if tick == 0 and kind == "tempo":
            init_bpm = max(32, min(255, int(round(60_000_000.0 / a))))
            break

    def row_of(tick: int) -> int:
        return int(round(tick / ticks_per_row))

    last_note_row = 0
    for tick, _, kind, _, _, _ in events:
        if kind in ("on", "off"):
            r = row_of(tick)
            if r > last_note_row:
                last_note_row = r

    bar_rows = max(4, rpb * 4)
    total_rows = ((last_note_row + bar_rows) // bar_rows) * bar_rows
    if total_rows < bar_rows:
        total_rows = bar_rows
    max_supported_rows = 256 * 64
    if total_rows > max_supported_rows:
        total_rows = max_supported_rows

    # Allocate pattern row grid: [row][ch] = (note, inst, vol, fx, param)
    grid = [[(0, 0, 0, 0, 0) for _ in range(max_channels)] for _ in range(total_rows)]

    # Channel state: active (midi_ch, midi_note, start_row, released)
    ch_state = [None] * max_channels
    midi_prog = [0] * 16
    last_bpm = init_bpm

    def alloc_channel(target_row: int) -> int:
        # 1. Prefer completely free channel unused on target_row
        for c in range(max_channels):
            if ch_state[c] is None and grid[target_row][c][0] == 0:
                return c
        # 2. Prefer already released channel
        best = None
        for c in range(max_channels):
            st = ch_state[c]
            if st is not None and st[3]:  # released
                if best is None or st[2] < ch_state[best][2]:
                    best = c
        if best is not None:
            return best
        # 3. Steal oldest note (prefer non-bass over bass if possible)
        best = 0
        for c in range(1, max_channels):
            st = ch_state[c]
            bst = ch_state[best]
            if st is not None and bst is not None and st[2] < bst[2]:
                best = c
        return best

    for tick, _, kind, mch, a, b in events:
        r = row_of(tick)
        if r >= total_rows:
            continue

        if kind == "tempo":
            bpm = max(32, min(255, int(round(60_000_000.0 / a))))
            if bpm != last_bpm:
                last_bpm = bpm
                # Place Fxx on first channel whose fx slot is free on row r
                for c in range(max_channels):
                    n, i, v, fx, pr = grid[r][c]
                    if fx == 0:
                        grid[r][c] = (n, i, v, 0x0F, bpm)
                        break
        elif kind == "prog":
            midi_prog[mch] = a
        elif kind == "on":
            midi_note = a
            vel = b
            is_drum = (mch == 9)
            if is_drum:
                inst, xm_note = drum_note_to_inst_and_note(midi_note)
            else:
                inst = gm_program_to_inst(midi_prog[mch])
                xm_note = midi_note_to_xm(midi_note)

            xm_vol = 0x10 + max(1, min(64, int(round(vel * 64.0 / 127.0))))
            xc = alloc_channel(r)
            _, _, _, fx, pr = grid[r][xc]
            grid[r][xc] = (xm_note, inst, xm_vol, fx, pr)
            ch_state[xc] = (mch, midi_note, r, is_drum)
        elif kind == "off":
            midi_note = a
            if mch == 9:
                continue  # drums use one-shot envelope
            for c in range(max_channels):
                st = ch_state[c]
                if st is not None and st[0] == mch and st[1] == midi_note and not st[3]:
                    ch_state[c] = (st[0], st[1], st[2], True)
                    if grid[r][c][0] == 0:
                        _, _, v, fx, pr = grid[r][c]
                        grid[r][c] = (97, 0, v, fx, pr)  # 97 = XM Key-Off
                    break

    # Slice into 64-row patterns (trim last pattern to exact end)
    patterns = []
    pos_r = 0
    while pos_r < total_rows:
        end_r = min(total_rows, pos_r + 64)
        patterns.append(grid[pos_r:end_r])
        pos_r = end_r

    num_patterns = len(patterns)
    if num_patterns > 256:
        patterns = patterns[:256]
        num_patterns = 256

    insts = build_instruments(gain)
    num_insts = len(insts)

    title = midi_path.stem.encode("ascii", "replace")[:20].ljust(20, b"\x00")
    order_table = bytearray(256)
    for i in range(num_patterns):
        order_table[i] = i

    out = bytearray()
    # XM Header (60 + 276 = 336 bytes)
    out += struct.pack(
        "<17s20sB20sH",
        b"Extended Module: ",
        title,
        0x1A,
        b"FastTracker v2.00   ",
        0x0104,
    )
    out += struct.pack(
        "<IHHHHHHHH256s",
        276,
        num_patterns,
        0,
        max_channels,
        num_patterns,
        num_insts,
        1,          # Linear frequency table
        speed,
        init_bpm,
        bytes(order_table),
    )

    # Patterns
    for pat in patterns:
        packed = pack_pattern(pat, max_channels)
        out += struct.pack("<IBHH", 9, 0, len(pat), len(packed))
        out += packed

    # Instruments + Samples
    for iname, sdata, loop, rel_note, finetune, env_pts, sustain_pt, fadeout in insts:
        iname_b = iname.encode("ascii", "replace")[:22].ljust(22, b"\x00")
        vol_env = bytearray(48)
        for idx, (ex, ey) in enumerate(env_pts[:12]):
            struct.pack_into("<HH", vol_env, idx * 4, ex, ey)
        vol_type = 1 | (2 if sustain_pt is not None else 0)
        vol_sus = sustain_pt if sustain_pt is not None else 0

        out += struct.pack("<I22sBH", 263, iname_b, 0, 1)
        out += struct.pack(
            "<I96s48s48s14BH22s",
            40,
            b"\x00" * 96,
            bytes(vol_env),
            b"\x00" * 48,
            len(env_pts),
            0,          # pan_num_points
            vol_sus,
            0, 0,       # vol loop start/end
            0, 0, 0,    # pan sustain/loop start/end
            vol_type,
            0,          # pan_type
            0, 0, 0, 0, # vibrato
            fadeout,
            b"\x00" * 22,
        )

        # Sample header (40 bytes)
        slen = len(sdata)
        loop_start = 0
        loop_len = slen if loop else 0
        stype = 1 if loop else 0
        out += struct.pack(
            "<IIIBbBBbB22s",
            slen,
            loop_start,
            loop_len,
            64,
            finetune,
            stype,
            128,
            rel_note,
            0,
            iname_b,
        )
        out += sdata

    xm_path.parent.mkdir(parents=True, exist_ok=True)
    xm_path.write_bytes(out)
    print(f"[OK] {midi_path} -> {xm_path} ({len(out)} bytes, {num_patterns} patterns, {max_channels} ch, {init_bpm} BPM)")


def main():
    ap = argparse.ArgumentParser(description="Convert MIDI (.mid) to FastTracker II (.xm) for Butano/Maxmod.")
    ap.add_argument("input_mid", type=Path, help="Input .mid file")
    ap.add_argument("output_xm", type=Path, help="Output .xm file")
    ap.add_argument("--channels", type=int, default=10, help="XM channel count (4..16, default 10)")
    ap.add_argument("--rpb", type=int, default=4, choices=[4, 8], help="Rows per beat: 4 (16ths) or 8 (32nds)")
    ap.add_argument("--gain", type=float, default=1.0, help="Melodic instrument volume multiplier (default 1.0)")
    args = ap.parse_args()

    ch = max(4, min(16, args.channels))
    if ch % 2 == 1:
        ch += 1
    build_xm(args.input_mid, args.output_xm, ch, args.rpb, args.gain)


if __name__ == "__main__":
    main()
