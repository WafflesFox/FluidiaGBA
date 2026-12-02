#!/usr/bin/env python3
"""
FluidiaGBA Final Smash Animator
-------------------------------
Scans `graphics/` (.json + .bmp) for Sprites vs Backgrounds and parses
`include/game_audio.h` + `include/game_play.h` + `audio/*.wav` for SFX.

Requirements:
    Python 3.9+ with tkinter and Pillow (`pip install pillow`)

Usage:
    python3 fs_animator.py [--root /path/to/FluidiaGBA]
"""

from __future__ import annotations

import argparse
from dataclasses import dataclass, field, asdict
import json
import math
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tkinter as tk
from tkinter import colorchooser, filedialog, messagebox, ttk
from typing import Optional

try:
    from PIL import Image, ImageTk
except ImportError:
    print("Pillow is required. Install it with: pip install pillow", file=sys.stderr)
    sys.exit(1)


GBA_W = 240
GBA_H = 160
ZOOM = 3
CANVAS_W = GBA_W * ZOOM
CANVAS_H = GBA_H * ZOOM

BG_TYPES = {"regular_bg", "affine_bg", "regular_bg_tiles", "affine_bg_tiles"}
SPRITE_TYPES = {"sprite", "sprite_tiles"}
EASINGS = ["linear", "step", "ease_in", "ease_out"]


# ============================================================================
# Asset & Audio Discovery
# ============================================================================

@dataclass
class SpriteAsset:
    name: str
    kind: str  # "sprite"
    width: int
    height: int
    frames: list[Image.Image]
    json_path: Path
    bmp_path: Path


@dataclass
class BgAsset:
    name: str
    kind: str  # "regular_bg" | "affine_bg"
    width: int
    height: int
    image: Image.Image
    json_path: Path
    bmp_path: Path


@dataclass
class SfxEntry:
    sfx_id: int
    item_name: str
    ev_flag: str = ""
    wav_path: Optional[Path] = None

    def label(self) -> str:
        ev = f" [{self.ev_flag}]" if self.ev_flag else ""
        wav = "" if self.wav_path else " (no wav)"
        return f"#{self.sfx_id:02d} {self.item_name}{ev}{wav}"


def load_butano_bmp(bmp_path: Path, transparent_index0: bool = True) -> Image.Image:
    raw = Image.open(bmp_path)
    if raw.mode == "P" and transparent_index0:
        idx_bytes = raw.tobytes()
        rgba = raw.convert("RGBA")
        px = bytearray(rgba.tobytes())
        for i, idx in enumerate(idx_bytes):
            if idx == 0:
                px[i * 4 + 3] = 0
        return Image.frombytes("RGBA", rgba.size, bytes(px))
    return raw.convert("RGBA")


