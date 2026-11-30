#!/usr/bin/env python3
import copy
import glob
import json
import os
import re
import struct
import subprocess
import threading
import tkinter as tk
from tkinter import colorchooser, filedialog, messagebox, simpledialog, ttk

T = 16

METATILES = [
    (0,  "EMPTY",         "SOLID",  0),
    (1,  "GRASS",         "FLAT",   0),
    (2,  "FLOWER",        "FLAT",   0),
    (3,  "PATH",          "FLAT",   0),
    (4,  "STONE",         "FLAT",   0),
    (5,  "WATER",         "SOLID",  0),
    (6,  "FENCE_FLAT",    "SOLID",  0),
    (7,  "SIGN",          "SOLID",  0),

    (8,  "CLIFF_WALL_L",  "SOLID",  0),
    (9,  "CLIFF_WALL_M",  "SOLID",  0),
    (10, "CLIFF_WALL_R",  "SOLID",  0),
    (11, "CLIFF_SIDE_L",  "SOLID",  0),
    (12, "CLIFF_SIDE_R",  "SOLID",  0),
    (13, "CLIFF_TOP_N",   "SOLID",  0),
    (14, "CLIFF_GRASS_1", "FLAT",   1),
    (15, "CLIFF_GRASS_2", "FLAT",   2),

    (16, "CLIFF_GRASS_3", "FLAT",   3),
    (17, "STAIRS_0->1",   "STAIRS", 0),
    (18, "STAIRS_1->2",   "STAIRS", 1),
    (19, "STAIRS_2->3",   "STAIRS", 2),
    (20, "RAMP_E_0->1",   "STAIRS", 0),
    (21, "RAMP_W_0->1",   "STAIRS", 0),
    (22, "RAMP_E_1->2",   "STAIRS", 1),
    (23, "RAMP_W_1->2",   "STAIRS", 1),

    (24, "BRIDGE_L",      "BRIDGE", 1),
    (25, "BRIDGE_M",      "BRIDGE", 1),
    (26, "BRIDGE_R",      "BRIDGE", 1),
    (27, "BRIDGE_SHADE",  "FLAT",   0),
    (28, "RAMP_E_2->3",   "STAIRS", 2),
    (29, "RAMP_W_2->3",   "STAIRS", 2),
    (30, "WARP_PAD",      "FLAT",   0),
    (31, "CLIFF_PATH_1",  "FLAT",   1),

    (32, "ROOF_TL",       "ROOF",   0),
    (33, "ROOF_TM",       "ROOF",   0),
    (34, "ROOF_TR",       "ROOF",   0),
    (35, "ROOF_CHIM",     "ROOF",   0),
    (36, "ROOF_BL",       "SOLID",  0),
    (37, "ROOF_BM",       "SOLID",  0),
    (38, "ROOF_BR",       "SOLID",  0),
    (39, "ROOF_WIN",      "SOLID",  0),
    (40, "HOUSE_WL",      "SOLID",  0),
    (41, "HOUSE_DOOR",    "FLAT",   0),
    (42, "HOUSE_WR",      "SOLID",  0),
    (43, "HOUSE_TRIM",    "SOLID",  0),
]
DEFAULT_METATILES = list(METATILES)
TILES_CONFIG_PATH = "maps/tiles.json"

def metatile_bmp_xy(mt):
    col = (mt % 8) + (8 if mt >= 128 else 0)
    row = (mt // 8) % 16
    return col * 16, row * 16

def load_tiles_config():
    if os.path.isfile(TILES_CONFIG_PATH):
        try:
            data = json.load(open(TILES_CONFIG_PATH, "r", encoding="utf-8"))
            loaded = [(int(t["id"]), str(t["name"]), str(t["kind"]), int(t["level"])) for t in data]
            loaded.sort(key=lambda x: x[0])
            METATILES[:] = loaded
        except Exception:
            METATILES[:] = list(DEFAULT_METATILES)
    else:
        METATILES[:] = list(DEFAULT_METATILES)
        save_tiles_config()
    MT_INFO.clear()
    for m in METATILES:
        MT_INFO[m[0]] = m

def save_tiles_config():
    os.makedirs("maps", exist_ok=True)
    METATILES.sort(key=lambda x: x[0])
    MT_INFO.clear()
    for m in METATILES:
        MT_INFO[m[0]] = m
    data = [{"id": m[0], "name": m[1], "kind": m[2], "level": m[3]} for m in METATILES]
    json.dump(data, open(TILES_CONFIG_PATH, "w", encoding="utf-8"), indent=2)

MT_INFO = {m[0]: m for m in METATILES}

OBJECT_PRESETS = {
    "Sign (tile)":      dict(name="SIGN:",     sprite=None,          frame=0, anim=1, speed=12, anchor_dy=0,   hw=8,  hu=8,  hd=8,  node_text="Write sign text here."),
    "Fountain (64x64)": dict(name="FOUNTAIN:", sprite="ow_fountain", frame=0, anim=2, speed=14, anchor_dy=-22, hw=24, hu=22, hd=2,  node_text="The fountain sparkles!"),
    "Supply Crate":     dict(name="CRATE:",    sprite="ow_props",    frame=0, anim=1, speed=10, anchor_dy=-10, hw=10, hu=10, hd=2,  node_text="A sturdy supply crate."),
    "Treasure Chest":   dict(name="CHEST:",    sprite="ow_props",    frame=1, anim=1, speed=10, anchor_dy=-10, hw=10, hu=10, hd=2,  node_text="An old chest!"),
    "Campfire":         dict(name="CAMPFIRE:", sprite="ow_props",    frame=2, anim=2, speed=10, anchor_dy=-10, hw=10, hu=10, hd=2,  node_text="A warm crackling campfire.", night=False),
    "Hero Statue":      dict(name="STATUE:",   sprite="ow_props",    frame=4, anim=1, speed=10, anchor_dy=-10, hw=10, hu=10, hd=2,  node_text="A stone monument.", night=False),
    "Fence H (32px)":   dict(name="",          sprite="ow_fence",    frame=0, anim=1, speed=12, anchor_dy=-12, hw=16, hu=6,  hd=2,  node_text=""),
    "Fence H (16px)":   dict(name="",          sprite="ow_fence",    frame=1, anim=1, speed=12, anchor_dy=-12, hw=8,  hu=6,  hd=2,  node_text=""),
    "Fence V (32px)":   dict(name="",          sprite="ow_fence",    frame=2, anim=1, speed=12, anchor_dy=-12, hw=5,  hu=24, hd=2,  node_text=""),
}

LIGHT_PRESETS = {
    "Warm Fire":     dict(radius=92,  r=31, g=24, b=6,  flicker=True),
    "House Lamp":    dict(radius=96,  r=31, g=26, b=10, flicker=False),
    "Fountain Glow": dict(radius=100, r=28, g=29, b=18, flicker=False),
    "Torch":         dict(radius=64,  r=31, g=26, b=8,  flicker=True),
    "Cool Blue":     dict(radius=80,  r=10, g=22, b=31, flicker=False),
}

DEFAULT_WORLD_LIGHTS = [
    {"x": 28*T+8, "y": 19*T+8, "level": 0, "radius": 92,  "r": 31, "g": 24, "b": 6,  "flicker": True},
    {"x": 41*T+8, "y": 41*T+4, "level": 0, "radius": 96,  "r": 31, "g": 26, "b": 10, "flicker": False},
    {"x": 35*T+8, "y": 36*T,   "level": 0, "radius": 100, "r": 28, "g": 29, "b": 18, "flicker": False},
    {"x": 16*T+8, "y": 21*T+8, "level": 1, "radius": 64,  "r": 31, "g": 26, "b": 8,  "flicker": True},
    {"x": 29*T+8, "y":  5*T+8, "level": 3, "radius": 80,  "r": 31, "g": 27, "b": 12, "flicker": False},
]

# ---------------------------------------------------------------------------
# BMP Loader -> tk.PhotoImage
# ---------------------------------------------------------------------------
def load_bmp_rgba(path):
    data = open(path, "rb").read()
    pix_off = struct.unpack_from("<I", data, 10)[0]
    dib_sz  = struct.unpack_from("<I", data, 14)[0]
    w, h    = struct.unpack_from("<ii", data, 18)
    bpp     = struct.unpack_from("<H", data, 28)[0]
    top_down = h < 0
    h = abs(h)
    pal_off = 14 + dib_sz
    pal = []
    if bpp <= 8:
        ncols = 16 if bpp == 4 else 256
        for i in range(ncols):
            b, g, r, _ = struct.unpack_from("<BBBB", data, pal_off + i * 4)
            pal.append(f"#{r:02x}{g:02x}{b:02x}")

    row_bytes = ((w * bpp + 31) // 32) * 4
    out = [[None] * w for _ in range(h)]
    for row_i in range(h):
        y = row_i if top_down else (h - 1 - row_i)
        base = pix_off + row_i * row_bytes
        for x in range(w):
            if bpp == 4:
                byte = data[base + x // 2]
                idx = (byte >> 4) if (x % 2 == 0) else (byte & 0xF)
                out[y][x] = None if idx == 0 else pal[idx]
            elif bpp == 8:
                idx = data[base + x]
                out[y][x] = None if idx == 0 else pal[idx]
            elif bpp in (24, 32):
                step = bpp // 8
                b, g, r = data[base + x * step:base + x * step + 3]
                if (r, g, b) != (255, 0, 255):
                    out[y][x] = f"#{r:02x}{g:02x}{b:02x}"
    return w, h, out

def load_png_16x16_rgba(path):
    try:
        from PIL import Image
        im = Image.open(path).convert("RGBA")
        if im.size != (16, 16):
            raise ValueError(f"Expected 16x16 PNG, got {im.size[0]}x{im.size[1]}")
        px = im.load()
        return [[px[x, y] for x in range(16)] for y in range(16)]
    except ImportError:
        img = tk.PhotoImage(file=path)
        if (img.width(), img.height()) != (16, 16):
            raise ValueError(f"Expected 16x16 PNG, got {img.width()}x{img.height()}")
        out = []
        for y in range(16):
            row = []
            for x in range(16):
                if img.transparency_get(x, y):
                    row.append((255, 0, 255, 0))
                else:
                    c = img.get(x, y)
                    r, g, b = (int(v) for v in c.split()) if isinstance(c, str) else (int(c[0]), int(c[1]), int(c[2]))
                    row.append((r, g, b, 255))
            out.append(row)
        return out

def write_tile_to_bmp(bmp_path, mt, rgba_16x16=None):
    data = bytearray(open(bmp_path, "rb").read())
    pix_off = struct.unpack_from("<I", data, 10)[0]
    dib_sz  = struct.unpack_from("<I", data, 14)[0]
    w, h    = struct.unpack_from("<ii", data, 18)
    bpp     = struct.unpack_from("<H", data, 28)[0]
    comp    = struct.unpack_from("<I", data, 30)[0]
    if comp != 0:
        raise ValueError("Compressed BMPs are not supported for ow_tileset.bmp.")
    top_down = h < 0
    h = abs(h)
    x0, y0 = metatile_bmp_xy(mt)
    if x0 + 16 > w or y0 + 16 > h:
        raise ValueError(f"Tile ID {mt} ({x0},{y0}) is outside {w}x{h} tileset.")

    row_bytes = ((w * bpp + 31) // 32) * 4
    pal_off = 14 + dib_sz

    if bpp in (4, 8):
        ncols = 16 if bpp == 4 else 256
        pal_rgb = []
        for i in range(ncols):
            b, g, r, _ = struct.unpack_from("<BBBB", data, pal_off + i * 4)
            pal_rgb.append((r, g, b))

        used_indices = set()
        for sy in range(h):
            wy = sy if top_down else (h - 1 - sy)
            base = pix_off + sy * row_bytes
            for sx in range(w):
                if x0 <= sx < x0 + 16 and y0 <= wy < y0 + 16:
                    continue
                if bpp == 4:
                    byte = data[base + sx // 2]
                    idx = (byte >> 4) if (sx % 2 == 0) else (byte & 0xF)
                else:
                    idx = data[base + sx]
                if idx != 0:
                    used_indices.add(idx)

        def pick_index(r, g, b, a):
            if a < 128 or (r, g, b) == (255, 0, 255):
                return 0
            for i in range(1, ncols):
                if (i in used_indices or pal_rgb[i] != (0, 0, 0)) and pal_rgb[i] == (r, g, b):
                    used_indices.add(i)
                    return i
            for i in range(1, ncols):
                if i not in used_indices:
                    pal_rgb[i] = (r, g, b)
                    struct.pack_into("<BBBB", data, pal_off + i * 4, b, g, r, 0)
                    used_indices.add(i)
                    return i
            best_i = 1
            best_d = 10**9
            for i in range(1, ncols):
                pr, pg, pb = pal_rgb[i]
                d = (r - pr) ** 2 + (g - pg) ** 2 + (b - pb) ** 2
                if d < best_d:
                    best_d = d
                    best_i = i
            return best_i

        for ty in range(16):
            wy = y0 + ty
            row_i = wy if top_down else (h - 1 - wy)
            base = pix_off + row_i * row_bytes
            for tx in range(16):
                idx = 0 if rgba_16x16 is None else pick_index(*rgba_16x16[ty][tx])
                px = x0 + tx
                if bpp == 4:
                    bi = base + px // 2
                    if px % 2 == 0:
                        data[bi] = (data[bi] & 0x0F) | ((idx & 0xF) << 4)
                    else:
                        data[bi] = (data[bi] & 0xF0) | (idx & 0xF)
                else:
                    data[base + px] = idx & 0xFF
    elif bpp in (24, 32):
        step = bpp // 8
        for ty in range(16):
            wy = y0 + ty
            row_i = wy if top_down else (h - 1 - wy)
            base = pix_off + row_i * row_bytes
            for tx in range(16):
                if rgba_16x16 is None or rgba_16x16[ty][tx][3] < 128:
                    r, g, b = 255, 0, 255
                else:
                    r, g, b, _ = rgba_16x16[ty][tx]
                off = base + (x0 + tx) * step
                data[off] = b; data[off + 1] = g; data[off + 2] = r
    else:
        raise ValueError(f"Unsupported BMP bpp: {bpp}")

    open(bmp_path, "wb").write(data)

def sanitize_mt_ident(name, used):
    clean = re.sub(r'[^A-Z0-9_]', '_', name.strip().upper())
    clean = re.sub(r'_+', '_', clean).strip('_') or "TILE"
    if clean[0].isdigit():
        clean = "T_" + clean
    ident = f"MT_{clean}"
    base = ident
    n = 2
    while ident in used:
        ident = f"{base}_{n}"
        n += 1
    used.add(ident)
    return ident

def export_terrain_header():
    if not os.path.isfile("include/game_terrain.h"):
        return
    gt = open("include/game_terrain.h", "r", encoding="utf-8").read()
    used_idents = set()
    enum_lines = []
    case_lines = []
    kind_map = {
        "SOLID":  "TK_SOLID",
        "FLAT":   "TK_FLAT",
        "STAIRS": "TK_STAIRS",
        "BRIDGE": "TK_BRIDGE",
        "ROOF":   "TK_ROOF",
    }
    for tid, name, kind, lvl in sorted(METATILES, key=lambda m: m[0]):
        ident = sanitize_mt_ident(name, used_idents)
        enum_lines.append(f"        {ident} = {tid},")
        tk = kind_map.get(kind, "TK_SOLID")
        case_lines.append(f"            case {ident}: return {{ {tk}, {int(lvl)} }};")

    new_enum = "    enum MetatileId : uint8_t\n    {\n" + "\n".join(enum_lines) + "\n    };"
    new_func = (
        "    constexpr MetatileInfo metatile_info(uint8_t id)\n"
        "    {\n"
        "        switch(id)\n"
        "        {\n"
        + "\n".join(case_lines)
        + "\n            default: return { TK_SOLID, 0 };\n"
        "        }\n"
        "    }"
    )
    gt = re.sub(r'    enum MetatileId : uint8_t\s*\{.*?\n    \};', lambda _m: new_enum, gt, count=1, flags=re.S)
    gt = re.sub(r'    constexpr MetatileInfo metatile_info\(uint8_t id\)\s*\{.*?\n    \}', lambda _m: new_func, gt, count=1, flags=re.S)
    open("include/game_terrain.h", "w", encoding="utf-8", newline="\n").write(gt)

def make_tk_image(pixels_2d, x0, y0, w, h, scale=1, opaque_fallback=None):
    img = tk.PhotoImage(width=w * scale, height=h * scale)
    for sy in range(h):
        row = pixels_2d[y0 + sy]
        runs = []
        cur_x = None
        cur_cols = []
        for sx in range(w):
            col = row[x0 + sx] or opaque_fallback
            if col is not None:
                if cur_x is None:
                    cur_x = sx
                cur_cols.extend([col] * scale)
            else:
                if cur_x is not None:
                    runs.append((cur_x * scale, "{" + " ".join(cur_cols) + "}"))
                    cur_x = None
                    cur_cols = []
        if cur_x is not None:
            runs.append((cur_x * scale, "{" + " ".join(cur_cols) + "}"))
        for rx, rstr in runs:
            for dy in range(scale):
                img.put(rstr, to=(rx, sy * scale + dy))
    return img

# ---------------------------------------------------------------------------
# Default / Blank World Builders
# ---------------------------------------------------------------------------
def build_default_world():
    w, h = 64, 64
    ground = [1] * (w * h)
    over   = [0] * (w * h)

    def sg(x, y, mt):
        if 0 <= x < w and 0 <= y < h: ground[y * w + x] = mt
    def so(x, y, mt):
        if 0 <= x < w and 0 <= y < h: over[y * w + x] = mt
    def fg(x0, y0, x1, y1, mt):
        for y in range(y0, y1 + 1):
            for x in range(x0, x1 + 1): sg(x, y, mt)
    def plateau(x0, y0, x1, y1, grass_mt):
        fg(x0, y0, x1, y1, grass_mt)
        for x in range(x0 + 1, x1):
            sg(x, y0, 13); sg(x, y1, 9)
        for y in range(y0 + 1, y1):
            sg(x0, y, 11); sg(x1, y, 12)
        sg(x0, y0, 11); sg(x1, y0, 12); sg(x0, y1, 8); sg(x1, y1, 10)

    for y in range(2, 62, 5):
        for x in range(3 + (y % 7), 61, 9):
            sg(x, y, 2)

    fg(0, 0, 63, 1, 5); fg(0, 62, 63, 63, 5); fg(0, 2, 1, 61, 5); fg(62, 2, 63, 61, 5)
    fg(0, 32, 3, 33, 3); sg(0, 32, 30); sg(0, 33, 30)
    fg(60, 32, 63, 33, 3); sg(63, 32, 30); sg(63, 33, 30)

    fg(4, 32, 59, 33, 3)
    fg(31, 30, 40, 38, 4)
    sg(30, 31, 7); sg(19, 28, 7)

    fg(27, 17, 29, 31, 3); fg(26, 17, 30, 21, 4)

    fg(38, 36, 45, 45, 1); fg(40, 34, 42, 38, 3); fg(41, 34, 41, 45, 3)
    fg(39, 42, 43, 43, 4); sg(39, 41, 2); sg(43, 41, 7)
    so(40, 39, 32); so(41, 39, 33); so(42, 39, 34)
    sg(40, 40, 36); sg(41, 40, 37); sg(42, 40, 38)
    sg(40, 41, 40); sg(41, 41, 41); sg(42, 41, 42)

    fg(10, 39, 17, 44, 5); fg(11, 38, 16, 38, 2)

    plateau(12, 17, 25, 27, 14)
    plateau(31, 17, 46, 27, 14)
    sg(17, 27, 17); sg(18, 27, 17); sg(12, 23, 20); sg(12, 24, 20)
    sg(39, 27, 17); sg(40, 27, 17); sg(46, 22, 21); sg(46, 23, 21)
    fg(17, 28, 18, 31, 3); fg(39, 28, 40, 31, 3)

    sg(25, 22, 31); sg(25, 23, 31); sg(31, 22, 31); sg(31, 23, 31)
    fg(21, 22, 24, 23, 31); fg(32, 22, 35, 23, 31)
    for y in (22, 23):
        so(25, y, 24)
        for x in range(26, 31): so(x, y, 25)
        so(31, y, 26)
        sg(26, y, 12); sg(27, y, 27); sg(28, y, 27); sg(29, y, 27); sg(30, y, 11)

    plateau(18, 10, 40, 16, 15)
    sg(20, 17, 14); sg(21, 17, 14); sg(20, 16, 18); sg(21, 16, 18)
    sg(37, 17, 14); sg(38, 17, 14); sg(37, 16, 18); sg(38, 16, 18)

    plateau(24, 3, 34, 9, 16)
    sg(28, 10, 15); sg(29, 10, 15); sg(28, 9, 19); sg(29, 9, 19)
    sg(34, 6, 29); sg(34, 7, 29); fg(35, 6, 37, 11, 15); sg(35, 10, 15)

    trees = [
        {"x":  5*T, "y": 28*T, "kind": 0, "level": 0}, {"x":  8*T, "y": 26*T, "kind": 0, "level": 0},
        {"x":  6*T, "y": 36*T, "kind": 0, "level": 0}, {"x":  9*T, "y": 35*T, "kind": 0, "level": 0},
        {"x":  5*T, "y": 42*T, "kind": 0, "level": 0}, {"x":  8*T, "y": 47*T, "kind": 0, "level": 0},
        {"x":  7*T, "y": 19*T, "kind": 1, "level": 0}, {"x": 10*T, "y": 14*T, "kind": 1, "level": 0},
        {"x":  6*T, "y": 10*T, "kind": 1, "level": 0},
        {"x": 20*T, "y": 36*T, "kind": 0, "level": 0}, {"x": 23*T, "y": 39*T, "kind": 0, "level": 0},
        {"x": 21*T, "y": 44*T, "kind": 0, "level": 0}, {"x": 26*T, "y": 42*T, "kind": 0, "level": 0},
        {"x": 30*T, "y": 40*T, "kind": 0, "level": 0}, {"x": 34*T, "y": 43*T, "kind": 0, "level": 0},
        {"x": 36*T, "y": 39*T, "kind": 0, "level": 0}, {"x": 46*T, "y": 38*T, "kind": 0, "level": 0},
        {"x": 48*T, "y": 42*T, "kind": 0, "level": 0}, {"x": 45*T, "y": 46*T, "kind": 0, "level": 0},
        {"x": 39*T, "y": 48*T, "kind": 0, "level": 0}, {"x": 32*T, "y": 49*T, "kind": 0, "level": 0},
        {"x": 22*T, "y": 52*T, "kind": 0, "level": 0}, {"x": 14*T, "y": 50*T, "kind": 0, "level": 0},
        {"x": 48*T, "y": 51*T, "kind": 0, "level": 0},
        {"x": 50*T, "y": 29*T, "kind": 0, "level": 0}, {"x": 54*T, "y": 27*T, "kind": 0, "level": 0},
        {"x": 57*T, "y": 30*T, "kind": 0, "level": 0}, {"x": 52*T, "y": 36*T, "kind": 0, "level": 0},
        {"x": 56*T, "y": 38*T, "kind": 0, "level": 0}, {"x": 59*T, "y": 43*T, "kind": 0, "level": 0},
        {"x": 53*T, "y": 46*T, "kind": 0, "level": 0}, {"x": 51*T, "y": 20*T, "kind": 1, "level": 0},
        {"x": 56*T, "y": 15*T, "kind": 1, "level": 0}, {"x": 52*T, "y": 10*T, "kind": 1, "level": 0},
        {"x": 47*T, "y": 11*T, "kind": 1, "level": 0},
        {"x": 15*T, "y": 21*T, "kind": 0, "level": 1}, {"x": 19*T, "y": 20*T, "kind": 0, "level": 1},
        {"x": 15*T, "y": 25*T, "kind": 0, "level": 1}, {"x": 34*T, "y": 20*T, "kind": 0, "level": 1},
        {"x": 42*T, "y": 21*T, "kind": 0, "level": 1}, {"x": 44*T, "y": 25*T, "kind": 0, "level": 1},
        {"x": 36*T, "y": 25*T, "kind": 0, "level": 1},
        {"x": 22*T, "y": 13*T, "kind": 1, "level": 2}, {"x": 25*T, "y": 14*T, "kind": 1, "level": 2},
        {"x": 33*T, "y": 14*T, "kind": 1, "level": 2}, {"x": 37*T, "y": 13*T, "kind": 1, "level": 2},
        {"x": 26*T, "y":  6*T, "kind": 1, "level": 3}, {"x": 32*T, "y":  6*T, "kind": 1, "level": 3},
    ]

    objects = [
        {"preset": "Sign (tile)", "name": "SIGN:", "x": 30*T+8, "y": 31*T+8, "level": 0,
         "text": "Welcome to Central Plaza! West leads to Terrain Test, East leads to Second World, and North climbs the Cliff Bridge Trail.",
         "choices": []},
        {"preset": "Sign (tile)", "name": "SIGN:", "x": 43*T+8, "y": 41*T+8, "level": 0,
         "text": "WAFFLES' HOUSE - A cozy cottage in the valley. Step inside anytime to see Harue and Dain!",
         "choices": []},
        {"preset": "Sign (tile)", "name": "SIGN:", "x": 19*T+8, "y": 28*T+8, "level": 0,
         "text": "CLIFF TRAIL: Climb 3 elevation levels to reach the summit! Cross the Lv.1 bridge, or walk right underneath it on Lv.0.",
         "choices": []},
        {"preset": "Fountain (64x64)", "name": "FOUNTAIN:", "x": 35*T+8, "y": 36*T+12, "level": 0,
         "text": "The Central Plaza Fountain sparkles with cool spring water. Make a wish?",
         "choices": [["Toss coin", "Plink! You tossed a shiny coin into the clear basin. Good luck awaits!"],
                     ["Just admire", "You watch the water dance in the breeze."]]},
        {"preset": "Supply Crate", "name": "CRATE:", "x": 39*T+8, "y": 43*T, "level": 0,
         "text": "A sturdy supply crate packed with bandages, berries, and spare sparring gloves.", "choices": []},
        {"preset": "Campfire", "name": "CAMPFIRE:", "x": 28*T+8, "y": 19*T+8, "level": 0,
         "text": "A crackling campfire warming the shaded grotto beneath the bridge. Careful not to step in it!", "choices": []},
        {"preset": "Treasure Chest", "name": "CHEST:", "x": 16*T+8, "y": 21*T+8, "level": 1,
         "text": "An old treasure chest resting on the Lv.1 cliff overlook! Open it?",
         "choices": [["Open it", "Creak... Inside is a single shiny pebble! Honestly, kind of a vibe."],
                     ["Leave it", "Better leave it for whoever left it here."]]},
        {"preset": "Hero Statue", "name": "STATUE:", "x": 29*T+8, "y": 5*T+8, "level": 3,
         "text": "SUMMIT MONUMENT (Lv.3): Congratulations on reaching the highest peak in Fluidia!", "choices": []},
    ]

    for wx, wy, lv, short in [
        (32*T, 39*T-2, 0, False), (34*T, 39*T-2, 0, False), (37*T, 39*T-2, 0, False), (39*T, 39*T-2, 0, False),
        (39*T+8, 44*T+8, 0, True), (43*T+8, 44*T+8, 0, True),
        (14*T, 27*T-2, 1, False), (16*T, 27*T-2, 1, False), (20*T, 27*T-2, 1, False), (22*T, 27*T-2, 1, False),
        (34*T, 27*T-2, 1, False), (36*T, 27*T-2, 1, False), (42*T, 27*T-2, 1, False), (44*T, 27*T-2, 1, False),
        (37*T, 21*T, 1, False),
        (24*T, 16*T-2, 2, False), (26*T, 16*T-2, 2, False), (31*T, 16*T-2, 2, False), (33*T, 16*T-2, 2, False),
        (26*T,  9*T-2, 3, False), (32*T,  9*T-2, 3, False),
    ]:
        objects.append({"preset": "Fence H (16px)" if short else "Fence H (32px)",
                        "name": "", "x": wx, "y": wy, "level": lv, "text": "", "choices": []})
    objects.append({"preset": "Fence V (32px)", "name": "", "x": 36*T, "y": 22*T, "level": 1, "text": "", "choices": []})

    warps = [
        {"kind": "door", "tx": 41, "ty": 41, "tw": 1, "th": 1, "dest_map": "MAP_HOUSE",  "dtx": 7,  "dty": 11},
        {"kind": "edge", "tx": 63, "ty": 32, "tw": 1, "th": 2, "dest_map": "MAP_WORLD2", "dtx": 3,  "dty": 32},
        {"kind": "edge", "tx": 0,  "ty": 32, "tw": 1, "th": 2, "dest_map": "MAP_WORLD3", "dtx": 61, "dty": 32},
    ]

    return {
        "ns": "world", "map_id": "MAP_WORLD", "display_name": "Grassy Plains",
        "tiles_w": w, "tiles_h": h, "ground": ground, "over": over,
        "elev": compute_default_elev(ground, over, w, h),
        "trees": trees, "objects": objects, "warps": warps,
        "lights": copy.deepcopy(DEFAULT_WORLD_LIGHTS),
    }

def build_blank_world(ns, map_id, display_name, w=32, h=32):
    ground = [1] * (w * h)
    over = [0] * (w * h)
    for x in range(w):
        ground[x] = 5; ground[(h - 1) * w + x] = 5
    for y in range(h):
        ground[y * w] = 5; ground[y * w + (w - 1)] = 5
    # West edge return warp back to MAP_WORLD
    mid_y = h // 2
    for dy in (0, 1):
        ground[(mid_y + dy) * w + 0] = 30
        ground[(mid_y + dy) * w + 1] = 3
        ground[(mid_y + dy) * w + 2] = 3
    warps = [{"kind": "edge", "tx": 0, "ty": mid_y, "tw": 1, "th": 2, "dest_map": "MAP_WORLD", "dtx": 35, "dty": 34}]
    return {
        "ns": ns, "map_id": map_id, "display_name": display_name,
        "tiles_w": w, "tiles_h": h, "ground": ground, "over": over,
        "elev": compute_default_elev(ground, over, w, h),
        "trees": [], "objects": [], "warps": warps, "lights": []
    }

# ---------------------------------------------------------------------------
# C++ Code Reading & Exporting
# ---------------------------------------------------------------------------
def compute_default_elev(ground, over, w, h):
    elev = [0] * (w * h)
    for i in range(w * h):
        g = ground[i]
        o = over[i]
        info = MT_INFO.get(g, (0, "", "SOLID", 0))
        kind, lv = info[2], info[3]
        if kind == "SOLID":
            lo = 4
        elif kind == "STAIRS":
            lo = 5 + lv
        else:
            lo = lv
        b_lv = 1 if o in (24, 25, 26) else 0
        elev[i] = (b_lv << 4) | lo
    return elev

def ensure_elev(proj):
    w, h = proj["tiles_w"], proj["tiles_h"]
    if "elev" not in proj or len(proj["elev"]) != w * h:
        proj["elev"] = compute_default_elev(proj["ground"], proj["over"], w, h)
    return proj

def ensure_lights(proj):
    if "lights" not in proj:
        proj["lights"] = copy.deepcopy(DEFAULT_WORLD_LIGHTS) if proj.get("map_id") == "MAP_WORLD" else []
    return proj

def read_map_ids():
    if not os.path.isfile("include/game_maps.h"):
        return ["MAP_WORLD", "MAP_WORLD2", "MAP_HOUSE", "MAP_WORLD3"]
    s = open("include/game_maps.h", "r", encoding="utf-8").read()
    m = re.search(r'enum\s+MapId\s*\{([^}]*)\}', s)
    if not m:
        return ["MAP_WORLD", "MAP_WORLD2", "MAP_HOUSE", "MAP_WORLD3"]
    ids = [x.strip() for x in m.group(1).split(',') if x.strip() and x.strip() != "MAP_COUNT"]
    return ids

def cpp_str(s):
    return '"' + s.replace('\\', '\\\\').replace('"', '\\"').replace('\n', '\\n') + '"'

def export_map_header(proj, out_path, ns):
    w, h = proj["tiles_w"], proj["tiles_h"]
    def fmt_arr(arr):
        return "\n".join("        " + ", ".join(f"{arr[row*w + c]:2d}" for c in range(w)) + "," for row in range(h))

    trees = proj["trees"]
    if trees:
        t_lines = "\n".join(f"        {{ {int(t['x']):4d}, {int(t['y']):4d}, {int(t['kind'])}, {int(t['level'])} }}," for t in trees)
        trees_block = f"    constexpr TreeDef trees[] =\n    {{\n{t_lines}\n    }};\n    constexpr int tree_count = sizeof(trees) / sizeof(trees[0]);"
    else:
        trees_block = "    constexpr const TreeDef* trees = nullptr;\n    constexpr int tree_count = 0;"

    guard = f"{ns.upper()}_MAP_H"
    code = f"""#ifndef {guard}
#define {guard}

#include "bn_regular_bg_items_ow_tileset.h"

namespace {ns}
{{
    constexpr int tile_size = 16;
    constexpr int tiles_w = {w};
    constexpr int tiles_h = {h};
    constexpr int pixel_w = tiles_w * tile_size;
    constexpr int pixel_h = tiles_h * tile_size;

    struct WorldMapData
    {{
        uint8_t ground[tiles_w * tiles_h];
        uint8_t over[tiles_w * tiles_h];
        uint8_t elev[tiles_w * tiles_h];
    }};

    constexpr WorldMapData data =
    {{
        {{
{fmt_arr(proj["ground"])}
        }},
        {{
{fmt_arr(proj["over"])}
        }},
        {{
{fmt_arr(ensure_elev(proj)["elev"])}
        }}
    }};

{trees_block}

    constexpr TileMapDef tilemap =
    {{
        &bn::regular_bg_items::ow_tileset,
        data.ground,
        data.over,
        tiles_w,
        tiles_h,
        data.elev,
    }};

    inline bool is_walkable(int px, int py)
    {{
        if(px < 0 || py < 0 || px >= pixel_w || py >= pixel_h) {{ return false; }}
        return (data.elev[(py / tile_size) * tiles_w + (px / tile_size)] & 0xF) != 4;
    }}
}}

#endif
"""
    os.makedirs(os.path.dirname(out_path) or ".", exist_ok=True)
    open(out_path, "w", encoding="utf-8", newline="\n").write(code)

def export_warps_for_project(proj):
    if not os.path.isfile("include/game_maps.h"):
        return
    ns = proj.get("ns", "world")
    gm = open("include/game_maps.h", "r", encoding="utf-8").read()
    arr_name = f"{ns}_warps"
    warps = proj["warps"]
    if warps:
        w_lines = []
        for wp in warps:
            if wp["kind"] == "door":
                w_lines.append(f"        door_warp({wp['tx']}, {wp['ty']}, {wp['dest_map']}, {wp['dtx']}, {wp['dty']}),")
            else:
                w_lines.append(f"        edge_warp({wp['tx']}, {wp['ty']}, {wp['th']}, {wp['dest_map']}, {wp['dtx']}, {wp['dty']}),")
        new_warps = f"    constexpr Warp {arr_name}[] =\n    {{\n" + "\n".join(w_lines) + "\n    };"
        pat = rf'    constexpr Warp {re.escape(arr_name)}\[\]\s*=\s*\{{[^}}]*\}};'
        if re.search(pat, gm, flags=re.S):
            gm = re.sub(pat, new_warps, gm, count=1, flags=re.S)
        else:
            idx = gm.rfind("}")
            gm = gm[:idx] + "\n" + new_warps + "\n" + gm[idx:]
        open("include/game_maps.h", "w", encoding="utf-8", newline="\n").write(gm)

def normalize_obj_stages(obj):
    if "stages" in obj and obj["stages"]:
        out = []
        for st in obj["stages"]:
            chs = []
            for c in st.get("choices", []):
                if isinstance(c, dict):
                    chs.append({"label": c.get("label", ""), "reply": c.get("reply", ""), "advance": bool(c.get("advance", False))})
                else:
                    chs.append({"label": c[0], "reply": c[1], "advance": bool(c[2]) if len(c) > 2 else False})
            out.append({"text": st.get("text", ""), "advance": bool(st.get("advance", False)), "choices": chs})
        obj["stages"] = out
        return out
    chs = []
    for c in obj.get("choices", []):
        if isinstance(c, dict):
            chs.append({"label": c.get("label", ""), "reply": c.get("reply", ""), "advance": bool(c.get("advance", False))})
        else:
            chs.append({"label": c[0], "reply": c[1], "advance": bool(c[2]) if len(c) > 2 else False})
    stages = [{"text": obj.get("text", ""), "advance": False, "choices": chs}]
    obj["stages"] = stages
    return stages

def export_all_objects(active_proj):
    all_maps = {}
    if os.path.isdir("maps"):
        for p in sorted(glob.glob("maps/*.json")):
            try:
                d = json.load(open(p, "r", encoding="utf-8"))
                all_maps[d.get("map_id", "MAP_WORLD")] = d
            except Exception:
                pass
    all_maps[active_proj.get("map_id", "MAP_WORLD")] = active_proj

    dlg_lines = []
    obj_lines = []
    idx = 0
    for map_id, mproj in all_maps.items():
        for o in mproj.get("objects", []):
            pre = OBJECT_PRESETS[o["preset"]]
            sprite_expr = f"&bn::sprite_items::{pre['sprite']}" if pre["sprite"] else "nullptr"
            name_expr = cpp_str(o["name"]) if o["name"] else "nullptr"
            stages = normalize_obj_stages(o)
            has_content = any(st["text"].strip() or st["choices"] for st in stages)
            node_expr = "nullptr"

            if has_content:
                node_name = f"ed_obj_{idx}_nodes"
                node_expr = node_name
                # Compute starting node index of each stage
                stage_starts = []
                cur_n = 0
                for st in stages:
                    stage_starts.append(cur_n)
                    cur_n += 1 + len(st["choices"])

                node_entries = []
                S = len(stages)
                for si, st in enumerate(stages):
                    chs = st["choices"]
                    if chs:
                        ch_name = f"ed_obj_{idx}_s{si}_choices"
                        ch_items = ", ".join(f"{{ {cpp_str(c['label'])}, {stage_starts[si] + 1 + ci} }}" for ci, c in enumerate(chs))
                        dlg_lines.append(f"    constexpr Choice {ch_name}[] = {{ {ch_items} }};")
                        node_entries.append(f"        ask({cpp_str(st['text'])}, {ch_name}),")
                        for c in chs:
                            next_s = str(stage_starts[si + 1]) if (c.get("advance") and si + 1 < S) else "DLG_KEEP"
                            node_entries.append(f"        say({cpp_str(c['reply'])}, DLG_END, ACT_NONE, {next_s}),")
                    else:
                        next_s = str(stage_starts[si + 1]) if (st.get("advance") and si + 1 < S) else "DLG_KEEP"
                        node_entries.append(f"        say({cpp_str(st['text'])}, DLG_END, ACT_NONE, {next_s}),")

                dlg_lines.append(f"    constexpr DialogueNode {node_name}[] = {{")
                dlg_lines.extend(node_entries)
                dlg_lines.append("    };")

            na_str = "true" if o.get("night_affected", pre.get("night", True)) else "false"
            ox = int(o["x"]); oy = int(o["y"]); ol = int(o["level"])
            ohw = pre["hw"]; ohu = pre["hu"]; ohd = pre["hd"]
            ofr = pre["frame"]; oan = pre["anim"]; osp = pre["speed"]; ody = pre["anchor_dy"]
            obj_lines.append(
                f"        {{ {name_expr}, {map_id}, {ox}, {oy}, {ol}, {node_expr}, 0, "
                f"{sprite_expr}, {ofr}, {oan}, {osp}, {ody}, {ohw}, {ohu}, {ohd}, {na_str} }},"
            )
            idx += 1

    house_bed = '        { "BED:", MAP_HOUSE, 2 * T + 8, 5 * T + 8, 0, house_bed_nodes, 0, nullptr, 0, 1, 12, 0, 8, 8, 8 },'
    go_code = f"""#ifndef GAME_OBJECTS_H
#define GAME_OBJECTS_H

namespace
{{
    struct MapObjectDef
    {{
        const char* name;
        int map;
        int x, y;
        int level;
        const DialogueNode* nodes;
        int start_node = 0;
        const bn::sprite_item* sprite_item = nullptr;
        int sprite_frame = 0;
        int anim_frames = 1;
        int anim_speed = 12;
        int anchor_dy = 0;
        int16_t col_hw = 0;
        int16_t col_hu = 0;
        int16_t col_hd = 0;
        bool night_affected = true;
    }};

    constexpr DialogueNode house_bed_nodes[] =
    {{
        say("A comfy bed in the corner. Tempting... maybe after one more battle!"),
    }};

{chr(10).join(dlg_lines)}

    constexpr MapObjectDef object_defs[] =
    {{
{house_bed}
{chr(10).join(obj_lines)}
    }};
    constexpr int object_count = sizeof(object_defs) / sizeof(object_defs[0]);
    uint8_t obj_start_node[object_count > 0 ? object_count : 1] = {{}};

    inline void init_object_saves()
    {{
        for(int i = 0; i < object_count; ++i)
        {{
            obj_start_node[i] = uint8_t(object_defs[i].start_node);
        }}
    }}

    inline int object_box_dist(const MapObjectDef& o, int px, int py_feet)
    {{
        const int cx = (px < o.x - o.col_hw) ? (o.x - o.col_hw) : ((px > o.x + o.col_hw) ? (o.x + o.col_hw) : px);
        const int cy = (py_feet < o.y - o.col_hu) ? (o.y - o.col_hu) : ((py_feet > o.y + o.col_hd) ? (o.y + o.col_hd) : py_feet);
        return abs_int(px - cx) + abs_int(py_feet - cy);
    }}

    inline const MapObjectDef* object_in_reach(int map_id, int player_x, int player_y, int player_level)
    {{
        const MapObjectDef* best = nullptr;
        int best_dist = 9999;
        const int py = player_y + FEET;

        for(int i = 0; i < object_count; ++i)
        {{
            const MapObjectDef& o = object_defs[i];
            if(o.map != map_id || !o.nodes || o.level != player_level) {{ continue; }}
            const int d = object_box_dist(o, player_x, py);
            if(d <= 16 && d < best_dist)
            {{
                best = &o;
                best_dist = d;
            }}
        }}
        return best;
    }}

    inline bool objects_block(int map_id, int level, int cx, int cy, int nx, int ny)
    {{
        const int cfy = cy + FEET;
        const int nfy = ny + FEET;
        for(int i = 0; i < object_count; ++i)
        {{
            const MapObjectDef& o = object_defs[i];
            if(o.map != map_id || !o.sprite_item || o.col_hw <= 0 || o.level != level) {{ continue; }}

            const bool inside_now = abs_int(nx - o.x) < (o.col_hw + FOOT_HW) &&
                                    nfy >= o.y - o.col_hu && nfy <= o.y + o.col_hd;
            if(!inside_now) {{ continue; }}
            const bool was_inside = abs_int(cx - o.x) < (o.col_hw + FOOT_HW) &&
                                    cfy >= o.y - o.col_hu && cfy <= o.y + o.col_hd;
            if(!was_inside) {{ return true; }}
        }}
        return false;
    }}

    constexpr int MAX_VISIBLE_OBJECTS = 24;

    class ObjectPool
    {{
    public:
        void set_tint(bn::color col, bn::fixed intensity)
        {{
            if(intensity <= 0)
            {{
                for(bn::optional<bn::sprite_palette_ptr>& p : _pals) {{ if(p) {{ p->set_fade(col, 0); }} }}
                return;
            }}
            static const bn::sprite_item* items[3] = {{
                &bn::sprite_items::ow_fountain, &bn::sprite_items::ow_props, &bn::sprite_items::ow_fence
            }};
            for(int k = 0; k < 3; ++k)
            {{
                if(!_pals[k])
                {{
                    if(k == 1)
                    {{
                        if(bn::sprite_palettes::available_colors_count() >= 16)
                        {{
                            _pals[1] = bn::sprite_palette_ptr::create_new(items[1]->palette_item());
                            for(Slot& s : _slots)
                            {{
                                if(s.sprite && s.obj_idx >= 0 && object_defs[s.obj_idx].night_affected && object_defs[s.obj_idx].sprite_item == items[1])
                                {{
                                    s.sprite->set_palette(*_pals[1]);
                                }}
                            }}
                        }}
                    }}
                    else
                    {{
                        for(Slot& s : _slots)
                        {{
                            if(s.sprite && s.obj_idx >= 0 && object_defs[s.obj_idx].night_affected && object_defs[s.obj_idx].sprite_item == items[k])
                            {{
                                _pals[k] = s.sprite->palette();
                                break;
                            }}
                        }}
                    }}
                }}
                if(_pals[k]) {{ _pals[k]->set_fade(col, intensity); }}
            }}
        }}

        void clear()
        {{
            for(bn::optional<bn::sprite_palette_ptr>& p : _pals)
            {{
                if(p) {{ p->set_fade(bn::color(0, 0, 0), 0); p.reset(); }}
            }}
            for(Slot& s : _slots)
            {{
                s.sprite.reset();
                s.obj_idx = -1;
                s.shown_frame = -1;
            }}
        }}

        void update(int map_id, int cam_x, int cam_y, int tick = 0)
        {{
            for(Slot& s : _slots)
            {{
                if(s.obj_idx < 0) {{ continue; }}
                const MapObjectDef& o = object_defs[s.obj_idx];
                if(o.map != map_id || !onscreen(o, cam_x, cam_y))
                {{
                    s.sprite.reset();
                    s.obj_idx = -1;
                    s.shown_frame = -1;
                }}
            }}

            for(int i = 0; i < object_count; ++i)
            {{
                const MapObjectDef& o = object_defs[i];
                if(o.map != map_id || !o.sprite_item || !onscreen(o, cam_x, cam_y)) {{ continue; }}

                if(find_slot(i) < 0)
                {{
                    const int slot_idx = free_slot();
                    if(slot_idx < 0) {{ break; }}
                    Slot& s = _slots[slot_idx];
                    s.obj_idx = i;
                    s.shown_frame = o.sprite_frame;
                    s.sprite = o.sprite_item->create_sprite(0, 0, o.sprite_frame);
                    const int pk = pal_slot_for(o.sprite_item);
                    if(o.night_affected && pk >= 0 && _pals[pk]) {{ s.sprite->set_palette(*_pals[pk]); }}
                    s.sprite->set_bg_priority(map_bg_priority(map_id, o.level));
                    s.sprite->set_z_order(-o.y);
                }}
            }}

            for(Slot& s : _slots)
            {{
                if(s.obj_idx >= 0 && s.sprite)
                {{
                    const MapObjectDef& o = object_defs[s.obj_idx];
                    if(o.anim_frames > 1)
                    {{
                        const int fr = o.sprite_frame + ((tick / o.anim_speed) % o.anim_frames);
                        if(fr != s.shown_frame)
                        {{
                            s.shown_frame = fr;
                            s.sprite->set_tiles(o.sprite_item->tiles_item(), fr);
                        }}
                    }}
                    s.sprite->set_position(o.x - cam_x, o.y + o.anchor_dy - cam_y);
                }}
            }}
        }}

    private:
        struct Slot
        {{
            int obj_idx = -1;
            int shown_frame = -1;
            bn::optional<bn::sprite_ptr> sprite;
        }};

        Slot _slots[MAX_VISIBLE_OBJECTS];
        bn::optional<bn::sprite_palette_ptr> _pals[3];

        static int pal_slot_for(const bn::sprite_item* item)
        {{
            if(item == &bn::sprite_items::ow_fountain) return 0;
            if(item == &bn::sprite_items::ow_props)    return 1;
            if(item == &bn::sprite_items::ow_fence)    return 2;
            return -1;
        }}

        static bool onscreen(const MapObjectDef& o, int cam_x, int cam_y)
        {{
            return abs_int(o.x - cam_x) <= 156 &&
                   o.y >= cam_y - 116 &&
                   o.y <= cam_y + 124;
        }}

        int find_slot(int idx) const
        {{
            for(int i = 0; i < MAX_VISIBLE_OBJECTS; ++i)
            {{
                if(_slots[i].obj_idx == idx) {{ return i; }}
            }}
            return -1;
        }}

        int free_slot() const
        {{
            for(int i = 0; i < MAX_VISIBLE_OBJECTS; ++i)
            {{
                if(_slots[i].obj_idx < 0) {{ return i; }}
            }}
            return -1;
        }}
    }};
}}

#endif
"""
    open("include/game_objects.h", "w", encoding="utf-8", newline="\n").write(go_code)

def export_all_lights(active_proj):
    if not os.path.isfile("include/game_lighting.h"):
        return
    all_maps = {}
    if os.path.isdir("maps"):
        for p in sorted(glob.glob("maps/*.json")):
            try:
                d = ensure_lights(json.load(open(p, "r", encoding="utf-8")))
                all_maps[d.get("map_id", "MAP_WORLD")] = d
            except Exception:
                pass
    all_maps[active_proj.get("map_id", "MAP_WORLD")] = ensure_lights(active_proj)

    lines = []
    for map_id, mproj in all_maps.items():
        for lt in mproj.get("lights", []):
            lx = int(lt["x"]); ly = int(lt["y"])
            lv = int(lt.get("level", 0)); rad = int(lt.get("radius", 80))
            r = max(0, min(31, int(lt.get("r", 31))))
            g = max(0, min(31, int(lt.get("g", 24))))
            b = max(0, min(31, int(lt.get("b", 8))))
            fl = "true" if lt.get("flicker", False) else "false"
            lines.append(f"        {{ {map_id}, {lx:4d}, {ly:4d}, {lv}, {rad:3d}, bn::color({r:2d}, {g:2d}, {b:2d}), {fl} }},")

    if lines:
        new_block = (
            "    constexpr LightDef world_lights[] =\n    {\n"
            + "\n".join(lines)
            + "\n    };\n    constexpr int world_light_count = sizeof(world_lights) / sizeof(world_lights[0]);"
        )
    else:
        new_block = (
            "    constexpr const LightDef* world_lights = nullptr;\n"
            "    constexpr int world_light_count = 0;"
        )

    gl = open("include/game_lighting.h", "r", encoding="utf-8").read()
    pat = r'    constexpr (?:const LightDef\* world_lights = nullptr;|LightDef world_lights\[\]\s*=\s*\{.*?\n    \};)\s*\n\s*constexpr int world_light_count = [^;]+;'
    if not re.search(pat, gl, flags=re.S):
        raise RuntimeError("Could not find world_lights[] block in include/game_lighting.h")
    gl = re.sub(pat, new_block, gl, count=1, flags=re.S)
    open("include/game_lighting.h", "w", encoding="utf-8", newline="\n").write(gl)

def register_world_in_cpp(ns, map_id, display_name, proj):
    # 1. Export include/<ns>_map.h
    export_map_header(proj, f"include/{ns}_map.h", ns)

    # 2. src/main.cpp: add #include "<ns>_map.h" right after world_map.h
    mc = open("src/main.cpp", "r", encoding="utf-8").read()
    inc_line = f'#include "{ns}_map.h"'
    if inc_line not in mc:
        mc = mc.replace('#include "world_map.h"', f'#include "world_map.h"\n{inc_line}', 1)
        open("src/main.cpp", "w", encoding="utf-8", newline="\n").write(mc)

    # 3. include/game_maps.h: add map_id before MAP_COUNT & add <ns>_warps[]
    gm = open("include/game_maps.h", "r", encoding="utf-8").read()
    if map_id not in gm:
        gm = gm.replace(", MAP_COUNT", f", {map_id}, MAP_COUNT", 1)
    open("include/game_maps.h", "w", encoding="utf-8", newline="\n").write(gm)
    export_warps_for_project(proj)

    # 4. include/game_map_gfx.h: add MapDef entry before closing }; of map_defs
    mg = open("include/game_map_gfx.h", "r", encoding="utf-8").read()
    if f"&{ns}::tilemap" not in mg:
        entry = f"""        {{
            {cpp_str(display_name)},
            nullptr,
            nullptr,
            nullptr, {ns}::tiles_w, {ns}::tiles_h,
            {ns}_warps, sizeof({ns}_warps) / sizeof({ns}_warps[0]),
            &game_track, &world_stage, &battle_track,
            ATM_CLOUDS,
            &{ns}::tilemap,
            {ns}::trees, {ns}::tree_count,
        }},
    }};"""
        mg = re.sub(r'\n    \};\s*\n\s*inline const MapDef& map_def', "\n" + entry + "\n\n    inline const MapDef& map_def", mg, count=1)
        open("include/game_map_gfx.h", "w", encoding="utf-8", newline="\n").write(mg)

# ---------------------------------------------------------------------------
# GUI Application
# ---------------------------------------------------------------------------
class MapEditorApp:
    def __init__(self, root):
        self.root = root
        self.root.title("FluidiaGBA Map Editor")
        self.root.geometry("1320x840")

        os.makedirs("maps", exist_ok=True)
        load_tiles_config()
        self.dest_maps = read_map_ids()
        if not os.path.isfile("maps/world.json"):
            json.dump(build_default_world(), open("maps/world.json", "w", encoding="utf-8"), indent=2)

        self.proj = ensure_lights(ensure_elev(json.load(open("maps/world.json", "r", encoding="utf-8"))))
        self.proj.setdefault("ns", "world")
        self.proj.setdefault("map_id", "MAP_WORLD")
        self.proj.setdefault("display_name", "Grassy Plains")
        self.proj_path = "maps/world.json"

        self.scale = 2
        self.mode = tk.StringVar(value="ground")
        self.active_mt = 1
        self.active_tree_kind = tk.IntVar(value=0)
        self.active_level = tk.IntVar(value=0)
        self.active_preset = tk.StringVar(value="Sign (tile)")
        self.active_light_preset = tk.StringVar(value="Warm Fire")
        self.plateau_level = tk.IntVar(value=1)
        self.paint_elev_mode = tk.StringVar(value="Auto")
        self.bridge_paint_lv = tk.IntVar(value=1)
        self.elev_brush = tk.IntVar(value=0)
        self.snap_grid = tk.BooleanVar(value=True)
        self.show_grid = tk.BooleanVar(value=True)
        self.show_elev = tk.BooleanVar(value=False)
        self.show_warps = tk.BooleanVar(value=True)
        self.show_lights = tk.BooleanVar(value=True)
        self.active_map_var = tk.StringVar(value="maps/world.json")

        self.undo_stack = []
        self.redo_stack = []
        self.selected_obj_idx = None
        self.selected_stage_idx = 0
        self.selected_warp_idx = None
        self.selected_light_idx = None
        self.drag_start = None
        self.preview_rect = None
        self.moving_item = None

        self.raw_assets = {}
        self.load_assets()
        self.rebuild_zoom_cache()
        self.build_ui()
        self.redraw_all()

    def load_assets(self):
        for name, fname in [
            ("tileset",     "graphics/ow_tileset.bmp"),
            ("ow_tree",     "graphics/ow_tree.bmp"),
            ("ow_fountain", "graphics/ow_fountain.bmp"),
            ("ow_props",    "graphics/ow_props.bmp"),
            ("ow_fence",    "graphics/ow_fence.bmp"),
        ]:
            if os.path.isfile(fname):
                self.raw_assets[name] = load_bmp_rgba(fname)
            else:
                messagebox.showerror("Missing Asset", f"Could not find {fname}. Run from FluidiaGBA root.")
                raise SystemExit(1)

    def rebuild_zoom_cache(self):
        sc = self.scale
        _, _, ts_px = self.raw_assets["tileset"]

        self.tile_imgs = {}
        self.over_imgs = {}
        for m in METATILES:
            mt = m[0]
            tx, ty = metatile_bmp_xy(mt)
            self.tile_imgs[mt] = make_tk_image(ts_px, tx, ty, 16, 16, sc, "#1e222a" if mt == 0 else None)
            self.over_imgs[mt] = make_tk_image(ts_px, tx, ty, 16, 16, sc, None)

        _, _, tr_px = self.raw_assets["ow_tree"]
        self.tree_imgs = [make_tk_image(tr_px, 0, 0, 32, 64, sc), make_tk_image(tr_px, 0, 64, 32, 64, sc)]
        _, _, fn_px = self.raw_assets["ow_fountain"]
        self.fountain_img = make_tk_image(fn_px, 0, 0, 64, 64, sc)
        _, _, pr_px = self.raw_assets["ow_props"]
        self.prop_imgs = [make_tk_image(pr_px, 0, fr * 32, 32, 32, sc) for fr in range(5)]
        _, _, fc_px = self.raw_assets["ow_fence"]
        self.fence_imgs = [make_tk_image(fc_px, 0, fr * 32, 32, 32, sc) for fr in range(3)]

        self.pal_imgs = {}
        for m in METATILES:
            mt = m[0]
            tx, ty = metatile_bmp_xy(mt)
            self.pal_imgs[mt] = make_tk_image(ts_px, tx, ty, 16, 16, 2, "#222222")

    def map_json_list(self):
        return sorted(glob.glob("maps/*.json"))

    def build_ui(self):
        menubar = tk.Menu(self.root)
        fm = tk.Menu(menubar, tearoff=0)
        fm.add_command(label="New World (Register in Game)...", command=self.new_world_wizard)
        fm.add_command(label="Reset Current World to Default", command=self.reset_default)
        fm.add_command(label="Open JSON...", accelerator="Ctrl+O", command=self.open_json)
        fm.add_command(label="Save JSON", accelerator="Ctrl+S", command=self.save_json)
        fm.add_separator()
        fm.add_command(label="Export Current Map to Game", accelerator="Ctrl+E", command=self.export_to_game)
        fm.add_command(label="Build ROM (make -j)", command=self.build_rom)
        menubar.add_cascade(label="File", menu=fm)

        em = tk.Menu(menubar, tearoff=0)
        em.add_command(label="Undo", accelerator="Ctrl+Z", command=self.undo)
        em.add_command(label="Redo", accelerator="Ctrl+Y", command=self.redo)
        menubar.add_cascade(label="Edit", menu=em)
        self.root.config(menu=menubar)

        # Top Toolbar
        tb = ttk.Frame(self.root, padding=4)
        tb.pack(side=tk.TOP, fill=tk.X)

        ttk.Label(tb, text="Map:").pack(side=tk.LEFT)
        self.map_combo = ttk.Combobox(tb, textvariable=self.active_map_var, values=self.map_json_list(), width=16, state="readonly")
        self.map_combo.pack(side=tk.LEFT, padx=(2, 4))
        self.map_combo.bind("<<ComboboxSelected>>", self.on_switch_map)
        ttk.Button(tb, text="+ New World", command=self.new_world_wizard).pack(side=tk.LEFT, padx=(0, 6))

        for key, label, val in [
            ("1", "1:Ground", "ground"),
            ("2", "2:Over", "over"),
            ("3", "3:Plateau", "plateau"),
            ("4", "4:Trees", "tree"),
            ("5", "5:Objects", "object"),
            ("6", "6:Warps", "warp"),
            ("7", "7:Elev", "elev"),
            ("8", "8:Lights", "light"),
        ]:
            ttk.Radiobutton(tb, text=label, variable=self.mode, value=val, command=self.on_mode_change).pack(side=tk.LEFT, padx=2)
            self.root.bind(key, lambda e, v=val: self.set_mode(v))

        ttk.Separator(tb, orient=tk.VERTICAL).pack(side=tk.LEFT, fill=tk.Y, padx=5)
        ttk.Checkbutton(tb, text="Grid", variable=self.show_grid, command=self.redraw_overlays).pack(side=tk.LEFT)
        ttk.Checkbutton(tb, text="Elev", variable=self.show_elev, command=self.redraw_overlays).pack(side=tk.LEFT)
        ttk.Checkbutton(tb, text="Warps", variable=self.show_warps, command=self.redraw_overlays).pack(side=tk.LEFT)
        ttk.Checkbutton(tb, text="Lights", variable=self.show_lights, command=self.redraw_overlays).pack(side=tk.LEFT)
        ttk.Checkbutton(tb, text="Snap8", variable=self.snap_grid).pack(side=tk.LEFT)

        for z in (1, 2, 3):
            ttk.Button(tb, text=f"{z}x", width=2, command=lambda zv=z: self.set_zoom(zv)).pack(side=tk.LEFT, padx=1)

        ttk.Button(tb, text="Export Game", command=self.export_to_game).pack(side=tk.RIGHT, padx=3)
        ttk.Button(tb, text="Build ROM", command=self.build_rom).pack(side=tk.RIGHT, padx=2)
        ttk.Button(tb, text="Save", command=self.save_json).pack(side=tk.RIGHT, padx=2)

        # Split
        paned = ttk.PanedWindow(self.root, orient=tk.HORIZONTAL)
        paned.pack(fill=tk.BOTH, expand=True)

        self.sidebar = ttk.Frame(paned, width=360, padding=6)
        paned.add(self.sidebar, weight=0)

        pal_hdr = ttk.Frame(self.sidebar)
        pal_hdr.pack(fill=tk.X)
        ttk.Label(pal_hdr, text="Metatile Palette", font=("", 10, "bold")).pack(side=tk.LEFT)
        ttk.Button(pal_hdr, text="- Del", width=5, command=self.delete_selected_tile).pack(side=tk.RIGHT, padx=1)
        ttk.Button(pal_hdr, text="+ Add PNG", width=9, command=self.add_tile_dialog).pack(side=tk.RIGHT, padx=2)
        self.pal_label = ttk.Label(self.sidebar, text="Selected: 1 GRASS (FLAT Lv.0)")
        self.pal_label.pack(anchor=tk.W, pady=(0, 4))

        pal_wrap = ttk.Frame(self.sidebar)
        pal_wrap.pack(fill=tk.X)
        self.pal_canvas = tk.Canvas(pal_wrap, height=224, highlightthickness=0, bg="#d9d9d9")
        pal_sb = ttk.Scrollbar(pal_wrap, orient=tk.VERTICAL, command=self.pal_canvas.yview)
        self.pal_canvas.configure(yscrollcommand=pal_sb.set)
        pal_sb.pack(side=tk.RIGHT, fill=tk.Y)
        self.pal_canvas.pack(side=tk.LEFT, fill=tk.BOTH, expand=True)
        self.pal_frame = ttk.Frame(self.pal_canvas)
        self.pal_canvas.create_window((0, 0), window=self.pal_frame, anchor=tk.NW)
        self.pal_frame.bind("<Configure>", lambda e: self.pal_canvas.configure(scrollregion=self.pal_canvas.bbox("all")))
        self.pal_canvas.bind("<Button-4>", lambda e: self.pal_canvas.yview_scroll(-1, "units"))
        self.pal_canvas.bind("<Button-5>", lambda e: self.pal_canvas.yview_scroll(1, "units"))
        self.pal_btns = {}
        self.rebuild_palette_grid()

        ttk.Separator(self.sidebar, orient=tk.HORIZONTAL).pack(fill=tk.X, pady=6)

        self.tool_box = ttk.LabelFrame(self.sidebar, text="Tool / Inspector", padding=6)
        self.tool_box.pack(fill=tk.BOTH, expand=True)
        self.build_tool_panel()

        canvas_wrap = ttk.Frame(paned)
        paned.add(canvas_wrap, weight=1)

        self.canvas = tk.Canvas(canvas_wrap, bg="#181a1f", highlightthickness=0)
        xsb = ttk.Scrollbar(canvas_wrap, orient=tk.HORIZONTAL, command=self.canvas.xview)
        ysb = ttk.Scrollbar(canvas_wrap, orient=tk.VERTICAL, command=self.canvas.yview)
        self.canvas.configure(xscrollcommand=xsb.set, yscrollcommand=ysb.set)
        xsb.pack(side=tk.BOTTOM, fill=tk.X)
        ysb.pack(side=tk.RIGHT, fill=tk.Y)
        self.canvas.pack(side=tk.LEFT, fill=tk.BOTH, expand=True)

        self.status = ttk.Label(self.root, text="Ready.", anchor=tk.W, padding=(6, 2))
        self.status.pack(side=tk.BOTTOM, fill=tk.X)

        self.canvas.bind("<ButtonPress-1>", self.on_left_down)
        self.canvas.bind("<B1-Motion>", self.on_left_drag)
        self.canvas.bind("<ButtonRelease-1>", self.on_left_up)
        self.canvas.bind("<ButtonPress-3>", self.on_right_click)
        self.canvas.bind("<Motion>", self.on_mouse_move)
        self.canvas.bind("<ButtonPress-2>", lambda e: self.canvas.scan_mark(e.x, e.y))
        self.canvas.bind("<B2-Motion>", lambda e: self.canvas.scan_dragto(e.x, e.y, gain=1))

        self.root.bind("<Control-z>", lambda e: self.undo())
        self.root.bind("<Control-y>", lambda e: self.redo())
        self.root.bind("<Control-s>", lambda e: self.save_json())
        self.root.bind("<Control-e>", lambda e: self.export_to_game())
        self.root.bind("<Control-o>", lambda e: self.open_json())
        self.root.bind("g", lambda e: self.toggle_var(self.show_grid, self.redraw_overlays))
        self.root.bind("e", lambda e: self.toggle_var(self.show_elev, self.redraw_overlays))
        self.root.bind("w", lambda e: self.toggle_var(self.show_warps, self.redraw_overlays))
        self.root.bind("l", lambda e: self.toggle_var(self.show_lights, self.redraw_overlays))
        self.root.bind("f", self.on_flood_fill)

        self.select_metatile(1)

    def build_tool_panel(self):
        for ch in self.tool_box.winfo_children():
            ch.destroy()

        m = self.mode.get()
        if m == "ground":
            ttk.Label(self.tool_box, text="Left-Click/Drag: Paint | Shift+Drag: Rect\nF: Flood Fill | Right-Click: Eyedropper", justify=tk.LEFT).pack(anchor=tk.W)
            ttk.Label(self.tool_box, text="Ground Tile Elevation while painting:", font=("", 9, "bold")).pack(anchor=tk.W, pady=(6, 2))
            for val in ("Auto", "Lv0", "Lv1", "Lv2", "Lv3", "Solid"):
                ttk.Radiobutton(self.tool_box, text=val + (" (use tile default)" if val == "Auto" else " (allow any decor on this level!)"),
                                variable=self.paint_elev_mode, value=val).pack(anchor=tk.W)
        elif m == "over":
            ttk.Label(self.tool_box, text="Left-Click/Drag: Paint Bridge/Roof\nShift+Drag: Rect | Right-Click: Erase", justify=tk.LEFT).pack(anchor=tk.W)
            ttk.Label(self.tool_box, text="Bridge Level (when painting BRIDGE_L/M/R):", font=("", 9, "bold")).pack(anchor=tk.W, pady=(6, 2))
            for lv in (1, 2, 3):
                ttk.Radiobutton(self.tool_box, text=f"Bridge Level {lv}", variable=self.bridge_paint_lv, value=lv).pack(anchor=tk.W)
        elif m == "elev":
            ttk.Label(self.tool_box, text="Paint elevation/collision directly\nwithout changing tile visuals!\n(Turn on Elev overlay to see values)", justify=tk.LEFT).pack(anchor=tk.W, pady=(0, 4))
            for lbl, val in [
                ("Flat Level 0", 0), ("Flat Level 1", 1), ("Flat Level 2", 2), ("Flat Level 3", 3),
                ("Solid Wall / Water", 4),
                ("Stairs 0 <-> 1", 5), ("Stairs 1 <-> 2", 6), ("Stairs 2 <-> 3", 7),
                ("Bridge Lv 1 (keep ground)", 0x10), ("Bridge Lv 2 (keep ground)", 0x20), ("Bridge Lv 3 (keep ground)", 0x30),
                ("Clear Bridge Flag", 0xF0),
            ]:
                ttk.Radiobutton(self.tool_box, text=lbl, variable=self.elev_brush, value=val).pack(anchor=tk.W)
        elif m == "plateau":
            ttk.Label(self.tool_box, text="Drag a rectangle to stamp a\ncomplete walled cliff plateau:").pack(anchor=tk.W)
            for lv in (1, 2, 3):
                ttk.Radiobutton(self.tool_box, text=f"Level {lv} Plateau", variable=self.plateau_level, value=lv).pack(anchor=tk.W, pady=2)
        elif m == "tree":
            ttk.Label(self.tool_box, text="Left-Click: Place Tree\nRight-Click Tree: Delete").pack(anchor=tk.W, pady=(0, 6))
            ttk.Radiobutton(self.tool_box, text="Lush Oak (frame 0)", variable=self.active_tree_kind, value=0).pack(anchor=tk.W)
            ttk.Radiobutton(self.tool_box, text="Highland Pine (frame 1)", variable=self.active_tree_kind, value=1).pack(anchor=tk.W)
            ttk.Label(self.tool_box, text="Elevation Level:").pack(anchor=tk.W, pady=(6, 0))
            lf = ttk.Frame(self.tool_box); lf.pack(anchor=tk.W)
            for lv in range(4):
                ttk.Radiobutton(lf, text=f"Lv{lv}", variable=self.active_level, value=lv).pack(side=tk.LEFT, padx=2)
        elif m == "object":
            ttk.Label(self.tool_box, text="Preset to Place:").pack(anchor=tk.W)
            ttk.Combobox(self.tool_box, textvariable=self.active_preset, values=list(OBJECT_PRESETS.keys()), state="readonly").pack(fill=tk.X, pady=2)
            lf = ttk.Frame(self.tool_box); lf.pack(anchor=tk.W, pady=2)
            ttk.Label(lf, text="Place Lv:").pack(side=tk.LEFT)
            for lv in range(4):
                ttk.Radiobutton(lf, text=f"{lv}", variable=self.active_level, value=lv).pack(side=tk.LEFT)

            if self.selected_obj_idx is not None and 0 <= self.selected_obj_idx < len(self.proj["objects"]):
                obj = self.proj["objects"][self.selected_obj_idx]
                stages = normalize_obj_stages(obj)
                if self.selected_stage_idx >= len(stages):
                    self.selected_stage_idx = len(stages) - 1
                st = stages[self.selected_stage_idx]

                ttk.Separator(self.tool_box, orient=tk.HORIZONTAL).pack(fill=tk.X, pady=4)
                ttk.Label(self.tool_box, text=f"Selected #{self.selected_obj_idx} ({obj['preset']})", font=("", 9, "bold")).pack(anchor=tk.W)

                nf = ttk.Frame(self.tool_box); nf.pack(fill=tk.X, pady=2)
                ttk.Label(nf, text="Header:").pack(side=tk.LEFT)
                self.obj_name_var = tk.StringVar(value=obj["name"])
                ttk.Entry(nf, textvariable=self.obj_name_var, width=14).pack(side=tk.LEFT, padx=4)
                self.obj_lvl_var = tk.IntVar(value=obj["level"])
                ttk.Label(nf, text="Lv:").pack(side=tk.LEFT)
                ttk.Spinbox(nf, from_=0, to=3, textvariable=self.obj_lvl_var, width=3).pack(side=tk.LEFT, padx=2)
                self.obj_night_var = tk.BooleanVar(value=obj.get("night_affected", OBJECT_PRESETS[obj["preset"]].get("night", True)))
                ttk.Checkbutton(self.tool_box, text="Affected by Night filter (uncheck for fires/lamps)", variable=self.obj_night_var).pack(anchor=tk.W)

                # Stacked Stage Navigator
                sf = ttk.Frame(self.tool_box); sf.pack(fill=tk.X, pady=3)
                ttk.Button(sf, text="<", width=2, command=lambda: self.switch_stage(-1)).pack(side=tk.LEFT)
                ttk.Label(sf, text=f" Stage {self.selected_stage_idx + 1} / {len(stages)} ", font=("", 9, "bold")).pack(side=tk.LEFT)
                ttk.Button(sf, text=">", width=2, command=lambda: self.switch_stage(1)).pack(side=tk.LEFT)
                ttk.Button(sf, text="+Add", width=5, command=self.add_stage).pack(side=tk.RIGHT, padx=1)
                ttk.Button(sf, text="-Del", width=5, command=self.del_stage).pack(side=tk.RIGHT, padx=1)

                ttk.Label(self.tool_box, text="Dialogue Text for this Stage:").pack(anchor=tk.W)
                self.obj_text_box = tk.Text(self.tool_box, height=3, width=34, wrap=tk.WORD)
                self.obj_text_box.insert("1.0", st["text"])
                self.obj_text_box.pack(fill=tk.X, pady=2)

                self.stage_adv_var = tk.BooleanVar(value=st.get("advance", False))
                ttk.Checkbutton(self.tool_box, text="Advance to next stage after reading (when no choices)", variable=self.stage_adv_var).pack(anchor=tk.W)

                ttk.Label(self.tool_box, text="Choices (Label | Reply | Adv next stage?):").pack(anchor=tk.W, pady=(3, 1))
                self.choice_vars = []
                choices = st.get("choices", [])
                for ci in range(3):
                    cf = ttk.Frame(self.tool_box); cf.pack(fill=tk.X, pady=1)
                    lbl_v = tk.StringVar(value=choices[ci]["label"] if ci < len(choices) else "")
                    rep_v = tk.StringVar(value=choices[ci]["reply"] if ci < len(choices) else "")
                    adv_v = tk.BooleanVar(value=choices[ci]["advance"] if ci < len(choices) else False)
                    ttk.Label(cf, text=f"{ci+1}").pack(side=tk.LEFT)
                    ttk.Entry(cf, textvariable=lbl_v, width=9).pack(side=tk.LEFT, padx=1)
                    ttk.Entry(cf, textvariable=rep_v, width=18).pack(side=tk.LEFT, fill=tk.X, expand=True, padx=1)
                    ttk.Checkbutton(cf, text="Adv", variable=adv_v).pack(side=tk.LEFT)
                    self.choice_vars.append((lbl_v, rep_v, adv_v))

                ttk.Button(self.tool_box, text="Apply Stage & Choices", command=self.apply_selected_object).pack(fill=tk.X, pady=4)
            else:
                ttk.Label(self.tool_box, text="Click empty space to place.\nClick any object/chest/sign to edit\nits text & Yes/No choices.\nRight-Click to delete.", justify=tk.LEFT).pack(anchor=tk.W, pady=6)

        elif m == "warp":
            ttk.Label(self.tool_box, text="Click warp to edit, Drag to move,\nShift+Click to add new warp, Right-Click to del.", justify=tk.LEFT).pack(anchor=tk.W, pady=(0, 6))
            if self.selected_warp_idx is not None and 0 <= self.selected_warp_idx < len(self.proj["warps"]):
                wp = self.proj["warps"][self.selected_warp_idx]
                self.wp_kind = tk.StringVar(value=wp["kind"])
                self.wp_dest = tk.StringVar(value=wp["dest_map"])
                self.wp_tx   = tk.IntVar(value=wp["tx"])
                self.wp_ty   = tk.IntVar(value=wp["ty"])
                self.wp_th   = tk.IntVar(value=wp["th"])
                self.wp_dtx  = tk.IntVar(value=wp["dtx"])
                self.wp_dty  = tk.IntVar(value=wp["dty"])

                ttk.Label(self.tool_box, text="Type & Destination Map:").pack(anchor=tk.W)
                r1 = ttk.Frame(self.tool_box); r1.pack(fill=tk.X, pady=2)
                ttk.Combobox(r1, textvariable=self.wp_kind, values=["door", "edge"], width=7, state="readonly").pack(side=tk.LEFT, padx=(0, 4))
                ttk.Combobox(r1, textvariable=self.wp_dest, values=self.dest_maps, state="readonly").pack(side=tk.LEFT, fill=tk.X, expand=True)

                r2 = ttk.Frame(self.tool_box); r2.pack(fill=tk.X, pady=2)
                ttk.Label(r2, text="Trigger tx,ty,th:").pack(side=tk.LEFT)
                ttk.Entry(r2, textvariable=self.wp_tx, width=4).pack(side=tk.LEFT, padx=2)
                ttk.Entry(r2, textvariable=self.wp_ty, width=4).pack(side=tk.LEFT, padx=2)
                ttk.Entry(r2, textvariable=self.wp_th, width=3).pack(side=tk.LEFT, padx=2)

                r3 = ttk.Frame(self.tool_box); r3.pack(fill=tk.X, pady=2)
                ttk.Label(r3, text="Spawn at Dest tx,ty:").pack(side=tk.LEFT)
                ttk.Entry(r3, textvariable=self.wp_dtx, width=4).pack(side=tk.LEFT, padx=2)
                ttk.Entry(r3, textvariable=self.wp_dty, width=4).pack(side=tk.LEFT, padx=2)

                ttk.Button(self.tool_box, text="Apply Warp Edits", command=self.apply_selected_warp).pack(fill=tk.X, pady=4)

        elif m == "light":
            ttk.Label(self.tool_box, text="Light Preset to Place:").pack(anchor=tk.W)
            ttk.Combobox(self.tool_box, textvariable=self.active_light_preset, values=list(LIGHT_PRESETS.keys()), state="readonly").pack(fill=tk.X, pady=2)
            lf = ttk.Frame(self.tool_box); lf.pack(anchor=tk.W, pady=2)
            ttk.Label(lf, text="Place Lv:").pack(side=tk.LEFT)
            for lv in range(4):
                ttk.Radiobutton(lf, text=f"{lv}", variable=self.active_level, value=lv).pack(side=tk.LEFT)

            lights = ensure_lights(self.proj)["lights"]
            if self.selected_light_idx is not None and 0 <= self.selected_light_idx < len(lights):
                lt = lights[self.selected_light_idx]
                ttk.Separator(self.tool_box, orient=tk.HORIZONTAL).pack(fill=tk.X, pady=4)
                ttk.Label(self.tool_box, text=f"Selected Light #{self.selected_light_idx} ({lt['x']},{lt['y']})", font=("", 9, "bold")).pack(anchor=tk.W)

                self.lt_lvl_var = tk.IntVar(value=lt.get("level", 0))
                self.lt_rad_var = tk.IntVar(value=lt.get("radius", 80))
                self.lt_r_var   = tk.IntVar(value=lt.get("r", 31))
                self.lt_g_var   = tk.IntVar(value=lt.get("g", 24))
                self.lt_b_var   = tk.IntVar(value=lt.get("b", 8))
                self.lt_fl_var  = tk.BooleanVar(value=lt.get("flicker", False))

                r1 = ttk.Frame(self.tool_box); r1.pack(fill=tk.X, pady=2)
                ttk.Label(r1, text="Lv:").pack(side=tk.LEFT)
                ttk.Spinbox(r1, from_=0, to=3, textvariable=self.lt_lvl_var, width=4).pack(side=tk.LEFT, padx=(2, 8))
                ttk.Label(r1, text="Radius:").pack(side=tk.LEFT)
                ttk.Spinbox(r1, from_=16, to=240, increment=4, textvariable=self.lt_rad_var, width=5).pack(side=tk.LEFT, padx=2)

                r2 = ttk.Frame(self.tool_box); r2.pack(fill=tk.X, pady=2)
                ttk.Label(r2, text="RGB (0-31):").pack(side=tk.LEFT)
                ttk.Spinbox(r2, from_=0, to=31, textvariable=self.lt_r_var, width=3).pack(side=tk.LEFT, padx=1)
                ttk.Spinbox(r2, from_=0, to=31, textvariable=self.lt_g_var, width=3).pack(side=tk.LEFT, padx=1)
                ttk.Spinbox(r2, from_=0, to=31, textvariable=self.lt_b_var, width=3).pack(side=tk.LEFT, padx=1)
                ttk.Button(r2, text="Pick...", width=6, command=self.pick_light_color).pack(side=tk.RIGHT)

                ttk.Checkbutton(self.tool_box, text="Flicker (campfire / torch)", variable=self.lt_fl_var).pack(anchor=tk.W, pady=2)
                ttk.Button(self.tool_box, text="Apply Light Edits", command=self.apply_selected_light).pack(fill=tk.X, pady=4)
            else:
                ttk.Label(self.tool_box, text="Click empty space to place a light.\nClick & drag a light dot to move.\nRight-Click light to delete.", justify=tk.LEFT).pack(anchor=tk.W, pady=6)

    def set_mode(self, val):
        if isinstance(self.root.focus_get(), (tk.Entry, tk.Text, ttk.Spinbox, ttk.Combobox)):
            return
        self.mode.set(val)
        self.on_mode_change()

    def on_mode_change(self):
        self.build_tool_panel()

    def toggle_var(self, var, cb):
        if isinstance(self.root.focus_get(), (tk.Entry, tk.Text, ttk.Spinbox, ttk.Combobox)):
            return
        var.set(not var.get())
        cb()

    def rebuild_palette_grid(self):
        for ch in self.pal_frame.winfo_children():
            ch.destroy()
        self.pal_btns = {}
        for idx, m in enumerate(METATILES):
            mt = m[0]
            r, c = divmod(idx, 8)
            btn = tk.Button(self.pal_frame, image=self.pal_imgs[mt], bd=2, relief=tk.RAISED,
                            command=lambda mid=mt: self.select_metatile(mid))
            btn.grid(row=r, column=c, padx=1, pady=1)
            self.pal_btns[mt] = btn
        if self.active_mt not in MT_INFO:
            self.active_mt = 1 if 1 in MT_INFO else METATILES[0][0]
        self.select_metatile(self.active_mt)

    def add_tile_dialog(self):
        png_path = filedialog.askopenfilename(title="Pick 16x16 Tile PNG", filetypes=[("PNG Image", "*.png")])
        if not png_path:
            return
        try:
            rgba = load_png_16x16_rgba(png_path)
        except Exception as exc:
            messagebox.showerror("Invalid PNG", str(exc))
            return

        used_ids = {m[0] for m in METATILES}
        free_id = next((i for i in range(1, 256) if i not in used_ids), None)
        if free_id is None:
            messagebox.showerror("Full", "All 255 tile slots (1..255) are in use!")
            return

        base_name = re.sub(r'[^A-Z0-9_]', '_', os.path.splitext(os.path.basename(png_path))[0].upper()).strip('_') or "NEW_TILE"
        dlg = tk.Toplevel(self.root)
        dlg.title("Add 16x16 Tile")
        dlg.transient(self.root)
        dlg.grab_set()

        hex_2d = [[None if a < 128 else f"#{r:02x}{g:02x}{b:02x}" for (r, g, b, a) in row] for row in rgba]
        prev_img = make_tk_image(hex_2d, 0, 0, 16, 16, 3, "#222222")
        prev_lbl = ttk.Label(dlg, image=prev_img)
        prev_lbl.image = prev_img
        prev_lbl.pack(pady=(8, 4))

        frm = ttk.Frame(dlg, padding=8)
        frm.pack(fill=tk.BOTH, expand=True)

        id_var   = tk.IntVar(value=free_id)
        name_var = tk.StringVar(value=base_name)
        kind_var = tk.StringVar(value="FLAT")
        lvl_var  = tk.IntVar(value=0)

        ttk.Label(frm, text="Tile ID (1-255):").grid(row=0, column=0, sticky=tk.W, pady=2)
        ttk.Spinbox(frm, from_=1, to=255, textvariable=id_var, width=8).grid(row=0, column=1, sticky=tk.W, pady=2)

        ttk.Label(frm, text="Tile Name:").grid(row=1, column=0, sticky=tk.W, pady=2)
        ttk.Entry(frm, textvariable=name_var, width=18).grid(row=1, column=1, sticky=tk.W, pady=2)

        ttk.Label(frm, text="Default Type:").grid(row=2, column=0, sticky=tk.W, pady=2)
        ttk.Combobox(frm, textvariable=kind_var, values=["FLAT", "SOLID", "STAIRS", "BRIDGE", "ROOF"], state="readonly", width=15).grid(row=2, column=1, sticky=tk.W, pady=2)

        ttk.Label(frm, text="Default Level:").grid(row=3, column=0, sticky=tk.W, pady=2)
        ttk.Spinbox(frm, from_=0, to=3, textvariable=lvl_var, width=8).grid(row=3, column=1, sticky=tk.W, pady=2)

        def on_ok():
            tid = max(1, min(255, int(id_var.get())))
            tname = name_var.get().strip().upper() or f"TILE_{tid}"
            tkind = kind_var.get()
            tlvl = max(0, min(3, int(lvl_var.get())))
            if tid in used_ids:
                if not messagebox.askyesno("Overwrite Slot?", f"Tile ID {tid} already exists. Overwrite its BMP graphic and entry?", parent=dlg):
                    return
                METATILES[:] = [m for m in METATILES if m[0] != tid]
            try:
                write_tile_to_bmp("graphics/ow_tileset.bmp", tid, rgba)
            except Exception as exc:
                messagebox.showerror("BMP Error", str(exc), parent=dlg)
                return

            METATILES.append((tid, tname, tkind, tlvl))
            save_tiles_config()
            export_terrain_header()
            self.raw_assets["tileset"] = load_bmp_rgba("graphics/ow_tileset.bmp")
            self.rebuild_zoom_cache()
            self.active_mt = tid
            self.rebuild_palette_grid()
            self.redraw_all()
            self.status.config(text=f"Added tile {tid} ({tname}) to ow_tileset.bmp & game_terrain.h")
            dlg.destroy()

        bf = ttk.Frame(dlg, padding=(8, 0, 8, 8))
        bf.pack(fill=tk.X)
        ttk.Button(bf, text="Add Tile", command=on_ok).pack(side=tk.RIGHT, padx=2)
        ttk.Button(bf, text="Cancel", command=dlg.destroy).pack(side=tk.RIGHT, padx=2)

    def delete_selected_tile(self):
        tid = self.active_mt
        if tid == 0:
            messagebox.showwarning("Protected", "Tile 0 (EMPTY) cannot be deleted.")
            return
        if tid not in MT_INFO:
            return
        tname = MT_INFO[tid][1]
        if not messagebox.askyesno(
            "Delete Tile Entry",
            f"Delete tile {tid} ({tname})?\n\n"
            f"This clears its 16x16 slot in graphics/ow_tileset.bmp, removes it from game_terrain.h, "
            f"and replaces any tiles of ID {tid} on this map with Grass/Empty."
        ):
            return

        self.push_undo()
        w, h = self.proj["tiles_w"], self.proj["tiles_h"]
        elev = ensure_elev(self.proj)["elev"]
        for i in range(w * h):
            if self.proj["ground"][i] == tid:
                self.proj["ground"][i] = 1
                elev[i] = elev[i] & 0xF0
            if self.proj["over"][i] == tid:
                self.proj["over"][i] = 0
                elev[i] = elev[i] & 0x0F

        try:
            write_tile_to_bmp("graphics/ow_tileset.bmp", tid, None)
        except Exception as exc:
            messagebox.showerror("BMP Error", str(exc))
            return

        METATILES[:] = [m for m in METATILES if m[0] != tid]
        save_tiles_config()
        export_terrain_header()
        self.raw_assets["tileset"] = load_bmp_rgba("graphics/ow_tileset.bmp")
        self.rebuild_zoom_cache()
        self.active_mt = 1 if 1 in MT_INFO else METATILES[0][0]
        self.rebuild_palette_grid()
        self.redraw_all()
        self.status.config(text=f"Deleted tile {tid} ({tname}) from ow_tileset.bmp & game_terrain.h")

    def select_metatile(self, mt):
        self.active_mt = mt
        info = MT_INFO.get(mt, (mt, f"MT_{mt}", "SOLID", 0))
        self.pal_label.config(text=f"Selected: {mt} {info[1]} ({info[2]} Lv.{info[3]})")
        for mid, b in self.pal_btns.items():
            b.config(relief=tk.SUNKEN if mid == mt else tk.RAISED, bg="#ffd166" if mid == mt else "#d9d9d9")

    def set_zoom(self, z):
        if z == self.scale: return
        self.scale = z
        self.rebuild_zoom_cache()
        self.redraw_all()

    def push_undo(self):
        self.undo_stack.append(copy.deepcopy(self.proj))
        if len(self.undo_stack) > 50: self.undo_stack.pop(0)
        self.redo_stack.clear()

    def undo(self):
        if not self.undo_stack: return
        self.redo_stack.append(copy.deepcopy(self.proj))
        self.proj = self.undo_stack.pop()
        self.selected_obj_idx = None; self.selected_warp_idx = None; self.selected_light_idx = None
        self.redraw_all(); self.build_tool_panel()

    def redo(self):
        if not self.redo_stack: return
        self.undo_stack.append(copy.deepcopy(self.proj))
        self.proj = self.redo_stack.pop()
        self.redraw_all(); self.build_tool_panel()

    def redraw_all(self):
        self.canvas.delete("all")
        w, h = self.proj["tiles_w"], self.proj["tiles_h"]
        step = T * self.scale
        self.canvas.config(scrollregion=(0, 0, w * step, h * step))
        self.ground_items = [None] * (w * h)
        self.over_items   = [None] * (w * h)
        for ty in range(h):
            for tx in range(w):
                idx = ty * w + tx
                px, py = tx * step, ty * step
                g = self.proj["ground"][idx]; o = self.proj["over"][idx]
                self.ground_items[idx] = self.canvas.create_image(px, py, anchor=tk.NW, image=self.tile_imgs.get(g, self.tile_imgs[0]), tags="tile")
                if o != 0:
                    self.over_items[idx] = self.canvas.create_image(px, py, anchor=tk.NW, image=self.over_imgs.get(o, self.over_imgs[0]), tags="over")
        self.redraw_entities()
        self.redraw_overlays()

    def update_tile_cell(self, tx, ty):
        w = self.proj["tiles_w"]; idx = ty * w + tx; step = T * self.scale
        g = self.proj["ground"][idx]; o = self.proj["over"][idx]
        self.canvas.itemconfig(self.ground_items[idx], image=self.tile_imgs.get(g, self.tile_imgs[0]))
        if o == 0:
            if self.over_items[idx] is not None:
                self.canvas.delete(self.over_items[idx]); self.over_items[idx] = None
        else:
            if self.over_items[idx] is None:
                self.over_items[idx] = self.canvas.create_image(tx * step, ty * step, anchor=tk.NW, image=self.over_imgs.get(o, self.over_imgs[0]), tags="over")
                self.canvas.tag_lower(self.over_items[idx], "entity")
            else:
                self.canvas.itemconfig(self.over_items[idx], image=self.over_imgs.get(o, self.over_imgs[0]))

    def redraw_entities(self):
        self.canvas.delete("entity")
        sc = self.scale
        items = [(tr["y"], "tree", i) for i, tr in enumerate(self.proj["trees"])] + \
                [(ob["y"], "obj",  i) for i, ob in enumerate(self.proj["objects"])]
        items.sort(key=lambda x: x[0])

        for _, kind, idx in items:
            if kind == "tree":
                tr = self.proj["trees"][idx]
                self.canvas.create_image(tr["x"] * sc, (tr["y"] - 26) * sc, image=self.tree_imgs[tr["kind"] % 2], tags="entity")
            else:
                ob = self.proj["objects"][idx]
                pre = OBJECT_PRESETS[ob["preset"]]
                sp = pre["sprite"]
                img = self.fountain_img if sp == "ow_fountain" else (self.prop_imgs[pre["frame"]] if sp == "ow_props" else (self.fence_imgs[pre["frame"]] if sp == "ow_fence" else None))
                if img is not None:
                    self.canvas.create_image(ob["x"] * sc, (ob["y"] + pre["anchor_dy"]) * sc, image=img, tags="entity")
                else:
                    r = 6 * sc
                    self.canvas.create_rectangle(ob["x"]*sc - r, ob["y"]*sc - r, ob["x"]*sc + r, ob["y"]*sc + r, outline="#ffd166", width=2, tags="entity")
                if idx == self.selected_obj_idx:
                    hw, hu, hd = max(8, pre["hw"])*sc, max(8, pre["hu"])*sc, max(4, pre["hd"])*sc
                    self.canvas.create_rectangle(ob["x"]*sc - hw, ob["y"]*sc - hu, ob["x"]*sc + hw, ob["y"]*sc + hd, outline="#00f5d4", width=2, dash=(3, 2), tags="entity")

    def redraw_overlays(self):
        self.canvas.delete("overlay")
        w, h = self.proj["tiles_w"], self.proj["tiles_h"]
        sc = self.scale; step = T * sc
        if self.show_grid.get():
            for x in range(0, w * step + 1, step): self.canvas.create_line(x, 0, x, h * step, fill="#333844", tags="overlay")
            for y in range(0, h * step + 1, step): self.canvas.create_line(0, y, w * step, y, fill="#333844", tags="overlay")

        if self.show_elev.get():
            colors = {0: "#aaaaaa", 1: "#70e000", 2: "#ffd166", 3: "#ff595e"}
            for ty in range(h):
                for tx in range(w):
                    idx = ty * w + tx
                    e = ensure_elev(self.proj)["elev"][idx]
                    blv = (e >> 4) & 0xF
                    lo = e & 0xF
                    if blv > 0:
                        tag_txt = f"B{blv}"
                        col = "#00bbf9"
                    elif lo == 4:
                        tag_txt = "X"; col = "#ff4444"
                    elif 5 <= lo <= 7:
                        tag_txt = f"S{lo-5}"; col = "#ffd166"
                    else:
                        tag_txt = str(lo); col = colors.get(lo, "#fff")
                    self.canvas.create_text(tx*step + step//2, ty*step + step//2, text=tag_txt, fill=col, font=("TkDefaultFont", max(7, 5*sc)), tags="overlay")

        if self.show_warps.get():
            for i, wp in enumerate(self.proj["warps"]):
                x0, y0 = wp["tx"] * step, wp["ty"] * step
                x1, y1 = x0 + wp["tw"] * step, y0 + wp["th"] * step
                col = "#ff00ff" if i == self.selected_warp_idx else "#00bbf9"
                self.canvas.create_rectangle(x0, y0, x1, y1, outline=col, width=2, tags="overlay")
                self.canvas.create_text(x0 + 2, y0 - 2, anchor=tk.SW, text=wp["dest_map"].replace("MAP_", ""),
                                        fill=col, font=("TkDefaultFont", 8, "bold"), tags="overlay")

        if self.show_lights.get():
            for i, lt in enumerate(ensure_lights(self.proj)["lights"]):
                lx, ly = lt["x"] * sc, lt["y"] * sc
                lr = lt.get("radius", 80) * sc
                r = min(255, lt.get("r", 31) * 8 + lt.get("r", 31) // 4)
                g = min(255, lt.get("g", 24) * 8 + lt.get("g", 24) // 4)
                b = min(255, lt.get("b", 8)  * 8 + lt.get("b", 8)  // 4)
                lcol = f"#{r:02x}{g:02x}{b:02x}"
                sel = (i == self.selected_light_idx)
                self.canvas.create_oval(lx - lr, ly - lr, lx + lr, ly + lr,
                                        outline="#00f5d4" if sel else lcol,
                                        width=2 if sel else 1, dash=(5, 3), tags="overlay")
                hr = max(4, 3 * sc)
                self.canvas.create_oval(lx - hr, ly - hr, lx + hr, ly + hr,
                                        fill=lcol, outline="#00f5d4" if sel else "#ffffff", width=2, tags="overlay")
                fl_tag = " [F]" if lt.get("flicker") else ""
                self.canvas.create_text(lx, ly - hr - 3, anchor=tk.S,
                                        text=f"L{lt.get('level', 0)} r{lt.get('radius', 80)}{fl_tag}",
                                        fill="#00f5d4" if sel else lcol,
                                        font=("TkDefaultFont", 8, "bold"), tags="overlay")

    def canvas_xy(self, event):
        wx = int(self.canvas.canvasx(event.x)) // self.scale
        wy = int(self.canvas.canvasy(event.y)) // self.scale
        tx = max(0, min(self.proj["tiles_w"] - 1, wx // T))
        ty = max(0, min(self.proj["tiles_h"] - 1, wy // T))
        return wx, wy, tx, ty

    def snap_world(self, wx, wy):
        return (((wx + 4) // 8) * 8, ((wy + 4) // 8) * 8) if self.snap_grid.get() else (wx, wy)

    def find_tree_near(self, wx, wy):
        best, bd = None, 20
        for i, tr in enumerate(self.proj["trees"]):
            d = abs(tr["x"] - wx) + abs(tr["y"] - wy)
            if d < bd: best, bd = i, d
        return best

    def find_obj_near(self, wx, wy):
        best, bd = None, 24
        for i, ob in enumerate(self.proj["objects"]):
            pre = OBJECT_PRESETS[ob["preset"]]
            d = max(0, abs(ob["x"] - wx) - pre["hw"]) + max(0, abs(ob["y"] - wy) - max(8, pre["hu"]))
            if d < bd: best, bd = i, d
        return best

    def find_warp_at(self, tx, ty):
        for i, wp in enumerate(self.proj["warps"]):
            if wp["tx"] <= tx < wp["tx"] + wp["tw"] and wp["ty"] <= ty < wp["ty"] + wp["th"]:
                return i
        return None

    def find_light_near(self, wx, wy):
        best, bd = None, 16
        for i, lt in enumerate(ensure_lights(self.proj)["lights"]):
            d = abs(lt["x"] - wx) + abs(lt["y"] - wy)
            if d < bd:
                best, bd = i, d
        return best

    def on_mouse_move(self, event):
        wx, wy, tx, ty = self.canvas_xy(event)
        idx = ty * self.proj["tiles_w"] + tx
        gn = MT_INFO.get(self.proj["ground"][idx], (0, "?"))[1]
        on = MT_INFO.get(self.proj["over"][idx], (0, "?"))[1]
        e = ensure_elev(self.proj)["elev"][idx]
        blv = (e >> 4) & 0xF; lo = e & 0xF
        es = "Solid" if lo == 4 else (f"Stairs {lo-5}" if lo >= 5 else f"Lv{lo}")
        if blv: es += f" + Bridge Lv{blv}"
        self.status.config(text=f"{self.proj.get('map_id','MAP_WORLD')} | ({tx},{ty}) | Ground: {gn} | Over: {on} | Elev: {es}")

    def on_left_down(self, event):
        wx, wy, tx, ty = self.canvas_xy(event)
        m = self.mode.get()
        shift = (event.state & 0x1) != 0

        if m in ("ground", "over", "elev"):
            self.push_undo()
            if shift: self.drag_start = (tx, ty)
            else: self.paint_tile(tx, ty)
        elif m == "plateau":
            self.drag_start = (tx, ty)
        elif m == "tree":
            self.push_undo()
            sx, sy = self.snap_world(wx, wy)
            self.proj["trees"].append({"x": sx, "y": sy, "kind": self.active_tree_kind.get(), "level": self.active_level.get()})
            self.redraw_entities()
        elif m == "object":
            hit = self.find_obj_near(wx, wy)
            if hit is not None:
                self.selected_obj_idx = hit
                self.selected_stage_idx = 0
                self.moving_item = ("obj", hit)
                self.redraw_entities(); self.build_tool_panel()
            else:
                self.push_undo()
                sx, sy = self.snap_world(wx, wy)
                pname = self.active_preset.get()
                pre = OBJECT_PRESETS[pname]
                self.proj["objects"].append({"preset": pname, "name": pre["name"], "x": sx, "y": sy,
                                             "level": self.active_level.get(), "night_affected": pre.get("night", True), "text": pre["node_text"], "choices": []})
                self.selected_obj_idx = len(self.proj["objects"]) - 1
                self.selected_stage_idx = 0
                self.redraw_entities(); self.build_tool_panel()
        elif m == "warp":
            hit = self.find_warp_at(tx, ty)
            if hit is not None:
                self.selected_warp_idx = hit
                self.moving_item = ("warp", hit)
                self.redraw_overlays(); self.build_tool_panel()
            elif shift:
                self.push_undo()
                self.proj["warps"].append({"kind": "door", "tx": tx, "ty": ty, "tw": 1, "th": 1,
                                           "dest_map": self.dest_maps[0], "dtx": 7, "dty": 11})
                self.selected_warp_idx = len(self.proj["warps"]) - 1
                self.redraw_overlays(); self.build_tool_panel()
        elif m == "light":
            hit = self.find_light_near(wx, wy)
            if hit is not None:
                self.selected_light_idx = hit
                self.moving_item = ("light", hit)
                self.redraw_overlays(); self.build_tool_panel()
            else:
                self.push_undo()
                sx, sy = self.snap_world(wx, wy)
                lp = LIGHT_PRESETS[self.active_light_preset.get()]
                lights = ensure_lights(self.proj)["lights"]
                lights.append({"x": sx, "y": sy, "level": self.active_level.get(),
                               "radius": lp["radius"], "r": lp["r"], "g": lp["g"], "b": lp["b"], "flicker": lp["flicker"]})
                self.selected_light_idx = len(lights) - 1
                self.redraw_overlays(); self.build_tool_panel()

    def on_left_drag(self, event):
        wx, wy, tx, ty = self.canvas_xy(event)
        m = self.mode.get()
        if m in ("ground", "over", "elev") and self.drag_start is None:
            self.paint_tile(tx, ty)
        elif self.drag_start is not None:
            if self.preview_rect: self.canvas.delete(self.preview_rect)
            x0, y0 = self.drag_start; step = T * self.scale
            self.preview_rect = self.canvas.create_rectangle(min(x0, tx)*step, min(y0, ty)*step, (max(x0, tx)+1)*step, (max(y0, ty)+1)*step,
                                                             outline="#ffd166", width=2, dash=(4, 2))
        elif self.moving_item:
            kind, idx = self.moving_item
            if kind == "obj":
                sx, sy = self.snap_world(wx, wy)
                self.proj["objects"][idx]["x"] = sx; self.proj["objects"][idx]["y"] = sy
                self.redraw_entities()
            elif kind == "warp":
                self.proj["warps"][idx]["tx"] = tx; self.proj["warps"][idx]["ty"] = ty
                self.redraw_overlays()
            elif kind == "light":
                sx, sy = self.snap_world(wx, wy)
                lt = ensure_lights(self.proj)["lights"][idx]
                lt["x"] = sx; lt["y"] = sy
                self.redraw_overlays()

    def on_left_up(self, event):
        if self.moving_item:
            if self.moving_item[0] in ("warp", "light"): self.build_tool_panel()
            self.moving_item = None
            return
        if self.drag_start is None: return
        _, _, tx, ty = self.canvas_xy(event)
        x0, y0 = self.drag_start; self.drag_start = None
        if self.preview_rect: self.canvas.delete(self.preview_rect); self.preview_rect = None
        rx0, rx1 = min(x0, tx), max(x0, tx); ry0, ry1 = min(y0, ty), max(y0, ty)
        m = self.mode.get(); w = self.proj["tiles_w"]
        if m in ("ground", "over", "elev"):
            arr = self.proj["ground"] if m == "ground" else self.proj["over"]
            for y in range(ry0, ry1 + 1):
                for x in range(rx0, rx1 + 1):
                    arr[y * w + x] = self.active_mt; self.update_tile_cell(x, y)
        elif m == "plateau" and rx1 - rx0 >= 2 and ry1 - ry0 >= 2:
            self.push_undo()
            lv = self.plateau_level.get(); grass_mt = {1: 14, 2: 15, 3: 16}[lv]
            g = self.proj["ground"]; ev = ensure_elev(self.proj)["elev"]
            for y in range(ry0, ry1 + 1):
                for x in range(rx0, rx1 + 1):
                    g[y * w + x] = grass_mt; ev[y * w + x] = (ev[y * w + x] & 0xF0) | lv
            for x in range(rx0 + 1, rx1):
                g[ry0 * w + x] = 13; ev[ry0 * w + x] = 4
                g[ry1 * w + x] = 9;  ev[ry1 * w + x] = 4
            for y in range(ry0 + 1, ry1):
                g[y * w + rx0] = 11; ev[y * w + rx0] = 4
                g[y * w + rx1] = 12; ev[y * w + rx1] = 4
            for cx, cy, mt in ((rx0, ry0, 11), (rx1, ry0, 12), (rx0, ry1, 8), (rx1, ry1, 10)):
                g[cy * w + cx] = mt; ev[cy * w + cx] = 4
            for y in range(ry0, ry1 + 1):
                for x in range(rx0, rx1 + 1): self.update_tile_cell(x, y)
            if self.show_elev.get(): self.redraw_overlays()

    def on_right_click(self, event):
        wx, wy, tx, ty = self.canvas_xy(event)
        m = self.mode.get(); w = self.proj["tiles_w"]
        if m == "ground":
            self.select_metatile(self.proj["ground"][ty * w + tx])
        elif m == "over":
            self.push_undo(); idx = ty * w + tx; self.proj["over"][idx] = 0; ensure_elev(self.proj)["elev"][idx] &= 0x0F; self.update_tile_cell(tx, ty)
            if self.show_elev.get(): self.redraw_overlays()
        elif m == "tree":
            hit = self.find_tree_near(wx, wy)
            if hit is not None: self.push_undo(); self.proj["trees"].pop(hit); self.redraw_entities()
        elif m == "object":
            hit = self.find_obj_near(wx, wy)
            if hit is not None:
                self.push_undo(); self.proj["objects"].pop(hit); self.selected_obj_idx = None
                self.redraw_entities(); self.build_tool_panel()
        elif m == "warp":
            hit = self.find_warp_at(tx, ty)
            if hit is not None:
                self.push_undo(); self.proj["warps"].pop(hit); self.selected_warp_idx = None
                self.redraw_overlays(); self.build_tool_panel()
        elif m == "light":
            hit = self.find_light_near(wx, wy)
            if hit is not None:
                self.push_undo(); ensure_lights(self.proj)["lights"].pop(hit); self.selected_light_idx = None
                self.redraw_overlays(); self.build_tool_panel()

    def apply_tile_paint(self, tx, ty):
        idx = ty * self.proj["tiles_w"] + tx
        m = self.mode.get()
        elev = ensure_elev(self.proj)["elev"]
        changed = False
        if m == "ground":
            if self.proj["ground"][idx] != self.active_mt:
                self.proj["ground"][idx] = self.active_mt
                changed = True
            pm = self.paint_elev_mode.get()
            if pm == "Auto":
                info = MT_INFO.get(self.active_mt, (0, "", "SOLID", 0))
                lo = 4 if info[2] == "SOLID" else ((5 + info[3]) if info[2] == "STAIRS" else info[3])
            else:
                lo = {"Lv0": 0, "Lv1": 1, "Lv2": 2, "Lv3": 3, "Solid": 4}[pm]
            new_e = (elev[idx] & 0xF0) | lo
            if elev[idx] != new_e:
                elev[idx] = new_e
                changed = True
        elif m == "over":
            if self.proj["over"][idx] != self.active_mt:
                self.proj["over"][idx] = self.active_mt
                changed = True
            b_lv = self.bridge_paint_lv.get() if self.active_mt in (24, 25, 26) else 0
            new_e = (b_lv << 4) | (elev[idx] & 0x0F)
            if elev[idx] != new_e:
                elev[idx] = new_e
                changed = True
        elif m == "elev":
            eb = self.elev_brush.get()
            if eb == 0xF0:
                new_e = elev[idx] & 0x0F
            elif eb >= 0x10:
                new_e = (eb & 0xF0) | (elev[idx] & 0x0F)
            else:
                new_e = (elev[idx] & 0xF0) | eb
            if elev[idx] != new_e:
                elev[idx] = new_e
                changed = True
        if changed:
            self.update_tile_cell(tx, ty)
            if self.show_elev.get():
                self.redraw_overlays()

    def paint_tile(self, tx, ty):
        self.apply_tile_paint(tx, ty)
        return
        arr = self.proj["ground"] if self.mode.get() == "ground" else self.proj["over"]
        idx = ty * self.proj["tiles_w"] + tx
        if arr[idx] != self.active_mt:
            arr[idx] = self.active_mt; self.update_tile_cell(tx, ty)

    def on_flood_fill(self, event=None):
        if isinstance(self.root.focus_get(), (tk.Entry, tk.Text, ttk.Spinbox, ttk.Combobox)): return
        if self.mode.get() not in ("ground", "over"): return
        px = self.canvas.winfo_pointerx() - self.canvas.winfo_rootx()
        py = self.canvas.winfo_pointery() - self.canvas.winfo_rooty()
        if px < 0 or py < 0: return
        tx = max(0, min(self.proj["tiles_w"] - 1, int(self.canvas.canvasx(px)) // (T * self.scale)))
        ty = max(0, min(self.proj["tiles_h"] - 1, int(self.canvas.canvasy(py)) // (T * self.scale)))
        arr = self.proj["ground"] if self.mode.get() == "ground" else self.proj["over"]
        w, h = self.proj["tiles_w"], self.proj["tiles_h"]
        target = arr[ty * w + tx]
        if target == self.active_mt: return
        self.push_undo()
        stack = [(tx, ty)]
        while stack:
            x, y = stack.pop()
            if arr[y * w + x] != target: continue
            arr[y * w + x] = self.active_mt; self.update_tile_cell(x, y)
            if x > 0: stack.append((x - 1, y))
            if x + 1 < w: stack.append((x + 1, y))
            if y > 0: stack.append((x, y - 1))
            if y + 1 < h: stack.append((x, y + 1))

    def save_current_stage_fields(self):
        if self.selected_obj_idx is None: return
        obj = self.proj["objects"][self.selected_obj_idx]
        stages = normalize_obj_stages(obj)
        obj["name"] = self.obj_name_var.get()
        obj["level"] = int(self.obj_lvl_var.get())
        obj["night_affected"] = bool(self.obj_night_var.get())
        st = stages[self.selected_stage_idx]
        st["text"] = self.obj_text_box.get("1.0", tk.END).strip()
        st["advance"] = bool(self.stage_adv_var.get())
        new_choices = []
        for lbl_v, rep_v, adv_v in self.choice_vars:
            lbl = lbl_v.get().strip()
            rep = rep_v.get().strip()
            if lbl:
                new_choices.append({"label": lbl, "reply": rep, "advance": bool(adv_v.get())})
        st["choices"] = new_choices
        # Keep flat text/choices synced to Stage 1 for clarity
        obj["text"] = stages[0]["text"]
        obj["choices"] = [[c["label"], c["reply"]] for c in stages[0]["choices"]]

    def switch_stage(self, delta):
        if self.selected_obj_idx is None: return
        self.save_current_stage_fields()
        stages = normalize_obj_stages(self.proj["objects"][self.selected_obj_idx])
        self.selected_stage_idx = max(0, min(len(stages) - 1, self.selected_stage_idx + delta))
        self.build_tool_panel()

    def add_stage(self):
        if self.selected_obj_idx is None: return
        self.push_undo()
        self.save_current_stage_fields()
        stages = normalize_obj_stages(self.proj["objects"][self.selected_obj_idx])
        stages.append({"text": "New stacked dialogue stage.", "advance": False, "choices": []})
        self.selected_stage_idx = len(stages) - 1
        self.build_tool_panel()

    def del_stage(self):
        if self.selected_obj_idx is None: return
        stages = normalize_obj_stages(self.proj["objects"][self.selected_obj_idx])
        if len(stages) <= 1: return
        self.push_undo()
        stages.pop(self.selected_stage_idx)
        self.selected_stage_idx = min(self.selected_stage_idx, len(stages) - 1)
        self.build_tool_panel()

    def apply_selected_object(self):
        if self.selected_obj_idx is None: return
        self.push_undo()
        self.save_current_stage_fields()
        self.redraw_entities()
        stages = self.proj["objects"][self.selected_obj_idx]["stages"]
        self.status.config(text=f"Updated Object #{self.selected_obj_idx} (Stage {self.selected_stage_idx+1}/{len(stages)}).")

    def apply_selected_warp(self):
        if self.selected_warp_idx is None: return
        self.push_undo()
        wp = self.proj["warps"][self.selected_warp_idx]
        wp["kind"] = self.wp_kind.get(); wp["dest_map"] = self.wp_dest.get()
        wp["tx"] = int(self.wp_tx.get()); wp["ty"] = int(self.wp_ty.get())
        wp["th"] = max(1, int(self.wp_th.get()))
        wp["dtx"] = int(self.wp_dtx.get()); wp["dty"] = int(self.wp_dty.get())
        self.redraw_overlays()
        self.status.config(text=f"Updated Warp #{self.selected_warp_idx}.")

    def pick_light_color(self):
        cur = (min(255, self.lt_r_var.get() * 8), min(255, self.lt_g_var.get() * 8), min(255, self.lt_b_var.get() * 8))
        res = colorchooser.askcolor(color=cur, title="Pick Light Color (converted to GBA 0-31)")
        if res and res[0]:
            r, g, b = res[0]
            self.lt_r_var.set(min(31, int(r) // 8))
            self.lt_g_var.set(min(31, int(g) // 8))
            self.lt_b_var.set(min(31, int(b) // 8))

    def apply_selected_light(self):
        if self.selected_light_idx is None: return
        self.push_undo()
        lt = ensure_lights(self.proj)["lights"][self.selected_light_idx]
        lt["level"]   = max(0, min(3, int(self.lt_lvl_var.get())))
        lt["radius"]  = max(16, min(240, int(self.lt_rad_var.get())))
        lt["r"]       = max(0, min(31, int(self.lt_r_var.get())))
        lt["g"]       = max(0, min(31, int(self.lt_g_var.get())))
        lt["b"]       = max(0, min(31, int(self.lt_b_var.get())))
        lt["flicker"] = bool(self.lt_fl_var.get())
        self.redraw_overlays()
        self.status.config(text=f"Updated Light #{self.selected_light_idx}.")

    # -----------------------------------------------------------------------
    # Multi-World & Exporting
    # -----------------------------------------------------------------------
    def on_switch_map(self, event=None):
        path = self.active_map_var.get()
        if not path or not os.path.isfile(path): return
        if self.proj_path:
            json.dump(self.proj, open(self.proj_path, "w", encoding="utf-8"), indent=2)
        self.proj = ensure_lights(ensure_elev(json.load(open(path, "r", encoding="utf-8"))))
        self.proj.setdefault("ns", os.path.splitext(os.path.basename(path))[0])
        self.proj.setdefault("map_id", f"MAP_{self.proj['ns'].upper()}")
        self.proj.setdefault("display_name", self.proj["ns"].title())
        self.proj_path = path
        self.selected_obj_idx = None; self.selected_warp_idx = None; self.selected_light_idx = None
        self.undo_stack.clear(); self.redo_stack.clear()
        self.redraw_all(); self.build_tool_panel()

    def new_world_wizard(self):
        ns = simpledialog.askstring("New World", "Short ID / namespace (e.g. world4):", initialvalue="world4")
        if not ns: return
        ns = re.sub(r'[^a-z0-9_]', '', ns.lower())
        if not ns: return
        map_id = f"MAP_{ns.upper()}"
        if map_id in self.dest_maps:
            messagebox.showerror("Exists", f"{map_id} already exists!")
            return
        dname = simpledialog.askstring("New World", "In-game display name:", initialvalue=ns.title()) or ns.title()
        w = simpledialog.askinteger("New World", "Width (tiles, min 16):", initialvalue=32, minvalue=16, maxvalue=96)
        if not w: return
        h = simpledialog.askinteger("New World", "Height (tiles, min 16):", initialvalue=32, minvalue=16, maxvalue=96)
        if not h: return

        if self.proj_path:
            json.dump(self.proj, open(self.proj_path, "w", encoding="utf-8"), indent=2)

        new_proj = build_blank_world(ns, map_id, dname, w, h)
        jpath = f"maps/{ns}.json"
        json.dump(new_proj, open(jpath, "w", encoding="utf-8"), indent=2)

        register_world_in_cpp(ns, map_id, dname, new_proj)
        self.dest_maps = read_map_ids()
        self.map_combo.config(values=self.map_json_list())
        self.active_map_var.set(jpath)
        self.on_switch_map()
        messagebox.showinfo("World Registered",
                            f"Created & registered {map_id}!\n\nTo warp there from MAP_WORLD:\n1. Switch Map dropdown back to maps/world.json\n2. Select Mode 6:Warps\n3. Shift+Click to place a warp and pick {map_id}!")

    def reset_default(self):
        if messagebox.askyesno("Reset", "Reset maps/world.json to default FluidiaGBA layout?"):
            self.push_undo()
            self.proj = build_default_world()
            self.redraw_all()

    def open_json(self):
        p = filedialog.askopenfilename(initialdir="maps", filetypes=[("Map JSON", "*.json")])
        if not p: return
        self.active_map_var.set(p)
        self.on_switch_map()

    def save_json(self):
        os.makedirs("maps", exist_ok=True)
        p = self.proj_path or f"maps/{self.proj.get('ns', 'world')}.json"
        self.proj_path = p
        json.dump(self.proj, open(p, "w", encoding="utf-8"), indent=2)
        self.status.config(text=f"Saved {p}")

    def export_to_game(self):
        self.save_json()
        ns = self.proj.get("ns", "world")
        export_terrain_header()
        export_map_header(self.proj, f"include/{ns}_map.h", ns)
        export_all_objects(self.proj)
        export_all_lights(self.proj)
        export_warps_for_project(self.proj)
        self.status.config(text=f"Exported include/{ns}_map.h, game_objects.h, game_lighting.h, and game_maps.h!")
        messagebox.showinfo("Export Complete", f"Exported {self.proj.get('map_id', 'MAP_WORLD')}!\nClick 'Build ROM' to compile.")

    def build_rom(self):
        self.status.config(text="Building ROM with make -j...")
        def worker():
            res = subprocess.run(["make", f"-j{os.cpu_count() or 4}"], capture_output=True, text=True)
            def done():
                if res.returncode == 0:
                    self.status.config(text="Build succeeded!")
                    messagebox.showinfo("Build Succeeded", "ROM compiled cleanly!")
                else:
                    self.status.config(text="Build failed.")
                    messagebox.showerror("Build Failed", res.stderr[-1500:] or res.stdout[-1500:])
            self.root.after(0, done)
        threading.Thread(target=worker, daemon=True).start()

if __name__ == "__main__":
    root = tk.Tk()
    MapEditorApp(root)
    root.mainloop()