def scan_graphics(root: Path) -> tuple[dict[str, SpriteAsset], dict[str, BgAsset]]:
    gfx_dir = root / "graphics"
    sprites: dict[str, SpriteAsset] = {}
    bgs: dict[str, BgAsset] = {}
    if not gfx_dir.is_dir():
        return sprites, bgs

    for json_path in sorted(gfx_dir.rglob("*.json")):
        bmp_path = json_path.with_suffix(".bmp")
        if not bmp_path.is_file():
            continue
        try:
            meta = json.loads(json_path.read_text(encoding="utf-8"))
        except Exception:
            continue

        atype = str(meta.get("type", "")).strip()
        stem = json_path.stem

        if atype in SPRITE_TYPES:
            img = load_butano_bmp(bmp_path, transparent_index0=True)
            fh = int(meta.get("height", img.height))
            if fh <= 0 or fh > img.height:
                fh = img.height
            count = max(1, img.height // fh)
            frames = [img.crop((0, i * fh, img.width, (i + 1) * fh)) for i in range(count)]
            sprites[stem] = SpriteAsset(stem, "sprite", img.width, fh, frames, json_path, bmp_path)
        elif atype in BG_TYPES:
            img = load_butano_bmp(bmp_path, transparent_index0=False)
            bgs[stem] = BgAsset(stem, atype, img.width, img.height, img, json_path, bmp_path)

    return sprites, bgs


def find_project_file(root: Path, filename: str) -> Optional[Path]:
    for cand in [root / "include" / filename, root / "src" / filename, root / filename]:
        if cand.is_file():
            return cand
    found = [p for p in root.rglob(filename) if p.is_file() and "build" not in p.parts]
    return found[0] if found else None


def scan_audio(root: Path) -> list[SfxEntry]:
    entries: dict[int, SfxEntry] = {}

    wav_map: dict[str, Path] = {}
    audio_dir = root / "audio"
    if audio_dir.is_dir():
        for w in audio_dir.rglob("*.wav"):
            wav_map[w.stem] = w

    audio_h = find_project_file(root, "game_audio.h")
    if audio_h:
        text = audio_h.read_text(encoding="utf-8", errors="ignore")
        for m in re.finditer(r"case\s+(\d+)\s*:\s*bn::sound_items::([A-Za-z0-9_]+)\.play\(", text):
            sid = int(m.group(1))
            name = m.group(2)
            entries[sid] = SfxEntry(sid, name, wav_path=wav_map.get(name))

    play_h = find_project_file(root, "game_play.h")
    ev_to_id: dict[int, list[str]] = {}
    if play_h:
        ptext = play_h.read_text(encoding="utf-8", errors="ignore")
        for m in re.finditer(r"if\s*\(\s*ev\s*&\s*battle::(EV_[A-Za-z0-9_]+)\s*\)\s*\{([^}]*)\}", ptext):
            ev_name = m.group(1)
            body = m.group(2)
            calls = re.findall(r"sfx\s*\(\s*(\d+)\s*\)", body)
            if len(calls) == 1:
                ev_to_id.setdefault(int(calls[0]), []).append(ev_name)
            elif calls:
                for c in calls:
                    ev_to_id.setdefault(int(c), []).append(ev_name)

    # Prefer well-known 1:1 EV flags for Final Smash scenes
    preferred_ev = {
        4: "EV_HIT",
        5: "EV_SMASH",
        6: "EV_KO",
        7: "EV_SWING",
        8: "EV_BLOCKED",
        9: "EV_FIGHT",
        12: "EV_SHIELD_ON",
        13: "EV_BOOM",
        15: "EV_ABSORB",
        16: "EV_GRAB",
        17: "EV_MINING",
        18: "EV_FINAL_SMASH",
        20: "EV_CHARGED",
        23: "EV_EAT",
        24: "EV_DEFLECT",
        25: "EV_ELECTRIC_S",
        26: "EV_ELECTRIC_M",
        27: "EV_ELECTRIC_H",
    }
    for sid, entry in entries.items():
        if sid in preferred_ev:
            entry.ev_flag = preferred_ev[sid]
        elif sid in ev_to_id:
            entry.ev_flag = ev_to_id[sid][0]

    return [entries[k] for k in sorted(entries)]


class AudioPlayer:
    def __init__(self) -> None:
        self._cmd: Optional[str] = None
        for tool in ("pw-play", "paplay", "aplay"):
            if shutil.which(tool):
                self._cmd = tool
                break
        self._pygame = None
        if self._cmd is None:
            try:
                import pygame
                pygame.mixer.init()
                self._pygame = pygame
            except Exception:
                pass

    def play(self, wav_path: Optional[Path]) -> None:
        if not wav_path or not wav_path.is_file():
            return
        if self._cmd:
            try:
                subprocess.Popen(
                    [self._cmd, str(wav_path)],
                    stdout=subprocess.DEVNULL,
                    stderr=subprocess.DEVNULL,
                )
            except Exception:
                pass
        elif self._pygame:
            try:
                self._pygame.mixer.Sound(str(wav_path)).play()
            except Exception:
                pass


# ============================================================================
# Animation Data Model
# ============================================================================

@dataclass
class ActorKeyframe:
    frame: int = 0
    x: float = 0.0
    y: float = 16.0
    scale_x: float = 1.5
    scale_y: float = 1.5
    angle: float = 0.0
    spr_frame: int = 0
    h_flip: bool = False
    visible: bool = True
    z_order: int = -1
    tint_color: str = "#ffffff"
    tint_alpha: float = 0.0
    easing: str = "linear"


@dataclass
class ActorTrack:
    name: str
    asset: str  # "ATTACKER", "VICTIM", or sprite stem
    role: str = "extra"  # "attacker", "victim", "extra"
    keyframes: list[ActorKeyframe] = field(default_factory=list)


@dataclass
class BgKeyframe:
    frame: int = 0
    bg_asset: str = ""
    x: float = 0.0
    y: float = 0.0
    shake_x: float = 0.0
    shake_y: float = 0.0
    flash: float = 0.0
    easing: str = "linear"


@dataclass
class SfxCue:
    frame: int = 0
    sfx_id: int = 13


@dataclass
class BannerCue:
    text: str = "FINAL SMASH!"
    x: int = 0
    y: int = -58
    start_frame: int = 0
    end_frame: int = 24


@dataclass
class FsProject:
    anim_id: str = "custom_fs"
    total_frames: int = 150
    preview_attacker: str = "rodgey"
    preview_victim: str = "waffle"
    bg_keyframes: list[BgKeyframe] = field(default_factory=list)
    actors: list[ActorTrack] = field(default_factory=list)
    sfx_cues: list[SfxCue] = field(default_factory=list)
    banners: list[BannerCue] = field(default_factory=list)


def ease_t(t: float, mode: str) -> float:
    if mode == "step":
        return 0.0
    if mode == "ease_in":
        return t * t
    if mode == "ease_out":
        return 1.0 - (1.0 - t) * (1.0 - t)
    return t


def lerp(a: float, b: float, t: float) -> float:
    return a + (b - a) * t


def hex_to_rgb(h: str) -> tuple[int, int, int]:
    h = h.lstrip("#")
    if len(h) != 6:
        return (255, 255, 255)
    return (int(h[0:2], 16), int(h[2:4], 16), int(h[4:6], 16))


def rgb_to_gba5(rgb: tuple[int, int, int]) -> tuple[int, int, int]:
    return (rgb[0] * 31 // 255, rgb[1] * 31 // 255, rgb[2] * 31 // 255)


def eval_actor_at(actor: ActorTrack, f: int) -> ActorKeyframe:
    kfs = sorted(actor.keyframes, key=lambda k: k.frame)
    if not kfs:
        return ActorKeyframe(frame=f)
    if f <= kfs[0].frame:
        r = ActorKeyframe(**asdict(kfs[0]))
        r.frame = f
        return r
    if f >= kfs[-1].frame:
        r = ActorKeyframe(**asdict(kfs[-1]))
        r.frame = f
        return r

    prev_kf = kfs[0]
    next_kf = kfs[-1]
    for i in range(len(kfs) - 1):
        if kfs[i].frame <= f <= kfs[i + 1].frame:
            prev_kf = kfs[i]
            next_kf = kfs[i + 1]
            break

    span = max(1, next_kf.frame - prev_kf.frame)
    raw_t = (f - prev_kf.frame) / span
    t = ease_t(raw_t, prev_kf.easing)

    return ActorKeyframe(
        frame=f,
        x=lerp(prev_kf.x, next_kf.x, t),
        y=lerp(prev_kf.y, next_kf.y, t),
        scale_x=lerp(prev_kf.scale_x, next_kf.scale_x, t),
        scale_y=lerp(prev_kf.scale_y, next_kf.scale_y, t),
        angle=lerp(prev_kf.angle, next_kf.angle, t),
        spr_frame=prev_kf.spr_frame if prev_kf.easing == "step" else round(lerp(prev_kf.spr_frame, next_kf.spr_frame, raw_t)),
        h_flip=prev_kf.h_flip,
        visible=prev_kf.visible,
        z_order=prev_kf.z_order,
        tint_color=prev_kf.tint_color,
        tint_alpha=lerp(prev_kf.tint_alpha, next_kf.tint_alpha, t),
        easing=prev_kf.easing,
    )


def eval_bg_at(proj: FsProject, f: int) -> BgKeyframe:
    kfs = sorted(proj.bg_keyframes, key=lambda k: k.frame)
    if not kfs:
        return BgKeyframe(frame=f)
    if f <= kfs[0].frame:
        r = BgKeyframe(**asdict(kfs[0]))
        r.frame = f
        return r
    if f >= kfs[-1].frame:
        r = BgKeyframe(**asdict(kfs[-1]))
        r.frame = f
        return r

    prev_kf = kfs[0]
    next_kf = kfs[-1]
    for i in range(len(kfs) - 1):
        if kfs[i].frame <= f <= kfs[i + 1].frame:
            prev_kf = kfs[i]
            next_kf = kfs[i + 1]
            break

    span = max(1, next_kf.frame - prev_kf.frame)
    t = ease_t((f - prev_kf.frame) / span, prev_kf.easing)
    return BgKeyframe(
        frame=f,
        bg_asset=prev_kf.bg_asset,
        x=lerp(prev_kf.x, next_kf.x, t),
        y=lerp(prev_kf.y, next_kf.y, t),
        shake_x=lerp(prev_kf.shake_x, next_kf.shake_x, t),
        shake_y=lerp(prev_kf.shake_y, next_kf.shake_y, t),
        flash=lerp(prev_kf.flash, next_kf.flash, t),
        easing=prev_kf.easing,
    )


# ============================================================================
# C++ Exporter (FluidiaGBA battle_fs_<id>.h)
# ============================================================================

def export_cpp(proj: FsProject, sfx_list: list[SfxEntry]) -> str:
    sfx_by_id = {s.sfx_id: s for s in sfx_list}
    ident = re.sub(r"[^A-Za-z0-9_]", "_", proj.anim_id.strip() or "custom_fs").lower()
    total = max(2, proj.total_frames)

    # Map actors to Battle's built-in slots
    extra_slots = [
        ("_fs_cart", "_fs_cart_mat", None),
        ("_fs_impact", None, None),
        ("_fs_spark", None, None),
        ("_fs_beam[0]", "_fs_beam_mat", None),
        ("_fs_beam[1]", "_fs_beam_mat", None),
        ("_fs_beam[2]", "_fs_beam_mat", None),
        ("_fs_beam[3]", "_fs_beam_mat", None),
        ("_fs_beam[4]", "_fs_beam_mat", None),
        ("_fs_aura[0]", None, None),
        ("_fs_aura[1]", None, None),
    ]

    actor_map: list[tuple[ActorTrack, str, Optional[str], Optional[str]]] = []
    ex_idx = 0
    for act in proj.actors:
        if act.asset == "ATTACKER":
            actor_map.append((act, "_fs_atk", "_fs_atk_mat", "_fs_atk_pal"))
        elif act.asset == "VICTIM":
            actor_map.append((act, "_fs_vic", "_fs_vic_mat", "_fs_vic_pal"))
        else:
            if ex_idx < len(extra_slots):
                sp, mat, pal = extra_slots[ex_idx]
                ex_idx += 1
                actor_map.append((act, sp, mat, pal))

    # Build lookup tables / piecewise expressions per actor
    def item_expr(asset: str) -> str:
        if asset == "ATTACKER":
            return "atk_def->sprite"
        if asset == "VICTIM":
            return "vic_def->sprite"
        return f"(&bn::sprite_items::{asset})"

    def tiles_expr(asset: str) -> str:
        if asset == "ATTACKER":
            return "atk_def->sprite->tiles_item()"
        if asset == "VICTIM":
            return "vic_def->sprite->tiles_item()"
        return f"bn::sprite_items::{asset}.tiles_item()"

    bg_kfs = sorted(proj.bg_keyframes, key=lambda k: k.frame) or [BgKeyframe(0, "fs_bg")]
    first_bg = bg_kfs[0].bg_asset or "fs_bg"

    lines: list[str] = []
    lines.append("// ================================================================================================")
    lines.append(f"// Final smash cutscene: {ident} (Generated by FluidiaGBA Final Smash Animator)")
    lines.append("//")
    lines.append("// NOT a normal header: these are member functions of `class Battle` (battle.h), and battle.h #includes")
    lines.append("// this file INSIDE the class body. Do not include it anywhere else.")
    lines.append("// ================================================================================================")
    lines.append("")
    lines.append(f"        void build_{ident}_fs(bn::sprite_text_generator& text)")
    lines.append("        {")
    lines.append("            const FighterDef* atk_def = fighter_def(_fs_attacker);")
    lines.append("            const FighterDef* vic_def = fighter_def(_fs_victim);")
    lines.append("")
    lines.append(f"            _fs_bg = bn::regular_bg_items::{first_bg}.create_bg({round(bg_kfs[0].x)}, {round(bg_kfs[0].y)});")
    lines.append("            _fs_bg->set_priority(3);")
    lines.append("")

    used_mats: set[str] = set()
    for act, sp, mat, pal in actor_map:
        st = eval_actor_at(act, 0)
        lines.append(f"            // Actor: {act.name} ({act.asset})")
        if mat and mat not in used_mats:
            used_mats.add(mat)
            lines.append(f"            {mat} = bn::sprite_affine_mat_ptr::create();")
            lines.append(f"            {mat}->set_scale({max(0.05, st.scale_x):.2f}, {max(0.05, st.scale_y):.2f});")
        if pal:
            lines.append(f"            {pal} = bn::sprite_palette_ptr::create_new({item_expr(act.asset)}->palette_item());")
            if act.asset == "ATTACKER":
                lines.append(f"            if(_fs_attacker == 1)      {{ {pal}->set_fade(bn::color(31, 6, 6), 0.35); }}")
                lines.append(f"            else if(_fs_attacker == 2) {{ {pal}->set_fade(bn::color(6, 12, 31), 0.35); }}")
            elif act.asset == "VICTIM":
                lines.append(f"            if(_fs_victim == 1)      {{ {pal}->set_fade(bn::color(31, 6, 6), 0.35); }}")
                lines.append(f"            else if(_fs_victim == 2) {{ {pal}->set_fade(bn::color(6, 12, 31), 0.35); }}")

        fr_expr = f"safe_frame(*{item_expr(act.asset)}, {st.spr_frame}, 0)"
        lines.append(f"            {sp} = {item_expr(act.asset)}->create_sprite({round(st.x)}, {round(st.y)}, {fr_expr});")
        lines.append(f"            {sp}->set_bg_priority(0);")
        lines.append(f"            {sp}->set_z_order({st.z_order});")
        if mat:
            lines.append(f"            {sp}->set_affine_mat(*{mat});")
            lines.append(f"            {sp}->set_double_size_mode(bn::sprite_double_size_mode::ENABLED);")
        if pal:
            lines.append(f"            {sp}->set_palette(*{pal});")
        lines.append(f"            {sp}->set_visible({'true' if st.visible else 'false'});")
        lines.append("")

    if proj.banners:
        b0 = proj.banners[0]
        safe_txt = b0.text.replace('"', '\\"')
        lines.append("            text.set_center_alignment();")
        lines.append(f'            text.generate({b0.x}, {b0.y}, "{safe_txt}", _fs_banner);')
        lines.append("            for(bn::sprite_ptr& sp : _fs_banner) { sp.set_bg_priority(0); sp.set_z_order(-10); }")
    else:
        lines.append("            (void)text;")
    lines.append("        }")
    lines.append("")
    lines.append(f"        void update_{ident}_fs(bn::sprite_text_generator& text)")
    lines.append("        {")
    lines.append("            (void)text;")
    lines.append("            const FighterDef* atk_def = fighter_def(_fs_attacker);")
    lines.append("            const FighterDef* vic_def = fighter_def(_fs_victim);")
    lines.append("            (void)atk_def; (void)vic_def;")
    lines.append("            const int t = _fs_timer++;")
    lines.append("")

    # Banners
    for b in proj.banners:
        if b.end_frame > b.start_frame:
            lines.append(f"            if(t == {b.end_frame}) {{ _fs_banner.clear(); }}")

    # SFX events grouped by frame
    cues_by_f: dict[int, list[SfxEntry]] = {}
    for cue in proj.sfx_cues:
        se = sfx_by_id.get(cue.sfx_id)
        if se:
            cues_by_f.setdefault(cue.frame, []).append(se)
    for f in sorted(cues_by_f):
        evs = []
        directs = []
        for se in cues_by_f[f]:
            if se.ev_flag:
                if se.ev_flag not in evs:
                    evs.append(se.ev_flag)
            else:
                directs.append(f"bn::sound_items::{se.item_name}.play();")
        parts = []
        if evs:
            parts.append("events |= " + " | ".join(evs) + ";")
        parts.extend(directs)
        lines.append(f"            if(t == {f}) {{ {' '.join(parts)} }}")
    if cues_by_f:
        lines.append("")

    # Background position / swap / flash / shake per keyframe segment
    lines.append("            // Background, shake & flash")
    lines.append("            int bg_x = 0, bg_y = 0, sx = 0, sy = 0;")
    lines.append("            bn::fixed flash_amt = 0;")
    if len(bg_kfs) == 1:
        bk = bg_kfs[0]
        lines.append(f"            bg_x = {round(bk.x)}; bg_y = {round(bk.y)};")
        if bk.flash > 0:
            lines.append(f"            flash_amt = bn::fixed({bk.flash:.2f});")
    else:
        for i in range(len(bg_kfs)):
            k0 = bg_kfs[i]
            if i + 1 < len(bg_kfs):
                k1 = bg_kfs[i + 1]
                cond = "if" if i == 0 else "else if"
                lines.append(f"            {cond}(t >= {k0.frame} && t < {k1.frame})")
                lines.append("            {")
                if k1.bg_asset and k1.bg_asset != k0.bg_asset:
                    pass
                span = max(1, k1.frame - k0.frame)
                if k0.easing == "step":
                    lines.append(f"                bg_x = {round(k0.x)}; bg_y = {round(k0.y)};")
                    lines.append(f"                flash_amt = bn::fixed({k0.flash:.2f});")
                else:
                    lines.append(f"                const int dt = t - {k0.frame};")
                    lines.append(f"                bg_x = {round(k0.x)} + ({round(k1.x - k0.x)}) * dt / {span};")
                    lines.append(f"                bg_y = {round(k0.y)} + ({round(k1.y - k0.y)}) * dt / {span};")
                    lines.append(f"                flash_amt = bn::fixed({k0.flash:.2f}) + (bn::fixed({k1.flash:.2f}) - bn::fixed({k0.flash:.2f})) * dt / {span};")
                sh_max = max(k0.shake_x, k1.shake_x, k0.shake_y, k1.shake_y)
                if sh_max > 0:
                    px = round(max(k0.shake_x, k1.shake_x))
                    py = round(max(k0.shake_y, k1.shake_y))
                    lines.append(f"                sx = (t % 2 == 0) ? {px} : -{px};")
                    lines.append(f"                sy = (t % 4 < 2) ? {py} : -{py};")
                lines.append("            }")
            else:
                lines.append("            else")
                lines.append("            {")
                lines.append(f"                bg_x = {round(k0.x)}; bg_y = {round(k0.y)};")
                lines.append(f"                flash_amt = bn::fixed({k0.flash:.2f});")
                lines.append("            }")
            if i > 0 and k0.bg_asset and k0.bg_asset != bg_kfs[i - 1].bg_asset:
                lines.append(f"            if(t == {k0.frame}) {{ _fs_bg = bn::regular_bg_items::{k0.bg_asset}.create_bg(bg_x, bg_y); _fs_bg->set_priority(3); }}")

    lines.append("            if(_fs_bg) { _fs_bg->set_position(bg_x + sx, bg_y + sy); }")
    lines.append("            set_flash(flash_amt);")
    lines.append("")

    # Actors
    for act, sp, mat, pal in actor_map:
        kfs = sorted(act.keyframes, key=lambda k: k.frame)
        if not kfs:
            continue
        lines.append(f"            // Update {act.name}")
        lines.append("            {")
        lines.append("                int ax = 0, ay = 0, afr = 0;")
        lines.append("                bool avis = true, aflip = false;")
        if mat:
            lines.append("                bn::fixed asx = 1.5, asy = 1.5, aang = 0;")
        if pal:
            lines.append("                bn::color atint(0, 0, 0); bn::fixed aalpha = 0;")

        if len(kfs) == 1:
            k0 = kfs[0]
            lines.append(f"                ax = {round(k0.x)}; ay = {round(k0.y)}; afr = {k0.spr_frame};")
            lines.append(f"                avis = {'true' if k0.visible else 'false'}; aflip = {'true' if k0.h_flip else 'false'};")
            if mat:
                lines.append(f"                asx = bn::fixed({max(0.05, k0.scale_x):.2f}); asy = bn::fixed({max(0.05, k0.scale_y):.2f}); aang = bn::fixed({k0.angle % 360:.1f});")
            if pal and k0.tint_alpha > 0:
                r5, g5, b5 = rgb_to_gba5(hex_to_rgb(k0.tint_color))
                lines.append(f"                atint = bn::color({r5}, {g5}, {b5}); aalpha = bn::fixed({k0.tint_alpha:.2f});")
        else:
            for i in range(len(kfs)):
                k0 = kfs[i]
                if i + 1 < len(kfs):
                    k1 = kfs[i + 1]
                    span = max(1, k1.frame - k0.frame)
                    cond = "if" if i == 0 else "else if"
                    lines.append(f"                {cond}(t >= {k0.frame} && t < {k1.frame})")
                    lines.append("                {")
                    lines.append(f"                    avis = {'true' if k0.visible else 'false'}; aflip = {'true' if k0.h_flip else 'false'};")
                    if k0.easing == "step":
                        lines.append(f"                    ax = {round(k0.x)}; ay = {round(k0.y)}; afr = {k0.spr_frame};")
                        if mat:
                            lines.append(f"                    asx = bn::fixed({max(0.05, k0.scale_x):.2f}); asy = bn::fixed({max(0.05, k0.scale_y):.2f}); aang = bn::fixed({k0.angle % 360:.1f});")
                    else:
                        lines.append(f"                    const int dt = t - {k0.frame};")
                        lines.append(f"                    ax = {round(k0.x)} + ({round(k1.x - k0.x)}) * dt / {span};")
                        lines.append(f"                    ay = {round(k0.y)} + ({round(k1.y - k0.y)}) * dt / {span};")
                        lines.append(f"                    afr = {k0.spr_frame} + ({k1.spr_frame - k0.spr_frame}) * dt / {span};")
                        if mat:
                            lines.append(f"                    asx = bn::fixed({max(0.05, k0.scale_x):.2f}) + (bn::fixed({max(0.05, k1.scale_x):.2f}) - bn::fixed({max(0.05, k0.scale_x):.2f})) * dt / {span};")
                            lines.append(f"                    asy = bn::fixed({max(0.05, k0.scale_y):.2f}) + (bn::fixed({max(0.05, k1.scale_y):.2f}) - bn::fixed({max(0.05, k0.scale_y):.2f})) * dt / {span};")
                            lines.append(f"                    aang = bn::fixed({k0.angle % 360:.1f}) + (bn::fixed({k1.angle - k0.angle:.1f})) * dt / {span};")
                    if pal:
                        r5, g5, b5 = rgb_to_gba5(hex_to_rgb(k0.tint_color))
                        lines.append(f"                    atint = bn::color({r5}, {g5}, {b5});")
                        lines.append(f"                    aalpha = bn::fixed({k0.tint_alpha:.2f}) + (bn::fixed({k1.tint_alpha:.2f}) - bn::fixed({k0.tint_alpha:.2f})) * dt / {span};" if k0.easing != "step" else f"                    aalpha = bn::fixed({k0.tint_alpha:.2f});")
                    lines.append("                }")
                else:
                    lines.append("                else")
                    lines.append("                {")
                    lines.append(f"                    ax = {round(k0.x)}; ay = {round(k0.y)}; afr = {k0.spr_frame};")
                    lines.append(f"                    avis = {'true' if k0.visible else 'false'}; aflip = {'true' if k0.h_flip else 'false'};")
                    if mat:
                        lines.append(f"                    asx = bn::fixed({max(0.05, k0.scale_x):.2f}); asy = bn::fixed({max(0.05, k0.scale_y):.2f}); aang = bn::fixed({k0.angle % 360:.1f});")
                    if pal:
                        r5, g5, b5 = rgb_to_gba5(hex_to_rgb(k0.tint_color))
                        lines.append(f"                    atint = bn::color({r5}, {g5}, {b5}); aalpha = bn::fixed({k0.tint_alpha:.2f});")
                    lines.append("                }")

        lines.append(f"                {sp}->set_visible(avis);")
        lines.append("                if(avis)")
        lines.append("                {")
        lines.append(f"                    {sp}->set_position(ax + sx, ay + sy);")
        lines.append(f"                    {sp}->set_tiles({tiles_expr(act.asset)}, safe_frame(*{item_expr(act.asset)}, afr, 0));")
        if mat:
            lines.append(f"                    {mat}->set_scale(asx > bn::fixed(0.05) ? asx : bn::fixed(0.05), asy > bn::fixed(0.05) ? asy : bn::fixed(0.05));")
            lines.append("                    bn::fixed norm_ang = aang;")
            lines.append("                    while(norm_ang < 0) { norm_ang += 360; }")
            lines.append("                    while(norm_ang >= 360) { norm_ang -= 360; }")
            lines.append(f"                    {mat}->set_rotation_angle(norm_ang);")
            lines.append(f"                    {mat}->set_horizontal_flip(aflip);")
        else:
            lines.append(f"                    {sp}->set_horizontal_flip(aflip);")
        if pal:
            lines.append(f"                    {pal}->set_fade(atint, aalpha);")
        lines.append("                }")
        lines.append("            }")
        lines.append("")

    lines.append(f"            if(t >= {total})")
    lines.append("            {")
    lines.append("                unload_fs_gfx();")
    lines.append("                _phase = PH_FS_EXIT;")
    lines.append("            }")
    lines.append("        }")
    return "\n".join(lines) + "\n"


# ============================================================================
# GUI Application
# ============================================================================

class FinalSmashAnimatorApp:
    def __init__(self, root_dir: Path) -> None:
        self.project_root = root_dir
        self.sprites, self.bgs = scan_graphics(root_dir)
        self.sfx_list = scan_audio(root_dir)
        self.sfx_by_id = {s.sfx_id: s for s in self.sfx_list}
        self.audio = AudioPlayer()

        self.tk = tk.Tk()
        self.tk.title(f"FluidiaGBA Final Smash Animator — {root_dir.name}")
        self.tk.geometry("1420x860")
        self.tk.configure(bg="#1b1d24")

        self.proj = self._default_project()
        self.cur_frame = 0
        self.playing = False
        self.loop_play = tk.BooleanVar(value=True)
        self.selected_actor_idx = 0 if self.proj.actors else -1
        self._drag_state: Optional[tuple[int, float, float, float, float]] = None
        self._tk_refs: list[ImageTk.PhotoImage] = []
        self._strip_refs: list[ImageTk.PhotoImage] = []

        self._build_styles()
        self._build_ui()
        self._refresh_asset_lists()
        self._refresh_actor_combo()
        self._load_inspector_for_frame()
        self._render_all()

        self.tk.bind("<space>", lambda e: self._toggle_play() if not self._focus_in_entry() else None)
        self.tk.bind("<Left>", lambda e: self._step_frame(-1) if not self._focus_in_entry() else None)
        self.tk.bind("<Right>", lambda e: self._step_frame(1) if not self._focus_in_entry() else None)

    def _focus_in_entry(self) -> bool:
        w = self.tk.focus_get()
        return isinstance(w, (tk.Entry, ttk.Entry, ttk.Spinbox, ttk.Combobox))

    def _default_project(self) -> FsProject:
        bg0 = "fs_bg" if "fs_bg" in self.bgs else (next(iter(self.bgs)) if self.bgs else "")
        atk_prev = "rodgey" if "rodgey" in self.sprites else (next(iter(self.sprites)) if self.sprites else "")
        vic_prev = "waffle" if "waffle" in self.sprites else atk_prev
        return FsProject(
            anim_id="rodgey_katana",
            total_frames=140,
            preview_attacker=atk_prev,
            preview_victim=vic_prev,
            bg_keyframes=[
                BgKeyframe(0, bg0, 0, 0, 0, 0, 1.0),
                BgKeyframe(12, bg0, -40, 0, 0, 0, 0.0),
                BgKeyframe(128, bg0, -320, 0, 0, 0, 0.0),
                BgKeyframe(140, bg0, -360, 0, 0, 0, 1.0),
            ],
            actors=[
                ActorTrack("Attacker", "ATTACKER", "attacker", [
                    ActorKeyframe(0, -60, 16, 1.5, 1.5, 0, 0, False, True, -2),
                    ActorKeyframe(45, -18, 16, 1.5, 1.5, 0, 46, False, True, -2),
                ]),
                ActorTrack("Victim", "VICTIM", "victim", [
                    ActorKeyframe(0, 36, 16, 1.5, 1.5, 0, 27, True, True, -1),
                    ActorKeyframe(65, 36, 16, 1.5, 1.5, 0, 27, True, True, -1),
                    ActorKeyframe(110, 140, -32, 1.5, 1.5, 0, 27, True, True, -1),
                ]),
            ],
            sfx_cues=[SfxCue(45, 13)] if 13 in self.sfx_by_id else [],
            banners=[BannerCue("FINAL SMASH!", 0, -58, 0, 28)],
        )

    def _build_styles(self) -> None:
        style = ttk.Style()
        style.theme_use("clam")
        style.configure(".", background="#232630", foreground="#e6e9ef", fieldbackground="#181a21")
        style.configure("TFrame", background="#232630")
        style.configure("TLabel", background="#232630", foreground="#e6e9ef")
        style.configure("TButton", background="#353b4a", foreground="#ffffff", padding=4)
        style.map("TButton", background=[("active", "#495268")])
        style.configure("TNotebook", background="#1b1d24")
        style.configure("TNotebook.Tab", background="#2d313d", foreground="#cdd3df", padding=(10, 4))
        style.map("TNotebook.Tab", background=[("selected", "#424a5e")])

    def _build_ui(self) -> None:
        # Top Menu / Toolbar
        top = ttk.Frame(self.tk, padding=6)
        top.pack(fill=tk.X)

        ttk.Button(top, text="New", command=self._new_project).pack(side=tk.LEFT, padx=2)
        ttk.Button(top, text="Open JSON", command=self._load_json).pack(side=tk.LEFT, padx=2)
        ttk.Button(top, text="Save JSON", command=self._save_json).pack(side=tk.LEFT, padx=2)
        ttk.Button(top, text="Export C++ (.h)", command=self._export_cpp_dialog).pack(side=tk.LEFT, padx=6)
        ttk.Button(top, text="Reload Assets", command=self._reload_assets).pack(side=tk.LEFT, padx=2)

        ttk.Label(top, text="   Anim ID:").pack(side=tk.LEFT)
        self.var_anim_id = tk.StringVar(value=self.proj.anim_id)
        ttk.Entry(top, textvariable=self.var_anim_id, width=16).pack(side=tk.LEFT, padx=4)

        ttk.Label(top, text="Frames:").pack(side=tk.LEFT)
        self.var_total_frames = tk.IntVar(value=self.proj.total_frames)
        sp_tot = ttk.Spinbox(top, from_=10, to=900, textvariable=self.var_total_frames, width=5, command=self._on_scene_meta_change)
        sp_tot.pack(side=tk.LEFT, padx=4)
        sp_tot.bind("<Return>", lambda e: self._on_scene_meta_change())

        ttk.Label(top, text="   Preview Atk:").pack(side=tk.LEFT)
        self.var_prev_atk = tk.StringVar(value=self.proj.preview_attacker)
        cb_atk = ttk.Combobox(top, textvariable=self.var_prev_atk, values=sorted(self.sprites), width=11, state="readonly")
        cb_atk.pack(side=tk.LEFT, padx=2)
        cb_atk.bind("<<ComboboxSelected>>", lambda e: self._on_scene_meta_change())

        ttk.Label(top, text="Vic:").pack(side=tk.LEFT)
        self.var_prev_vic = tk.StringVar(value=self.proj.preview_victim)
        cb_vic = ttk.Combobox(top, textvariable=self.var_prev_vic, values=sorted(self.sprites), width=11, state="readonly")
        cb_vic.pack(side=tk.LEFT, padx=2)
        cb_vic.bind("<<ComboboxSelected>>", lambda e: self._on_scene_meta_change())

        # Main 3-column body
        body = ttk.Frame(self.tk)
        body.pack(fill=tk.BOTH, expand=True, padx=6, pady=2)

        # ---- Left: Asset & Audio Browser ----
        left = ttk.Frame(body, width=260)
        left.pack(side=tk.LEFT, fill=tk.Y, padx=(0, 6))
        left.pack_propagate(False)

        nb = ttk.Notebook(left)
        nb.pack(fill=tk.BOTH, expand=True)

        # Sprites Tab
        tab_spr = ttk.Frame(nb, padding=4)
        nb.add(tab_spr, text="Sprites")
        self.list_sprites = tk.Listbox(tab_spr, bg="#181a21", fg="#e6e9ef", selectbackground="#4565a8", borderwidth=0)
        self.list_sprites.pack(fill=tk.BOTH, expand=True)
        self.list_sprites.bind("<<ListboxSelect>>", lambda e: self._preview_selected_sprite())
        self.lbl_spr_preview = ttk.Label(tab_spr, text="")
        self.lbl_spr_preview.pack(pady=4)
        ttk.Button(tab_spr, text="+ Add Sprite Actor", command=self._add_selected_sprite_actor).pack(fill=tk.X, pady=2)
        f_dyn = ttk.Frame(tab_spr)
        f_dyn.pack(fill=tk.X)
        ttk.Button(f_dyn, text="+ Attacker", command=lambda: self._add_actor("Attacker", "ATTACKER", "attacker")).pack(side=tk.LEFT, expand=True, fill=tk.X, padx=1)
        ttk.Button(f_dyn, text="+ Victim", command=lambda: self._add_actor("Victim", "VICTIM", "victim")).pack(side=tk.LEFT, expand=True, fill=tk.X, padx=1)

        # BGs Tab
        tab_bg = ttk.Frame(nb, padding=4)
        nb.add(tab_bg, text="BGs")
        self.list_bgs = tk.Listbox(tab_bg, bg="#181a21", fg="#e6e9ef", selectbackground="#4565a8", borderwidth=0)
        self.list_bgs.pack(fill=tk.BOTH, expand=True)
        self.list_bgs.bind("<<ListboxSelect>>", lambda e: self._preview_selected_bg())
        self.lbl_bg_preview = ttk.Label(tab_bg, text="")
        self.lbl_bg_preview.pack(pady=4)
        ttk.Button(tab_bg, text="Set BG at Current Frame", command=self._set_bg_at_frame).pack(fill=tk.X, pady=2)

        # SFX Tab
        tab_sfx = ttk.Frame(nb, padding=4)
        nb.add(tab_sfx, text="SFX")
        self.list_sfx = tk.Listbox(tab_sfx, bg="#181a21", fg="#e6e9ef", selectbackground="#4565a8", borderwidth=0)
        self.list_sfx.pack(fill=tk.BOTH, expand=True)
        self.list_sfx.bind("<Double-Button-1>", lambda e: self._play_selected_sfx())
        f_sfx_btn = ttk.Frame(tab_sfx)
        f_sfx_btn.pack(fill=tk.X, pady=3)
        ttk.Button(f_sfx_btn, text="Play SFX", command=self._play_selected_sfx).pack(side=tk.LEFT, expand=True, fill=tk.X, padx=1)
        ttk.Button(f_sfx_btn, text="+ Cue Here", command=self._add_sfx_cue_here).pack(side=tk.LEFT, expand=True, fill=tk.X, padx=1)
        ttk.Button(tab_sfx, text="Remove SFX at Frame", command=self._remove_sfx_at_frame).pack(fill=tk.X)

        # ---- Center: GBA Stage Canvas ----
        center = ttk.Frame(body)
        center.pack(side=tk.LEFT, fill=tk.BOTH, expand=True)

        self.canvas = tk.Canvas(
            center, width=CANVAS_W, height=CANVAS_H,
            bg="#0e1015", highlightthickness=2, highlightbackground="#4a5572",
        )
        self.canvas.pack(pady=4)
        self.canvas.bind("<Button-1>", self._on_canvas_down)
        self.canvas.bind("<B1-Motion>", self._on_canvas_drag)
        self.canvas.bind("<ButtonRelease-1>", self._on_canvas_up)

        # Transport Controls
        trans = ttk.Frame(center, padding=4)
        trans.pack(fill=tk.X)
        ttk.Button(trans, text="|<", width=3, command=lambda: self._goto_frame(0)).pack(side=tk.LEFT, padx=2)
        ttk.Button(trans, text="<", width=3, command=lambda: self._step_frame(-1)).pack(side=tk.LEFT, padx=2)
        self.btn_play = ttk.Button(trans, text="Play", width=7, command=self._toggle_play)
        self.btn_play.pack(side=tk.LEFT, padx=4)
        ttk.Button(trans, text=">", width=3, command=lambda: self._step_frame(1)).pack(side=tk.LEFT, padx=2)
        ttk.Checkbutton(trans, text="Loop", variable=self.loop_play).pack(side=tk.LEFT, padx=6)

        self.lbl_time = ttk.Label(trans, text="t = 0 / 140 (0.00s)", font=("TkFixedFont", 10, "bold"))
        self.lbl_time.pack(side=tk.LEFT, padx=10)

        self.lbl_oam = ttk.Label(trans, text="Sprites: 0 | BGs: 0")
        self.lbl_oam.pack(side=tk.RIGHT, padx=6)

        # ---- Right: Inspector ----
        right = ttk.Frame(body, width=330)
        right.pack(side=tk.RIGHT, fill=tk.Y, padx=(6, 0))
        right.pack_propagate(False)

        r_nb = ttk.Notebook(right)
        r_nb.pack(fill=tk.BOTH, expand=True)

        # Actor Inspector
        tab_act = ttk.Frame(r_nb, padding=6)
        r_nb.add(tab_act, text="Actor")

        row0 = ttk.Frame(tab_act)
        row0.pack(fill=tk.X, pady=2)
        ttk.Label(row0, text="Actor:").pack(side=tk.LEFT)
        self.var_actor_sel = tk.StringVar()
        self.cb_actor = ttk.Combobox(row0, textvariable=self.var_actor_sel, state="readonly", width=18)
        self.cb_actor.pack(side=tk.LEFT, padx=4, fill=tk.X, expand=True)
        self.cb_actor.bind("<<ComboboxSelected>>", self._on_actor_combo)
        ttk.Button(row0, text="Del", width=4, command=self._delete_selected_actor).pack(side=tk.LEFT)

        self.var_x = tk.DoubleVar(value=0)
        self.var_y = tk.DoubleVar(value=16)
        self.var_sx = tk.DoubleVar(value=1.5)
        self.var_sy = tk.DoubleVar(value=1.5)
        self.var_ang = tk.DoubleVar(value=0)
        self.var_spr_fr = tk.IntVar(value=0)
        self.var_z = tk.IntVar(value=-1)
        self.var_flip = tk.BooleanVar(value=False)
        self.var_vis = tk.BooleanVar(value=True)
        self.var_tint_col = tk.StringVar(value="#ffffff")
        self.var_tint_a = tk.DoubleVar(value=0.0)
        self.var_easing = tk.StringVar(value="linear")

        grid = ttk.Frame(tab_act)
        grid.pack(fill=tk.X, pady=4)

        def add_num(r: int, c: int, label: str, var: tk.Variable, lo: float, hi: float, inc: float = 1.0) -> None:
            ttk.Label(grid, text=label).grid(row=r, column=c * 2, sticky="w", padx=2, pady=2)
            sb = ttk.Spinbox(grid, from_=lo, to=hi, increment=inc, textvariable=var, width=7, command=self._apply_actor_inspector)
            sb.grid(row=r, column=c * 2 + 1, sticky="ew", padx=2, pady=2)
            sb.bind("<Return>", lambda e: self._apply_actor_inspector())

        add_num(0, 0, "X:", self.var_x, -400, 400, 2)
        add_num(0, 1, "Y:", self.var_y, -300, 300, 2)
        add_num(1, 0, "ScaleX:", self.var_sx, 0.1, 4.0, 0.1)
        add_num(1, 1, "ScaleY:", self.var_sy, 0.1, 4.0, 0.1)
        add_num(2, 0, "Angle:", self.var_ang, -720, 720, 5)
        add_num(2, 1, "Frame:", self.var_spr_fr, 0, 255, 1)
        add_num(3, 0, "Z-Order:", self.var_z, -20, 20, 1)
        add_num(3, 1, "TintAmt:", self.var_tint_a, 0.0, 1.0, 0.05)

        chk_row = ttk.Frame(tab_act)
        chk_row.pack(fill=tk.X, pady=3)
        ttk.Checkbutton(chk_row, text="Visible", variable=self.var_vis, command=self._apply_actor_inspector).pack(side=tk.LEFT, padx=3)
        ttk.Checkbutton(chk_row, text="H-Flip", variable=self.var_flip, command=self._apply_actor_inspector).pack(side=tk.LEFT, padx=3)
        ttk.Button(chk_row, text="Tint Color", command=self._pick_tint_color).pack(side=tk.RIGHT)

        ease_row = ttk.Frame(tab_act)
        ease_row.pack(fill=tk.X, pady=3)
        ttk.Label(ease_row, text="Interpolation:").pack(side=tk.LEFT)
        cb_ease = ttk.Combobox(ease_row, textvariable=self.var_easing, values=EASINGS, state="readonly", width=10)
        cb_ease.pack(side=tk.LEFT, padx=4)
        cb_ease.bind("<<ComboboxSelected>>", lambda e: self._apply_actor_inspector())

        kf_row = ttk.Frame(tab_act)
        kf_row.pack(fill=tk.X, pady=4)
        ttk.Button(kf_row, text="Set Keyframe", command=self._apply_actor_inspector).pack(side=tk.LEFT, expand=True, fill=tk.X, padx=2)
        ttk.Button(kf_row, text="Del Keyframe", command=self._delete_actor_keyframe).pack(side=tk.LEFT, expand=True, fill=tk.X, padx=2)

        ttk.Label(tab_act, text="Frame Strip Picker (click to select frame):").pack(anchor="w", pady=(6, 2))
        strip_wrap = ttk.Frame(tab_act)
        strip_wrap.pack(fill=tk.BOTH, expand=True)
        self.strip_canvas = tk.Canvas(strip_wrap, bg="#15171e", height=200, highlightthickness=0)
        strip_sb = ttk.Scrollbar(strip_wrap, orient=tk.VERTICAL, command=self.strip_canvas.yview)
        self.strip_canvas.configure(yscrollcommand=strip_sb.set)
        strip_sb.pack(side=tk.RIGHT, fill=tk.Y)
        self.strip_canvas.pack(side=tk.LEFT, fill=tk.BOTH, expand=True)

        # BG / Flash / Banner Inspector
        tab_scene = ttk.Frame(r_nb, padding=6)
        r_nb.add(tab_scene, text="BG & Banner")

        self.var_bg_x = tk.DoubleVar(value=0)
        self.var_bg_y = tk.DoubleVar(value=0)
        self.var_sh_x = tk.DoubleVar(value=0)
        self.var_sh_y = tk.DoubleVar(value=0)
        self.var_flash = tk.DoubleVar(value=0.0)
        self.var_bg_ease = tk.StringVar(value="linear")

        bg_grid = ttk.Frame(tab_scene)
        bg_grid.pack(fill=tk.X, pady=4)
        for r_i, (lbl, var, lo, hi, inc) in enumerate([
            ("BG X:", self.var_bg_x, -2048, 2048, 4),
            ("BG Y:", self.var_bg_y, -2048, 2048, 4),
            ("Shake X:", self.var_sh_x, 0, 20, 1),
            ("Shake Y:", self.var_sh_y, 0, 20, 1),
            ("Flash (0..1):", self.var_flash, 0.0, 1.0, 0.05),
        ]):
            ttk.Label(bg_grid, text=lbl).grid(row=r_i, column=0, sticky="w", padx=2, pady=2)
            sb = ttk.Spinbox(bg_grid, from_=lo, to=hi, increment=inc, textvariable=var, width=9, command=self._apply_bg_inspector)
            sb.grid(row=r_i, column=1, sticky="ew", padx=4, pady=2)
            sb.bind("<Return>", lambda e: self._apply_bg_inspector())

        ttk.Label(bg_grid, text="BG Ease:").grid(row=5, column=0, sticky="w", padx=2, pady=2)
        cb_bge = ttk.Combobox(bg_grid, textvariable=self.var_bg_ease, values=EASINGS, state="readonly", width=9)
        cb_bge.grid(row=5, column=1, sticky="ew", padx=4, pady=2)
        cb_bge.bind("<<ComboboxSelected>>", lambda e: self._apply_bg_inspector())

        bg_btns = ttk.Frame(tab_scene)
        bg_btns.pack(fill=tk.X, pady=4)
        ttk.Button(bg_btns, text="Set BG Key", command=self._apply_bg_inspector).pack(side=tk.LEFT, expand=True, fill=tk.X, padx=2)
        ttk.Button(bg_btns, text="Del BG Key", command=self._delete_bg_keyframe).pack(side=tk.LEFT, expand=True, fill=tk.X, padx=2)

        ttk.Separator(tab_scene, orient=tk.HORIZONTAL).pack(fill=tk.X, pady=8)
        ttk.Label(tab_scene, text="Banner Text:").pack(anchor="w")
        self.var_banner_txt = tk.StringVar(value=self.proj.banners[0].text if self.proj.banners else "")
        self.var_banner_s = tk.IntVar(value=self.proj.banners[0].start_frame if self.proj.banners else 0)
        self.var_banner_e = tk.IntVar(value=self.proj.banners[0].end_frame if self.proj.banners else 28)
        self.var_banner_y = tk.IntVar(value=self.proj.banners[0].y if self.proj.banners else -58)

        ttk.Entry(tab_scene, textvariable=self.var_banner_txt).pack(fill=tk.X, pady=2)
        bf = ttk.Frame(tab_scene)
        bf.pack(fill=tk.X, pady=2)
        ttk.Label(bf, text="Start:").pack(side=tk.LEFT)
        ttk.Spinbox(bf, from_=0, to=900, textvariable=self.var_banner_s, width=5).pack(side=tk.LEFT, padx=2)
        ttk.Label(bf, text="End:").pack(side=tk.LEFT)
        ttk.Spinbox(bf, from_=0, to=900, textvariable=self.var_banner_e, width=5).pack(side=tk.LEFT, padx=2)
        ttk.Label(bf, text="Y:").pack(side=tk.LEFT)
        ttk.Spinbox(bf, from_=-75, to=75, textvariable=self.var_banner_y, width=5).pack(side=tk.LEFT, padx=2)
        ttk.Button(tab_scene, text="Update Banner", command=self._apply_banner).pack(fill=tk.X, pady=4)

        # ---- Bottom: Timeline ----
        tl_frame = ttk.Frame(self.tk, height=200)
        tl_frame.pack(fill=tk.X, padx=6, pady=(2, 6))
        tl_frame.pack_propagate(False)

        self.tl_canvas = tk.Canvas(tl_frame, bg="#15171e", highlightthickness=1, highlightbackground="#3a4154")
        tl_sb = ttk.Scrollbar(tl_frame, orient=tk.VERTICAL, command=self.tl_canvas.yview)
        self.tl_canvas.configure(yscrollcommand=tl_sb.set)
        tl_sb.pack(side=tk.RIGHT, fill=tk.Y)
        self.tl_canvas.pack(side=tk.LEFT, fill=tk.BOTH, expand=True)
        self.tl_canvas.bind("<Button-1>", self._on_timeline_click)
        self.tl_canvas.bind("<B1-Motion>", self._on_timeline_click)

    # ------------------------------------------------------------------------
    # Asset Lists & Helpers
    # ------------------------------------------------------------------------

    def _reload_assets(self) -> None:
        self.sprites, self.bgs = scan_graphics(self.project_root)
        self.sfx_list = scan_audio(self.project_root)
        self.sfx_by_id = {s.sfx_id: s for s in self.sfx_list}
        self._refresh_asset_lists()
        self._render_all()

    def _refresh_asset_lists(self) -> None:
        self.list_sprites.delete(0, tk.END)
        for name, sp in sorted(self.sprites.items()):
            self.list_sprites.insert(tk.END, f"{name}  ({sp.width}x{sp.height}, {len(sp.frames)}f)")

        self.list_bgs.delete(0, tk.END)
        for name, bg in sorted(self.bgs.items()):
            self.list_bgs.insert(tk.END, f"{name}  ({bg.kind}, {bg.width}x{bg.height})")

        self.list_sfx.delete(0, tk.END)
        for se in self.sfx_list:
            self.list_sfx.insert(tk.END, se.label())

        self.lbl_oam.configure(text=f"Sprites: {len(self.sprites)} | BGs: {len(self.bgs)} | SFX: {len(self.sfx_list)}")

    def _resolve_sprite_asset(self, asset_name: str) -> Optional[SpriteAsset]:
        if asset_name == "ATTACKER":
            return self.sprites.get(self.proj.preview_attacker)
        if asset_name == "VICTIM":
            return self.sprites.get(self.proj.preview_victim)
        return self.sprites.get(asset_name)

    def _preview_selected_sprite(self) -> None:
        sel = self.list_sprites.curselection()
        if not sel:
            return
        name = sorted(self.sprites)[sel[0]]
        sp = self.sprites[name]
        im = sp.frames[0].resize((sp.width * 2, sp.height * 2), Image.Resampling.NEAREST)
        ph = ImageTk.PhotoImage(im)
        self.lbl_spr_preview.configure(image=ph, text="")
        self.lbl_spr_preview.image = ph  # type: ignore[attr-defined]

    def _preview_selected_bg(self) -> None:
        sel = self.list_bgs.curselection()
        if not sel:
            return
        name = sorted(self.bgs)[sel[0]]
        bg = self.bgs[name]
        thumb = bg.image.copy()
        thumb.thumbnail((220, 90), Image.Resampling.NEAREST)
        ph = ImageTk.PhotoImage(thumb)
        self.lbl_bg_preview.configure(image=ph, text="")
        self.lbl_bg_preview.image = ph  # type: ignore[attr-defined]

    def _add_selected_sprite_actor(self) -> None:
        sel = self.list_sprites.curselection()
        if not sel:
            return
        name = sorted(self.sprites)[sel[0]]
        self._add_actor(name, name, "extra")

    def _add_actor(self, label: str, asset: str, role: str) -> None:
        z = -2 - len(self.proj.actors)
        act = ActorTrack(
            name=f"{label}_{len(self.proj.actors) + 1}" if role == "extra" else label,
            asset=asset,
            role=role,
            keyframes=[ActorKeyframe(frame=self.cur_frame, x=0, y=16, scale_x=1.5, scale_y=1.5, z_order=z)],
        )
        self.proj.actors.append(act)
        self.selected_actor_idx = len(self.proj.actors) - 1
        self._refresh_actor_combo()
        self._load_inspector_for_frame()
        self._render_all()

    def _delete_selected_actor(self) -> None:
        if 0 <= self.selected_actor_idx < len(self.proj.actors):
            self.proj.actors.pop(self.selected_actor_idx)
            self.selected_actor_idx = min(self.selected_actor_idx, len(self.proj.actors) - 1)
            self._refresh_actor_combo()
            self._load_inspector_for_frame()
            self._render_all()

    def _refresh_actor_combo(self) -> None:
        vals = [f"{i}: {a.name} ({a.asset})" for i, a in enumerate(self.proj.actors)]
        self.cb_actor.configure(values=vals)
        if 0 <= self.selected_actor_idx < len(vals):
            self.var_actor_sel.set(vals[self.selected_actor_idx])
        else:
            self.var_actor_sel.set("")

    def _on_actor_combo(self, _e=None) -> None:
        idx = self.cb_actor.current()
        if idx >= 0:
            self.selected_actor_idx = idx
            self._load_inspector_for_frame()
            self._render_all()

    def _set_bg_at_frame(self) -> None:
        sel = self.list_bgs.curselection()
        if not sel:
            return
        bg_name = sorted(self.bgs)[sel[0]]
        cur = eval_bg_at(self.proj, self.cur_frame)
        cur.bg_asset = bg_name
        self._upsert_bg_keyframe(cur)
        self._render_all()

    def _play_selected_sfx(self) -> None:
        sel = self.list_sfx.curselection()
        if not sel:
            return
        self.audio.play(self.sfx_list[sel[0]].wav_path)

    def _add_sfx_cue_here(self) -> None:
        sel = self.list_sfx.curselection()
        if not sel:
            return
        se = self.sfx_list[sel[0]]
        self.proj.sfx_cues.append(SfxCue(self.cur_frame, se.sfx_id))
        self.audio.play(se.wav_path)
        self._render_timeline()

    def _remove_sfx_at_frame(self) -> None:
        self.proj.sfx_cues = [c for c in self.proj.sfx_cues if c.frame != self.cur_frame]
        self._render_timeline()

    # ------------------------------------------------------------------------
    # Inspector Sync
    # ------------------------------------------------------------------------

    def _on_scene_meta_change(self) -> None:
        self.proj.anim_id = self.var_anim_id.get().strip() or "custom_fs"
        self.proj.total_frames = max(10, int(self.var_total_frames.get()))
        self.proj.preview_attacker = self.var_prev_atk.get()
        self.proj.preview_victim = self.var_prev_vic.get()
        if self.cur_frame > self.proj.total_frames:
            self.cur_frame = self.proj.total_frames
        self._load_inspector_for_frame()
        self._render_all()

    def _load_inspector_for_frame(self) -> None:
        bk = eval_bg_at(self.proj, self.cur_frame)
        self.var_bg_x.set(round(bk.x, 1))
        self.var_bg_y.set(round(bk.y, 1))
        self.var_sh_x.set(round(bk.shake_x, 1))
        self.var_sh_y.set(round(bk.shake_y, 1))
        self.var_flash.set(round(bk.flash, 2))
        self.var_bg_ease.set(bk.easing)

        if 0 <= self.selected_actor_idx < len(self.proj.actors):
            act = self.proj.actors[self.selected_actor_idx]
            st = eval_actor_at(act, self.cur_frame)
            self.var_x.set(round(st.x, 1))
            self.var_y.set(round(st.y, 1))
            self.var_sx.set(round(st.scale_x, 2))
            self.var_sy.set(round(st.scale_y, 2))
            self.var_ang.set(round(st.angle, 1))
            self.var_spr_fr.set(st.spr_frame)
            self.var_z.set(st.z_order)
            self.var_flip.set(st.h_flip)
            self.var_vis.set(st.visible)
            self.var_tint_col.set(st.tint_color)
            self.var_tint_a.set(round(st.tint_alpha, 2))
            self.var_easing.set(st.easing)
            self._rebuild_frame_strip(act, st.spr_frame)
        else:
            self.strip_canvas.delete("all")

    def _rebuild_frame_strip(self, act: ActorTrack, active_frame: int) -> None:
        self.strip_canvas.delete("all")
        self._strip_refs.clear()
        sp = self._resolve_sprite_asset(act.asset)
        if not sp:
            return
        cols = 5
        cell = 56
        for i, fr in enumerate(sp.frames):
            r, c = divmod(i, cols)
            x0, y0 = c * cell + 4, r * cell + 4
            bg_col = "#3d5898" if i == active_frame else "#222633"
            self.strip_canvas.create_rectangle(x0, y0, x0 + 50, y0 + 50, fill=bg_col, outline="#556", tags=f"fr_{i}")
            thumb = fr.copy()
            thumb.thumbnail((42, 42), Image.Resampling.NEAREST)
            ph = ImageTk.PhotoImage(thumb)
            self._strip_refs.append(ph)
            self.strip_canvas.create_image(x0 + 25, y0 + 22, image=ph, tags=f"fr_{i}")
            self.strip_canvas.create_text(x0 + 25, y0 + 44, text=str(i), fill="#cfd6e6", font=("TkDefaultFont", 8), tags=f"fr_{i}")
            self.strip_canvas.tag_bind(f"fr_{i}", "<Button-1>", lambda _e, idx=i: self._pick_sprite_frame(idx))
        rows = (len(sp.frames) + cols - 1) // cols
        self.strip_canvas.configure(scrollregion=(0, 0, cols * cell + 8, rows * cell + 8))

    def _pick_sprite_frame(self, idx: int) -> None:
        self.var_spr_fr.set(idx)
        self._apply_actor_inspector()

    def _pick_tint_color(self) -> None:
        col = colorchooser.askcolor(color=self.var_tint_col.get(), title="Choose Tint Fade Color")
        if col and col[1]:
            self.var_tint_col.set(col[1])
            if self.var_tint_a.get() <= 0.0:
                self.var_tint_a.set(0.45)
            self._apply_actor_inspector()

    def _apply_actor_inspector(self) -> None:
        if not (0 <= self.selected_actor_idx < len(self.proj.actors)):
            return
        act = self.proj.actors[self.selected_actor_idx]
        kf = ActorKeyframe(
            frame=self.cur_frame,
            x=float(self.var_x.get()),
            y=float(self.var_y.get()),
            scale_x=max(0.05, float(self.var_sx.get())),
            scale_y=max(0.05, float(self.var_sy.get())),
            angle=float(self.var_ang.get()),
            spr_frame=max(0, int(self.var_spr_fr.get())),
            h_flip=bool(self.var_flip.get()),
            visible=bool(self.var_vis.get()),
            z_order=int(self.var_z.get()),
            tint_color=self.var_tint_col.get(),
            tint_alpha=min(1.0, max(0.0, float(self.var_tint_a.get()))),
            easing=self.var_easing.get(),
        )
        act.keyframes = [k for k in act.keyframes if k.frame != self.cur_frame]
        act.keyframes.append(kf)
        act.keyframes.sort(key=lambda k: k.frame)
        self._rebuild_frame_strip(act, kf.spr_frame)
        self._render_all()

    def _delete_actor_keyframe(self) -> None:
        if not (0 <= self.selected_actor_idx < len(self.proj.actors)):
            return
        act = self.proj.actors[self.selected_actor_idx]
        if len(act.keyframes) <= 1:
            return
        act.keyframes = [k for k in act.keyframes if k.frame != self.cur_frame]
        self._load_inspector_for_frame()
        self._render_all()

    def _upsert_bg_keyframe(self, kf: BgKeyframe) -> None:
        self.proj.bg_keyframes = [k for k in self.proj.bg_keyframes if k.frame != kf.frame]
        self.proj.bg_keyframes.append(kf)
        self.proj.bg_keyframes.sort(key=lambda k: k.frame)

    def _apply_bg_inspector(self) -> None:
        cur = eval_bg_at(self.proj, self.cur_frame)
        kf = BgKeyframe(
            frame=self.cur_frame,
            bg_asset=cur.bg_asset,
            x=float(self.var_bg_x.get()),
            y=float(self.var_bg_y.get()),
            shake_x=max(0.0, float(self.var_sh_x.get())),
            shake_y=max(0.0, float(self.var_sh_y.get())),
            flash=min(1.0, max(0.0, float(self.var_flash.get()))),
            easing=self.var_bg_ease.get(),
        )
        self._upsert_bg_keyframe(kf)
        self._render_all()

    def _delete_bg_keyframe(self) -> None:
        if len(self.proj.bg_keyframes) <= 1:
            return
        self.proj.bg_keyframes = [k for k in self.proj.bg_keyframes if k.frame != self.cur_frame]
        self._load_inspector_for_frame()
        self._render_all()

    def _apply_banner(self) -> None:
        txt = self.var_banner_txt.get().strip()
        if not txt:
            self.proj.banners = []
        else:
            self.proj.banners = [BannerCue(txt, 0, int(self.var_banner_y.get()), int(self.var_banner_s.get()), int(self.var_banner_e.get()))]
        self._render_all()

    # ------------------------------------------------------------------------
    # Playback & Timeline
    # ------------------------------------------------------------------------

    def _toggle_play(self) -> None:
        self.playing = not self.playing
        self.btn_play.configure(text="Pause" if self.playing else "Play")
        if self.playing:
            self._tick_play()

    def _tick_play(self) -> None:
        if not self.playing:
            return
        nxt = self.cur_frame + 1
        if nxt > self.proj.total_frames:
            if self.loop_play.get():
                nxt = 0
            else:
                self.playing = False
                self.btn_play.configure(text="Play")
                return
        self._goto_frame(nxt, play_sfx=True)
        self.tk.after(16, self._tick_play)

    def _step_frame(self, delta: int) -> None:
        nxt = max(0, min(self.proj.total_frames, self.cur_frame + delta))
        self._goto_frame(nxt)

    def _goto_frame(self, f: int, play_sfx: bool = False) -> None:
        self.cur_frame = max(0, min(self.proj.total_frames, f))
        if play_sfx:
            for cue in self.proj.sfx_cues:
                if cue.frame == self.cur_frame:
                    se = self.sfx_by_id.get(cue.sfx_id)
                    if se:
                        self.audio.play(se.wav_path)
        self._load_inspector_for_frame()
        self._render_all()

    # ------------------------------------------------------------------------
    # Rendering (GBA 240x160 Canvas + Timeline)
    # ------------------------------------------------------------------------

    def _render_all(self) -> None:
        self.lbl_time.configure(text=f"t = {self.cur_frame:03d} / {self.proj.total_frames} ({self.cur_frame / 60:.2f}s)")
        self._render_canvas()
        self._render_timeline()

    def _render_canvas(self) -> None:
        self.canvas.delete("all")
        self._tk_refs.clear()

        bk = eval_bg_at(self.proj, self.cur_frame)
        sx = (bk.shake_x if self.cur_frame % 2 == 0 else -bk.shake_x) if bk.shake_x > 0 else 0.0
        sy = (bk.shake_y if self.cur_frame % 4 < 2 else -bk.shake_y) if bk.shake_y > 0 else 0.0

        # Render BG (tiled horizontally so scrolling BG previews smoothly like GBA)
        bg_asset = self.bgs.get(bk.bg_asset)
        if bg_asset:
            bw, bh = bg_asset.image.size
            base_x = (GBA_W / 2 + bk.x + sx) % bw
            for rep in (-1, 0, 1):
                px = (base_x + rep * bw - bw / 2) * ZOOM
                py = (GBA_H / 2 + bk.y + sy - bh / 2) * ZOOM
                im = bg_asset.image.resize((bw * ZOOM, bh * ZOOM), Image.Resampling.NEAREST)
                ph = ImageTk.PhotoImage(im)
                self._tk_refs.append(ph)
                self.canvas.create_image(px, py, anchor="nw", image=ph)

        # Render Sprite Actors sorted by z_order descending (lowest z_order on top, matching Butano)
        evaluated: list[tuple[int, ActorTrack, ActorKeyframe]] = []
        for idx, act in enumerate(self.proj.actors):
            st = eval_actor_at(act, self.cur_frame)
            if st.visible:
                evaluated.append((idx, act, st))
        evaluated.sort(key=lambda item: (-item[2].z_order, item[0]))

        for idx, act, st in evaluated:
            sp = self._resolve_sprite_asset(act.asset)
            if not sp:
                continue
            fr_idx = max(0, min(len(sp.frames) - 1, st.spr_frame))
            im = sp.frames[fr_idx].copy()

            if st.h_flip:
                im = im.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
            if st.tint_alpha > 0.01:
                tr, tg, tb = hex_to_rgb(st.tint_color)
                a = min(1.0, max(0.0, st.tint_alpha))
                px = bytearray(im.tobytes())
                for k in range(0, len(px), 4):
                    if px[k + 3] > 0:
                        px[k] = int(px[k] * (1.0 - a) + tr * a)
                        px[k + 1] = int(px[k + 1] * (1.0 - a) + tg * a)
                        px[k + 2] = int(px[k + 2] * (1.0 - a) + tb * a)
                im = Image.frombytes("RGBA", im.size, bytes(px))

            sw = max(1, round(im.width * st.scale_x * ZOOM))
            sh = max(1, round(im.height * st.scale_y * ZOOM))
            im = im.resize((sw, sh), Image.Resampling.NEAREST)
            if abs(st.angle) > 0.5:
                im = im.rotate(st.angle, resample=Image.Resampling.NEAREST, expand=True)

            ph = ImageTk.PhotoImage(im)
            self._tk_refs.append(ph)
            cx = (GBA_W / 2 + st.x + sx) * ZOOM
            cy = (GBA_H / 2 + st.y + sy) * ZOOM
            self.canvas.create_image(cx, cy, anchor="center", image=ph)

            if idx == self.selected_actor_idx:
                self.canvas.create_rectangle(
                    cx - im.width / 2, cy - im.height / 2,
                    cx + im.width / 2, cy + im.height / 2,
                    outline="#5cd1ff", dash=(4, 3), width=2,
                )

        # Banner preview
        for b in self.proj.banners:
            if b.start_frame <= self.cur_frame < b.end_frame:
                bx = (GBA_W / 2 + b.x) * ZOOM
                by = (GBA_H / 2 + b.y) * ZOOM
                self.canvas.create_text(bx + 2, by + 2, text=b.text, fill="#000000", font=("TkFixedFont", 18, "bold"))
                self.canvas.create_text(bx, by, text=b.text, fill="#ffffff", font=("TkFixedFont", 18, "bold"))

        # White flash overlay
        if bk.flash > 0.02:
            alpha = min(255, int(bk.flash * 255))
            ov = Image.new("RGBA", (CANVAS_W, CANVAS_H), (255, 255, 255, alpha))
            ph = ImageTk.PhotoImage(ov)
            self._tk_refs.append(ph)
            self.canvas.create_image(0, 0, anchor="nw", image=ph)

        # Center crosshair guide (subtle)
        self.canvas.create_line(CANVAS_W / 2, 0, CANVAS_W / 2, CANVAS_H, fill="#334", dash=(2, 6))
        self.canvas.create_line(0, CANVAS_H / 2, CANVAS_W, CANVAS_H / 2, fill="#334", dash=(2, 6))

    def _render_timeline(self) -> None:
        self.tl_canvas.delete("all")
        w = max(800, self.tl_canvas.winfo_width() or 1100)
        label_w = 135
        track_w = max(200, w - label_w - 20)
        total = max(1, self.proj.total_frames)

        def fx(frame: int) -> float:
            return label_w + (frame / total) * track_w

        # Ruler
        self.tl_canvas.create_rectangle(0, 0, w, 22, fill="#1f232e", outline="")
        step = 10 if total <= 200 else 20
        for f in range(0, total + 1, step):
            x = fx(f)
            self.tl_canvas.create_line(x, 12, x, 22, fill="#6c768f")
            self.tl_canvas.create_text(x, 6, text=str(f), fill="#9aa5be", font=("TkDefaultFont", 8))

        rows: list[tuple[str, str, list[int], Optional[int]]] = []
        rows.append(("BG / Flash", "#59b378", [k.frame for k in self.proj.bg_keyframes], None))
        rows.append(("SFX Cues", "#f0a848", [c.frame for c in self.proj.sfx_cues], None))
        for i, act in enumerate(self.proj.actors):
            rows.append((act.name[:16], "#5cd1ff" if i == self.selected_actor_idx else "#7e8ba8", [k.frame for k in act.keyframes], i))

        row_h = 24
        for r_idx, (title, col, kframes, a_idx) in enumerate(rows):
            y0 = 24 + r_idx * row_h
            bg = "#202532" if a_idx == self.selected_actor_idx and a_idx is not None else ("#191c25" if r_idx % 2 == 0 else "#1c202a")
            self.tl_canvas.create_rectangle(0, y0, w, y0 + row_h, fill=bg, outline="#282d3b")
            self.tl_canvas.create_text(8, y0 + row_h / 2, text=title, anchor="w", fill="#dfe4f0", font=("TkDefaultFont", 9))
            for kf_f in kframes:
                x = fx(kf_f)
                ym = y0 + row_h / 2
                self.tl_canvas.create_polygon(x, ym - 6, x + 6, ym, x, ym + 6, x - 6, ym, fill=col, outline="#0e1015")

        # Banner spans
        for b in self.proj.banners:
            bx0, bx1 = fx(b.start_frame), fx(b.end_frame)
            self.tl_canvas.create_rectangle(bx0, 18, bx1, 22, fill="#d46bf2", outline="")

        # Playhead
        px = fx(self.cur_frame)
        self.tl_canvas.create_line(px, 0, px, 24 + len(rows) * row_h, fill="#ff5566", width=2)
        self.tl_canvas.configure(scrollregion=(0, 0, w, 30 + len(rows) * row_h))

    # ------------------------------------------------------------------------
    # Mouse Interactions on Canvas & Timeline
    # ------------------------------------------------------------------------

    def _on_canvas_down(self, event: tk.Event) -> None:
        gx = event.x / ZOOM - GBA_W / 2
        gy = event.y / ZOOM - GBA_H / 2
        # Pick topmost visible actor under cursor
        best_idx = -1
        best_z = 999999
        for i, act in enumerate(self.proj.actors):
            st = eval_actor_at(act, self.cur_frame)
            if not st.visible:
                continue
            sp = self._resolve_sprite_asset(act.asset)
            hw = (sp.width * st.scale_x / 2) if sp else 16
            hh = (sp.height * st.scale_y / 2) if sp else 16
            if abs(gx - st.x) <= hw and abs(gy - st.y) <= hh and st.z_order <= best_z:
                best_z = st.z_order
                best_idx = i

        if best_idx >= 0:
            self.selected_actor_idx = best_idx
            self._refresh_actor_combo()
            st = eval_actor_at(self.proj.actors[best_idx], self.cur_frame)
            self._drag_state = (best_idx, gx, gy, st.x, st.y)
            self._load_inspector_for_frame()
            self._render_all()

    def _on_canvas_drag(self, event: tk.Event) -> None:
        if not self._drag_state:
            return
        idx, sx, sy, ax0, ay0 = self._drag_state
        gx = event.x / ZOOM - GBA_W / 2
        gy = event.y / ZOOM - GBA_H / 2
        self.var_x.set(round(ax0 + (gx - sx)))
        self.var_y.set(round(ay0 + (gy - sy)))
        self._apply_actor_inspector()

    def _on_canvas_up(self, _event: tk.Event) -> None:
        self._drag_state = None

    def _on_timeline_click(self, event: tk.Event) -> None:
        w = max(800, self.tl_canvas.winfo_width() or 1100)
        label_w = 135
        track_w = max(200, w - label_w - 20)
        if event.x >= label_w:
            f = round(((event.x - label_w) / track_w) * self.proj.total_frames)
            self._goto_frame(f)
        # Select actor if clicking an actor row
        row_idx = int((self.tl_canvas.canvasy(event.y) - 24) // 24) - 2
        if 0 <= row_idx < len(self.proj.actors):
            self.selected_actor_idx = row_idx
            self._refresh_actor_combo()
            self._load_inspector_for_frame()
            self._render_all()

    # ------------------------------------------------------------------------
    # File I/O
    # ------------------------------------------------------------------------

    def _new_project(self) -> None:
        self.proj = self._default_project()
        self.var_anim_id.set(self.proj.anim_id)
        self.var_total_frames.set(self.proj.total_frames)
        self.selected_actor_idx = 0
        self._refresh_actor_combo()
        self._goto_frame(0)

    def _save_json(self) -> None:
        self._on_scene_meta_change()
        path = filedialog.asksaveasfilename(
            defaultextension=".fsanim.json",
            filetypes=[("Final Smash Animation", "*.fsanim.json"), ("JSON", "*.json")],
            initialfile=f"{self.proj.anim_id}.fsanim.json",
        )
        if not path:
            return
        Path(path).write_text(json.dumps(asdict(self.proj), indent=2), encoding="utf-8")
        messagebox.showinfo("Saved", f"Project saved to:\n{path}")

    def _load_json(self) -> None:
        path = filedialog.askopenfilename(filetypes=[("Final Smash Animation", "*.fsanim.json *.json")])
        if not path:
            return
        data = json.loads(Path(path).read_text(encoding="utf-8"))
        self.proj = FsProject(
            anim_id=data.get("anim_id", "custom_fs"),
            total_frames=int(data.get("total_frames", 140)),
            preview_attacker=data.get("preview_attacker", ""),
            preview_victim=data.get("preview_victim", ""),
            bg_keyframes=[BgKeyframe(**k) for k in data.get("bg_keyframes", [])],
            actors=[
                ActorTrack(a["name"], a["asset"], a.get("role", "extra"), [ActorKeyframe(**k) for k in a.get("keyframes", [])])
                for a in data.get("actors", [])
            ],
            sfx_cues=[SfxCue(**c) for c in data.get("sfx_cues", [])],
            banners=[BannerCue(**b) for b in data.get("banners", [])],
        )
        self.var_anim_id.set(self.proj.anim_id)
        self.var_total_frames.set(self.proj.total_frames)
        self.var_prev_atk.set(self.proj.preview_attacker)
        self.var_prev_vic.set(self.proj.preview_victim)
        self.selected_actor_idx = 0 if self.proj.actors else -1
        self._refresh_actor_combo()
        self._goto_frame(0)

    def _export_cpp_dialog(self) -> None:
        self._on_scene_meta_change()
        ident = re.sub(r"[^A-Za-z0-9_]", "_", self.proj.anim_id.strip() or "custom_fs").lower()
        default_dir = self.project_root / "include" if (self.project_root / "include").is_dir() else self.project_root
        path = filedialog.asksaveasfilename(
            initialdir=str(default_dir),
            initialfile=f"battle_fs_{ident}.h",
            defaultextension=".h",
            filetypes=[("C++ Header", "*.h")],
        )
        if not path:
            return
        code = export_cpp(self.proj, self.sfx_list)
        Path(path).write_text(code, encoding="utf-8")
        messagebox.showinfo(
            "Exported C++",
            f"Exported to:\n{path}\n\n"
            f"To hook it up:\n"
            f"1. #include \"{Path(path).name}\" inside Battle in battle.h\n"
            f"2. Add FS_{ident.upper()} cases in battle_fs_core.h & battle.h::final_smash_def()",
        )

    def run(self) -> None:
        self.tk.mainloop()


def detect_root(arg_root: Optional[str]) -> Path:
    if arg_root:
        return Path(arg_root).resolve()
    cwd = Path.cwd().resolve()
    for p in (cwd, cwd.parent):
        if (p / "graphics").is_dir():
            return p
    return cwd


def main() -> int:
    parser = argparse.ArgumentParser(description="FluidiaGBA Final Smash Animator")
    parser.add_argument("--root", help="FluidiaGBA project root containing graphics/ and include/")
    args = parser.parse_args()
    app = FinalSmashAnimatorApp(detect_root(args.root))
    app.run()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
