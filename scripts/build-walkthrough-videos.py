#!/usr/bin/env python3
"""Build narrated 1080p walkthrough videos for the TOYS private beta.

Generates:
  - web/beta/videos/install-macos.mp4
  - web/beta/videos/install-windows.mp4
  - web/beta/videos/install-linux.mp4

Styling follows the TOYS hardware palette (web/styles/tokens.css):
gunmetal chassis (#121315), brushed panel (#212327), oiled walnut accents
(#432b1c / #5c3d29), warm epoxy ivory ink (#ece6d8), aged brass/amber
(#d48c38), and terracotta/vermilion (#d95d39). Zero purple or neon glows.

Narration uses edge-tts (en-GB-RyanNeural by default), falling back to
espeak-ng -v en-gb only if edge-tts is unavailable or fails offline.

Run with a venv containing pillow and edge-tts, e.g.:
  /tmp/video-venv/bin/python scripts/build-walkthrough-videos.py
"""

from __future__ import annotations

import argparse
import asyncio
import hashlib
import math
import os
import shutil
import subprocess
import sys
import tempfile
from dataclasses import dataclass, field
from pathlib import Path
from typing import Callable

from PIL import Image, ImageDraw, ImageFont

# ---------------------------------------------------------------------------
# Constants & TOYS Hardware Palette (from web/styles/tokens.css)
# ---------------------------------------------------------------------------

WIDTH, HEIGHT = 1920, 1080
FPS = 25
SAMPLE_RATE = 44100
DEFAULT_VOICE = "en-GB-RyanNeural"
DEFAULT_RATE = "+10%"
VERSION = "1.0.0-beta"
EXAMPLE_BUILD = "12"
EXAMPLE_SHA = "d1bcf92"
BUILD_LINE_EXAMPLE = f"v{VERSION}  build {EXAMPLE_BUILD} ({EXAMPLE_SHA})"

REPO_ROOT = Path(__file__).resolve().parent.parent
OUT_DIR = REPO_ROOT / "web" / "beta" / "videos"
CACHE_DIR = Path("/tmp/toys-video-build/tts")

# Colors (RGB / RGBA)
BG_CHASSIS = (18, 19, 21)          # #121315
BG_DEEP = (9, 10, 12)              # #090a0c
BG_PANEL = (33, 35, 39)            # #212327
BG_PANEL_ELEV = (42, 45, 50)       # #2a2d32
BG_RECESS = (12, 13, 15)           # #0c0d0f
BG_CRT = (11, 13, 14)              # #0b0d0e
WALNUT_LIGHT = (92, 61, 41)        # #5c3d29
WALNUT_MID = (67, 43, 28)          # #432b1c
WALNUT_DARK = (40, 24, 14)         # #28180e

INK_PRIMARY = (236, 230, 216)      # #ece6d8
INK_SECONDARY = (184, 177, 163)    # #b8b1a3
INK_MUTED = (138, 131, 118)        # #8a8376
INK_DARK = (25, 27, 30)            # #191b1e

ACCENT = (217, 93, 57)             # #d95d39 (terracotta)
ACCENT_WARM = (212, 140, 56)       # #d48c38 (brass/amber)
ACCENT_BRASS = (201, 155, 59)      # #c99b3b
ACCENT_TEAL = (62, 155, 143)       # #3e9b8f
LED_OK = (104, 178, 94)            # #68b25e
LED_AMBER = (229, 169, 59)         # #e5a93b
LED_HOT = (217, 66, 54)            # #d94236

# Harmonised neutral OS window tones (zero purple / neon)
MAC_WIN_BG = (242, 239, 232)
MAC_SIDEBAR = (227, 223, 214)
MAC_CARD = (250, 248, 244)
MAC_BORDER = (196, 190, 178)
MAC_TEXT = (30, 32, 36)
MAC_TEXT_MUTED = (98, 94, 86)
MAC_SEL = (212, 140, 56)

WIN_BLUE = (13, 74, 128)           # Muted classic SmartScreen blue
WIN_BLUE_DARK = (9, 54, 94)
WIN_LIGHT_BG = (241, 239, 234)
WIN_LIGHT_BAR = (224, 220, 212)
WIN_TEXT = (28, 30, 34)
WIN_MUTED = (96, 92, 84)


# ---------------------------------------------------------------------------
# Font Loading
# ---------------------------------------------------------------------------

def _pick_font(candidates: list[str]) -> str:
    for path in candidates:
        if os.path.exists(path):
            return path
    raise FileNotFoundError(f"No font found among: {candidates}")


FONT_SANS_PATH = _pick_font([
    "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
    "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
])
FONT_SANS_BOLD_PATH = _pick_font([
    "/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf",
    "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
])
FONT_SANS_ITALIC_PATH = _pick_font([
    "/usr/share/fonts/truetype/liberation/LiberationSans-Italic.ttf",
    "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
])
FONT_MONO_PATH = _pick_font([
    "/usr/share/fonts/truetype/liberation/LiberationMono-Regular.ttf",
    "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf",
])
FONT_MONO_BOLD_PATH = _pick_font([
    "/usr/share/fonts/truetype/liberation/LiberationMono-Bold.ttf",
    "/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf",
])

_FONT_CACHE: dict[tuple[str, int], ImageFont.FreeTypeFont] = {}


def font(kind: str, size: int) -> ImageFont.FreeTypeFont:
    key = (kind, size)
    if key not in _FONT_CACHE:
        path = {
            "sans": FONT_SANS_PATH,
            "bold": FONT_SANS_BOLD_PATH,
            "italic": FONT_SANS_ITALIC_PATH,
            "mono": FONT_MONO_PATH,
            "mono_bold": FONT_MONO_BOLD_PATH,
        }[kind]
        _FONT_CACHE[key] = ImageFont.truetype(path, size)
    return _FONT_CACHE[key]


# ---------------------------------------------------------------------------
# Easing & Text Helpers
# ---------------------------------------------------------------------------

def ease_out_cubic(t: float) -> float:
    t = max(0.0, min(1.0, t))
    return 1.0 - (1.0 - t) ** 3


def ease_in_out(t: float) -> float:
    t = max(0.0, min(1.0, t))
    if t < 0.5:
        return 4.0 * t * t * t
    return 1.0 - ((-2.0 * t + 2.0) ** 3) / 2.0


def lerp(a: float, b: float, t: float) -> float:
    return a + (b - a) * t


def text_size(draw: ImageDraw.ImageDraw, txt: str, fnt: ImageFont.FreeTypeFont) -> tuple[int, int]:
    bbox = draw.textbbox((0, 0), txt, font=fnt)
    return bbox[2] - bbox[0], bbox[3] - bbox[1]


def draw_tracked_text(
    draw: ImageDraw.ImageDraw,
    xy: tuple[float, float],
    txt: str,
    fnt: ImageFont.FreeTypeFont,
    fill: tuple[int, ...],
    tracking: float = 2.0,
) -> float:
    x, y = xy
    for ch in txt:
        draw.text((x, y), ch, font=fnt, fill=fill)
        w = draw.textlength(ch, font=fnt)
        x += w + tracking
    return x


def tracked_width(draw: ImageDraw.ImageDraw, txt: str, fnt: ImageFont.FreeTypeFont, tracking: float = 2.0) -> float:
    if not txt:
        return 0.0
    return sum(draw.textlength(ch, font=fnt) for ch in txt) + tracking * (len(txt) - 1)


def draw_centered_text(
    draw: ImageDraw.ImageDraw,
    box: tuple[float, float, float, float],
    txt: str,
    fnt: ImageFont.FreeTypeFont,
    fill: tuple[int, ...],
) -> None:
    x0, y0, x1, y1 = box
    bbox = draw.textbbox((0, 0), txt, font=fnt)
    tw = bbox[2] - bbox[0]
    th = bbox[3] - bbox[1]
    tx = x0 + (x1 - x0 - tw) / 2 - bbox[0]
    ty = y0 + (y1 - y0 - th) / 2 - bbox[1]
    draw.text((tx, ty), txt, font=fnt, fill=fill)


def wrap_text(draw: ImageDraw.ImageDraw, txt: str, fnt: ImageFont.FreeTypeFont, max_w: int) -> list[str]:
    words = txt.split()
    lines: list[str] = []
    cur = ""
    for w in words:
        cand = f"{cur} {w}".strip()
        if draw.textlength(cand, font=fnt) <= max_w:
            cur = cand
        else:
            if cur:
                lines.append(cur)
            cur = w
    if cur:
        lines.append(cur)
    return lines


_SHADOW_CACHE: dict[tuple[int, int, int, int, int, int], Image.Image] = {}


def draw_shadow_round_rect(
    base: Image.Image,
    box: tuple[int, int, int, int],
    radius: int,
    fill: tuple[int, ...],
    outline: tuple[int, ...] | None = None,
    outline_width: int = 1,
    shadow_offset: tuple[int, int] = (0, 14),
    shadow_alpha: int = 115,
) -> None:
    sx, sy = shadow_offset
    pad_max = 18
    bx0, by0, bx1, by1 = box
    w, h = bx1 - bx0, by1 - by0
    key = (w, h, radius, sx, sy, shadow_alpha)
    patch = _SHADOW_CACHE.get(key)
    if patch is None:
        pw = w + abs(sx) + pad_max * 2 + 2
        ph = h + abs(sy) + pad_max * 2 + 2
        ox = pad_max + max(0, -sx)
        oy = pad_max + max(0, -sy)
        patch = Image.new("RGBA", (pw, ph), (0, 0, 0, 0))
        od = ImageDraw.Draw(patch)
        for i, alpha in ((3, shadow_alpha // 4), (2, shadow_alpha // 3), (1, shadow_alpha // 2)):
            pad = i * 6
            od.rounded_rectangle(
                (ox + sx - pad, oy + sy - pad // 2, ox + w + sx + pad, oy + h + sy + pad),
                radius=radius + pad // 2,
                fill=(0, 0, 0, alpha),
            )
        _SHADOW_CACHE[key] = patch

    px = bx0 - pad_max - max(0, -sx)
    py = by0 - pad_max - max(0, -sy)
    sx0 = max(0, -px)
    sy0 = max(0, -py)
    dx = max(0, px)
    dy = max(0, py)
    cw = min(patch.width - sx0, base.width - dx)
    ch = min(patch.height - sy0, base.height - dy)
    if cw > 0 and ch > 0:
        crop = patch if (sx0 == 0 and sy0 == 0 and cw == patch.width and ch == patch.height) else patch.crop((sx0, sy0, sx0 + cw, sy0 + ch))
        base.alpha_composite(crop, dest=(dx, dy))

    d = ImageDraw.Draw(base)
    d.rounded_rectangle(box, radius=radius, fill=fill, outline=outline, width=outline_width)


# ---------------------------------------------------------------------------
# Vector Icons (avoids missing Unicode glyphs)
# ---------------------------------------------------------------------------

def draw_check(draw: ImageDraw.ImageDraw, cx: float, cy: float, size: float, color: tuple[int, ...], width: int = 3) -> None:
    p1 = (cx - size * 0.45, cy + size * 0.02)
    p2 = (cx - size * 0.12, cy + size * 0.36)
    p3 = (cx + size * 0.48, cy - size * 0.36)
    draw.line([p1, p2, p3], fill=color, width=width, joint="curve")


def draw_checkbox(
    draw: ImageDraw.ImageDraw,
    x: int,
    y: int,
    size: int = 24,
    checked: bool = True,
    accent: tuple[int, ...] = ACCENT_WARM,
    border: tuple[int, ...] = MAC_BORDER,
) -> None:
    fill = accent if checked else MAC_CARD
    draw.rounded_rectangle((x, y, x + size, y + size), radius=5, fill=fill, outline=accent if checked else border, width=2)
    if checked:
        draw_check(draw, x + size / 2, y + size / 2, size * 0.68, INK_DARK, width=3)


def draw_folder_icon(draw: ImageDraw.ImageDraw, x: int, y: int, w: int, h: int, body: tuple[int, ...] = ACCENT_WARM, tab: tuple[int, ...] = (176, 112, 42)) -> None:
    tab_h = max(6, int(h * 0.22))
    draw.rounded_rectangle((x, y, x + int(w * 0.44), y + tab_h + 6), radius=4, fill=tab)
    draw.rounded_rectangle((x, y + tab_h, x + w, y + h), radius=6, fill=body)
    draw.rectangle((x + 3, y + tab_h + 4, x + w - 3, y + tab_h + 6), fill=(255, 240, 210, 90))


def draw_zip_icon(draw: ImageDraw.ImageDraw, x: int, y: int, w: int, h: int) -> None:
    draw.rounded_rectangle((x, y, x + w, y + h), radius=8, fill=(52, 56, 62), outline=ACCENT_WARM, width=2)
    strip_x = x + w // 2 - 4
    for sy in range(y + 8, y + h - 18, 8):
        draw.rectangle((strip_x, sy, strip_x + 8, sy + 4), fill=INK_PRIMARY if (sy // 8) % 2 == 0 else ACCENT_WARM)
    draw.rounded_rectangle((x + w // 2 - 7, y + h - 22, x + w // 2 + 7, y + h - 8), radius=3, fill=ACCENT)
    f = font("mono_bold", max(10, w // 4))
    draw_centered_text(draw, (x, y + h - 38, x + w, y + h - 22), "ZIP", f, INK_PRIMARY)


def draw_pkg_icon(draw: ImageDraw.ImageDraw, x: int, y: int, w: int, h: int) -> None:
    # Hardware cardboard/brass parcel box representing .pkg / Setup.exe
    draw.rounded_rectangle((x, y, x + w, y + h), radius=8, fill=(212, 165, 98), outline=(112, 74, 46), width=2)
    draw.rectangle((x, y + h // 2 - 5, x + w, y + h // 2 + 5), fill=(92, 61, 41))
    draw.rectangle((x + w // 2 - 5, y, x + w // 2 + 5, y + h), fill=(92, 61, 41))
    draw.rounded_rectangle((x + w // 2 - 14, y + h // 2 - 12, x + w // 2 + 14, y + h // 2 + 12), radius=4, fill=ACCENT, outline=BG_DEEP, width=2)


def draw_dmg_icon(draw: ImageDraw.ImageDraw, x: int, y: int, w: int, h: int) -> None:
    draw.rounded_rectangle((x, y, x + w, y + h), radius=10, fill=(225, 221, 212), outline=(140, 134, 122), width=2)
    cx, cy = x + w // 2, y + h // 2 - 4
    r = min(w, h) * 0.30
    draw.ellipse((cx - r, cy - r, cx + r, cy + r), fill=(48, 52, 58), outline=ACCENT_WARM, width=3)
    draw.ellipse((cx - r * 0.34, cy - r * 0.34, cx + r * 0.34, cy + r * 0.34), fill=(225, 221, 212))


def draw_doc_icon(draw: ImageDraw.ImageDraw, x: int, y: int, w: int, h: int, badge: str = "TXT") -> None:
    draw.rounded_rectangle((x, y, x + w, y + h), radius=6, fill=(246, 243, 236), outline=(160, 154, 142), width=2)
    for i in range(4):
        ly = y + 14 + i * max(8, h // 8)
        lw = int(w * (0.65 if i < 3 else 0.45))
        draw.line((x + 10, ly, x + 10 + lw, ly), fill=(150, 144, 134), width=2)
    f = font("mono_bold", max(9, w // 5))
    draw.rounded_rectangle((x + 6, y + h - 22, x + w - 6, y + h - 6), radius=3, fill=BG_PANEL)
    draw_centered_text(draw, (x + 6, y + h - 22, x + w - 6, y + h - 6), badge, f, INK_PRIMARY)


def draw_shield_icon(draw: ImageDraw.ImageDraw, cx: int, cy: int, s: int, fill: tuple[int, ...] = ACCENT_WARM, inner: tuple[int, ...] = BG_DEEP) -> None:
    pts = [
        (cx, cy - s),
        (cx + int(s * 0.85), cy - int(s * 0.65)),
        (cx + int(s * 0.72), cy + int(s * 0.25)),
        (cx, cy + s),
        (cx - int(s * 0.72), cy + int(s * 0.25)),
        (cx - int(s * 0.85), cy - int(s * 0.65)),
    ]
    draw.polygon(pts, fill=fill)
    pts_in = [(cx + (px - cx) * 0.68, cy + (py - cy) * 0.68) for px, py in pts]
    draw.polygon(pts_in, fill=inner)
    draw.line((cx, cy - int(s * 0.35), cx, cy + int(s * 0.08)), fill=fill, width=max(3, s // 7))
    r = max(2, s // 10)
    draw.ellipse((cx - r, cy + int(s * 0.22) - r, cx + r, cy + int(s * 0.22) + r), fill=fill)


def draw_cursor(base: Image.Image, x: float, y: float, clicking: bool = False) -> None:
    scale = 0.88 if clicking else 1.0
    pts = [
        (0, 0),
        (0, 34),
        (9, 26),
        (16, 40),
        (22, 37),
        (15, 23),
        (27, 23),
    ]
    ox = int(x) - 6
    oy = int(y) - 6
    patch = Image.new("RGBA", (52, 62), (0, 0, 0, 0))
    od = ImageDraw.Draw(patch)
    spts = [(x - ox + px * scale, y - oy + py * scale) for px, py in pts]
    sh = [(px + 3, py + 5) for px, py in spts]
    od.polygon(sh, fill=(0, 0, 0, 125))
    od.line(spts + [spts[0]], fill=INK_PRIMARY, width=3, joint="curve")
    od.polygon(spts, fill=BG_DEEP)
    sx0, sy0 = max(0, -ox), max(0, -oy)
    dx, dy = max(0, ox), max(0, oy)
    cw, ch = min(patch.width - sx0, base.width - dx), min(patch.height - sy0, base.height - dy)
    if cw > 0 and ch > 0:
        crop = patch if (sx0 == 0 and sy0 == 0 and cw == patch.width and ch == patch.height) else patch.crop((sx0, sy0, sx0 + cw, sy0 + ch))
        base.alpha_composite(crop, dest=(dx, dy))


def draw_ripple(base: Image.Image, x: float, y: float, progress: float, color: tuple[int, int, int] = ACCENT) -> None:
    if not (0.0 <= progress <= 1.0):
        return
    p = ease_out_cubic(progress)
    r1 = 10 + p * 68
    rad = int(math.ceil(r1)) + 8
    ox, oy = int(x) - rad, int(y) - rad
    size = rad * 2 + 2
    patch = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    od = ImageDraw.Draw(patch)
    cx, cy = x - ox, y - oy
    a1 = int((1.0 - p) * 235)
    od.ellipse((cx - r1, cy - r1, cx + r1, cy + r1), outline=(*color, a1), width=5)
    if progress > 0.12:
        p2 = ease_out_cubic((progress - 0.12) / 0.88)
        r2 = 6 + p2 * 44
        a2 = int((1.0 - p2) * 180)
        od.ellipse((cx - r2, cy - r2, cx + r2, cy + r2), outline=(*ACCENT_WARM, a2), width=3)
    if progress < 0.35:
        a3 = int((1.0 - progress / 0.35) * 110)
        od.ellipse((cx - 16, cy - 16, cx + 16, cy + 16), fill=(*ACCENT_WARM, a3))
    sx0, sy0 = max(0, -ox), max(0, -oy)
    dx, dy = max(0, ox), max(0, oy)
    cw, ch = min(patch.width - sx0, base.width - dx), min(patch.height - sy0, base.height - dy)
    if cw > 0 and ch > 0:
        crop = patch if (sx0 == 0 and sy0 == 0 and cw == patch.width and ch == patch.height) else patch.crop((sx0, sy0, sx0 + cw, sy0 + ch))
        base.alpha_composite(crop, dest=(dx, dy))


# ---------------------------------------------------------------------------
# Background & Shared TOYS Chrome
# ---------------------------------------------------------------------------

def make_studio_backdrop() -> Image.Image:
    """Gunmetal chassis background with faint grid and oiled walnut warm vignette."""
    img = Image.new("RGBA", (WIDTH, HEIGHT), (*BG_CHASSIS, 255))
    # Subtle warm radial vignette (walnut bottom-left, soft amber top-right)
    # Build low-res gradient and upscale smoothly
    gw, gh = 240, 135
    grad = Image.new("RGBA", (gw, gh), (*BG_CHASSIS, 255))
    px = grad.load()
    for y in range(gh):
        ny = y / gh
        for x in range(gw):
            nx = x / gw
            # Corner darkening
            dx, dy = nx - 0.5, ny - 0.48
            dist = math.sqrt(dx * dx * 1.15 + dy * dy * 1.35)
            vig = max(0.0, min(1.0, 1.0 - dist * 0.65))
            # Subtle oiled-walnut warm glow bottom-left
            w_bl = max(0.0, 1.0 - math.sqrt((nx - 0.14) ** 2 * 2.2 + (ny - 0.90) ** 2 * 2.6))
            # Subtle steel-amber glow top-right
            w_tr = max(0.0, 1.0 - math.sqrt((nx - 0.88) ** 2 * 2.6 + (ny - 0.15) ** 2 * 3.0))
            r = int(BG_CHASSIS[0] * (0.62 + 0.38 * vig) + w_bl * 34 + w_tr * 16)
            g = int(BG_CHASSIS[1] * (0.62 + 0.38 * vig) + w_bl * 19 + w_tr * 11)
            b = int(BG_CHASSIS[2] * (0.62 + 0.38 * vig) + w_bl * 10 + w_tr * 6)
            px[x, y] = (min(255, r), min(255, g), min(255, b), 255)
    img = grad.resize((WIDTH, HEIGHT), Image.Resampling.BICUBIC)

    # Faint technical rack grid
    grid = Image.new("RGBA", (WIDTH, HEIGHT), (0, 0, 0, 0))
    gd = ImageDraw.Draw(grid)
    for x in range(0, WIDTH, 64):
        gd.line((x, 0, x, HEIGHT), fill=(255, 248, 232, 9), width=1)
    for y in range(0, HEIGHT, 64):
        gd.line((0, y, WIDTH, y), fill=(255, 248, 232, 9), width=1)
    img.alpha_composite(grid)
    return img


BACKDROP_CACHE = make_studio_backdrop()


def draw_context_pill(base: Image.Image, text: str, accent: tuple[int, ...] = ACCENT_WARM, y: int = 58) -> None:
    d = ImageDraw.Draw(base)
    f = font("bold", 25)
    tw, th = text_size(d, text, f)
    pw = tw + 58
    ph = 52
    x0 = (WIDTH - pw) // 2
    draw_shadow_round_rect(
        base,
        (x0, y, x0 + pw, y + ph),
        radius=26,
        fill=(*BG_RECESS, 246),
        outline=accent,
        outline_width=2,
        shadow_offset=(0, 8),
        shadow_alpha=120,
    )
    d = ImageDraw.Draw(base)
    d.ellipse((x0 + 20, y + ph // 2 - 5, x0 + 30, y + ph // 2 + 5), fill=accent)
    draw_centered_text(d, (x0 + 22, y, x0 + pw - 8, y + ph), text, f, INK_PRIMARY)


def draw_caption_bar(
    base: Image.Image,
    step_label: str | None,
    caption: str,
    progress: float,
    badge_color: tuple[int, ...] = ACCENT_WARM,
) -> None:
    d = ImageDraw.Draw(base)
    f_cap = font("bold", 27)
    f_step = font("bold", 22)
    cap_w = text_size(d, caption, f_cap)[0]
    if step_label:
        sw = text_size(d, step_label, f_step)[0] + 34
        pw = max(620, min(1680, sw + cap_w + 80))
    else:
        sw = 0
        pw = max(560, min(1560, cap_w + 88))
    ph = 76
    x0 = (WIDTH - pw) // 2
    y0 = HEIGHT - 108

    draw_shadow_round_rect(
        base,
        (x0, y0, x0 + pw, y0 + ph),
        radius=16,
        fill=(*BG_RECESS, 248),
        outline=(78, 74, 68),
        outline_width=2,
        shadow_offset=(0, 10),
        shadow_alpha=145,
    )
    d = ImageDraw.Draw(base)
    # Subtle top rim
    d.line((x0 + 18, y0 + 2, x0 + pw - 18, y0 + 2), fill=(68, 64, 58), width=1)
    cx = x0 + 22
    if step_label:
        d.rounded_rectangle((cx, y0 + 16, cx + sw, y0 + ph - 18), radius=8, fill=badge_color)
        draw_centered_text(d, (cx, y0 + 16, cx + sw, y0 + ph - 18), step_label, f_step, BG_DEEP)
        cx += sw + 22
        draw_centered_text(d, (cx, y0 + 4, x0 + pw - 22, y0 + ph - 10), caption, f_cap, INK_PRIMARY)
    else:
        draw_centered_text(d, (x0 + 18, y0 + 4, x0 + pw - 18, y0 + ph - 10), caption, f_cap, INK_PRIMARY)

    # Embedded step progress bar along bottom of caption plate
    bar_x0 = x0 + 16
    bar_x1 = x0 + pw - 16
    bar_y = y0 + ph - 9
    d.rounded_rectangle((bar_x0, bar_y, bar_x1, bar_y + 4), radius=2, fill=BG_PANEL_ELEV)
    fill_w = max(4, int((bar_x1 - bar_x0) * max(0.0, min(1.0, progress))))
    d.rounded_rectangle((bar_x0, bar_y, bar_x0 + fill_w, bar_y + 4), radius=2, fill=ACCENT_WARM)
    pip_x = min(bar_x1 - 3, bar_x0 + fill_w)
    d.ellipse((pip_x - 4, bar_y - 2, pip_x + 4, bar_y + 6), fill=ACCENT)


def draw_hardware_knob(
    draw: ImageDraw.ImageDraw,
    cx: int,
    cy: int,
    r: int,
    angle_deg: float,
    label: str = "",
    accent: tuple[int, ...] = ACCENT_WARM,
) -> None:
    # Subtle outer dial ticks
    for a in range(-135, 136, 30):
        rad = math.radians(a - 90)
        x0 = cx + math.cos(rad) * (r + 5)
        y0 = cy + math.sin(rad) * (r + 5)
        x1 = cx + math.cos(rad) * (r + 10)
        y1 = cy + math.sin(rad) * (r + 10)
        draw.line((x0, y0, x1, y1), fill=INK_MUTED if a != 0 else accent, width=2)
    draw.ellipse((cx - r - 2, cy - r - 2, cx + r + 2, cy + r + 2), fill=BG_DEEP)
    draw.ellipse((cx - r, cy - r, cx + r, cy + r), fill=(46, 49, 55), outline=(88, 84, 76), width=2)
    ri = int(r * 0.72)
    draw.ellipse((cx - ri, cy - ri, cx + ri, cy + ri), fill=(30, 32, 36), outline=(66, 63, 58), width=1)
    rad = math.radians(angle_deg - 90)
    px = cx + math.cos(rad) * (r * 0.68)
    py = cy + math.sin(rad) * (r * 0.68)
    draw.line((cx + math.cos(rad) * 6, cy + math.sin(rad) * 6, px, py), fill=INK_PRIMARY, width=4)
    if label:
        fl = font("bold", 13)
        tw = text_size(draw, label, fl)[0]
        draw.text((cx - tw / 2, cy + r + 14), label, font=fl, fill=INK_SECONDARY)


def draw_led_meter(draw: ImageDraw.ImageDraw, x: int, y: int, w: int, h: int, level: float, vertical: bool = True) -> None:
    segments = 12
    gap = 3
    if vertical:
        sh = (h - gap * (segments - 1)) / segments
        lit = int(round(max(0.0, min(1.0, level)) * segments))
        for i in range(segments):
            sy = int(y + h - (i + 1) * sh - i * gap)
            color = LED_OK if i < 7 else (LED_AMBER if i < 10 else LED_HOT)
            fill = color if i < lit else (28, 30, 34)
            draw.rounded_rectangle((x, sy, x + w, int(sy + sh)), radius=2, fill=fill)
    else:
        sw = (w - gap * (segments - 1)) / segments
        lit = int(round(max(0.0, min(1.0, level)) * segments))
        for i in range(segments):
            sx = int(x + i * (sw + gap))
            color = LED_OK if i < 7 else (LED_AMBER if i < 10 else LED_HOT)
            fill = color if i < lit else (28, 30, 34)
            draw.rounded_rectangle((sx, y, int(sx + sw), y + h), radius=2, fill=fill)


# ---------------------------------------------------------------------------
# Reusable Intro & Outro Scene Renderers
# ---------------------------------------------------------------------------

def draw_intro_rack_card(base: Image.Image, box: tuple[int, int, int, int], t: float, format_line: str) -> None:
    x0, y0, x1, y1 = box
    draw_shadow_round_rect(base, box, radius=14, fill=BG_PANEL, outline=(72, 67, 60), outline_width=2)
    d = ImageDraw.Draw(base)
    # Oiled walnut left & right rack cheeks
    d.rounded_rectangle((x0, y0, x0 + 26, y1), radius=10, fill=WALNUT_MID, outline=WALNUT_DARK, width=1)
    d.rectangle((x0 + 18, y0, x0 + 26, y1), fill=WALNUT_LIGHT)
    d.rounded_rectangle((x1 - 26, y0, x1, y1), radius=10, fill=WALNUT_MID, outline=WALNUT_DARK, width=1)
    d.rectangle((x1 - 26, y0, x1 - 18, y1), fill=WALNUT_DARK)
    # Top rim highlight
    d.line((x0 + 30, y0 + 2, x1 - 30, y0 + 2), fill=(86, 80, 72), width=1)

    ix0, ix1 = x0 + 52, x1 - 52
    draw_tracked_text(d, (ix0, y0 + 34), "22 PROCESSORS + 8-SLOT TOYBOX RACK", font("bold", 16), INK_MUTED, tracking=2.2)

    # Miniature Guillotine / ToyBox slot faceplates
    modules = [
        ("GUILLOTINE", "DRIVE", "PUNISH", ACCENT, 38, 12),
        ("ECHOKID", "TIME", "FDBK", ACCENT_WARM, -24, 28),
        ("ULTRAPLATE", "DECAY", "MIX", ACCENT_TEAL, 45, -18),
    ]
    row_y = y0 + 82
    mw = (ix1 - ix0 - 32) // 3
    for idx, (name, k1, k2, col, a1, a2) in enumerate(modules):
        mx0 = ix0 + idx * (mw + 16)
        mx1 = mx0 + mw
        d.rounded_rectangle((mx0, row_y, mx1, row_y + 186), radius=8, fill=BG_RECESS, outline=(56, 54, 50), width=1)
        d.rectangle((mx0 + 10, row_y + 10, mx1 - 10, row_y + 14), fill=col)
        draw_tracked_text(d, (mx0 + 14, row_y + 24), name, font("bold", 15), INK_PRIMARY, tracking=1.6)
        # Subtle breathing oscillation on knobs
        wobble = math.sin(t * 1.4 + idx * 1.3) * 8.0
        draw_hardware_knob(d, mx0 + mw // 2 - 34, row_y + 106, 22, a1 + wobble, k1, accent=col)
        draw_hardware_knob(d, mx0 + mw // 2 + 34, row_y + 106, 22, a2 - wobble * 0.7, k2, accent=col)

    # Subtle live LED ladder + waveform bar
    meter_y = row_y + 216
    draw_tracked_text(d, (ix0, meter_y), "SIGNAL", font("bold", 13), INK_MUTED, tracking=1.8)
    lvl_l = 0.56 + 0.24 * math.sin(t * 3.1) + 0.12 * math.sin(t * 7.3)
    lvl_r = 0.52 + 0.25 * math.cos(t * 2.8) + 0.10 * math.sin(t * 6.5)
    draw_led_meter(d, ix0 + 82, meter_y - 1, ix1 - ix0 - 82, 16, lvl_l, vertical=False)
    draw_led_meter(d, ix0 + 82, meter_y + 21, ix1 - ix0 - 82, 16, lvl_r, vertical=False)

    d.line((ix0, y1 - 68, ix1, y1 - 68), fill=(58, 56, 52), width=1)
    d.text((ix0, y1 - 50), format_line, font=font("bold", 18), fill=ACCENT_WARM)
    bw = text_size(d, f"v{VERSION}", font("mono", 17))[0]
    d.text((ix1 - bw, y1 - 49), f"v{VERSION}", font=font("mono", 17), fill=INK_MUTED)


def render_intro(
    base: Image.Image,
    os_title: str,
    os_subtitle: str,
    duration_hint: str,
    format_line: str,
    progress: float,
    t: float,
) -> None:
    d = ImageDraw.Draw(base)
    lx = 152
    draw_tracked_text(d, (lx, 265), "PRIVATE BETA  ·  INSTALL WALKTHROUGH", font("bold", 21), ACCENT_WARM, tracking=3.2)

    # Bold engraved TOYS wordmark with small terracotta LED pip
    d.rounded_rectangle((lx, 326, lx + 14, 418), radius=4, fill=ACCENT)
    draw_tracked_text(d, (lx + 34, 304), "TOYS", font("bold", 122), INK_PRIMARY, tracking=10.0)

    d.text((lx, 466), os_title, font=font("bold", 48), fill=INK_PRIMARY)
    d.text((lx, 540), os_subtitle, font=font("sans", 29), fill=INK_SECONDARY)
    d.text((lx, 588), duration_hint, font=font("sans", 26), fill=INK_MUTED)

    draw_intro_rack_card(base, (1080, 270, 1768, 686), t=t, format_line=format_line)
    draw_caption_bar(base, None, os_title, progress=progress)


def render_outro_plugin_closeup(
    base: Image.Image,
    platform_note: str,
    guide_path: str,
    progress: float,
    t: float,
    linux_split: bool = False,
) -> None:
    d = ImageDraw.Draw(base)
    if linux_split:
        # Left card: User guide.html preview
        gx0, gy0, gx1, gy1 = 128, 198, 608, 728
        draw_shadow_round_rect(base, (gx0, gy0, gx1, gy1), radius=14, fill=BG_PANEL, outline=(92, 84, 72), outline_width=2)
        d = ImageDraw.Draw(base)
        d.rounded_rectangle((gx0, gy0, gx1, gy0 + 54), radius=12, fill=BG_RECESS)
        d.rectangle((gx0, gy0 + 40, gx1, gy0 + 54), fill=BG_RECESS)
        d.ellipse((gx0 + 20, gy0 + 21, gx0 + 32, gy0 + 33), fill=ACCENT)
        d.text((gx0 + 44, gy0 + 16), "User guide.html", font=font("mono_bold", 20), fill=INK_PRIMARY)
        d.text((gx0 + 28, gy0 + 82), "OFFLINE REFERENCE", font=font("bold", 15), fill=ACCENT_WARM)
        d.text((gx0 + 28, gy0 + 112), "Everything in the box", font=font("bold", 30), fill=INK_PRIMARY)
        items = [
            "All 22 processors + ToyBox Rack",
            "External sidechain & MIDI harmony",
            ".toyspreset user presets",
            "Ubuntu 24.04 or newer notes",
            "Troubleshooting & uninstall",
        ]
        iy = gy0 + 178
        for it in items:
            draw_check(d, gx0 + 40, iy + 13, 16, LED_OK, width=3)
            d.text((gx0 + 62, iy), it, font=font("sans", 21), fill=INK_SECONDARY)
            iy += 46
        d.rounded_rectangle((gx0 + 24, gy1 - 110, gx1 - 24, gy1 - 28), radius=8, fill=BG_RECESS, outline=(62, 58, 52), width=1)
        d.text((gx0 + 40, gy1 - 92), "Found inside your extracted folder:", font=font("sans", 17), fill=INK_MUTED)
        d.text((gx0 + 40, gy1 - 62), guide_path, font=font("mono", 17), fill=ACCENT_WARM)

        px0, py0, px1, py1 = 668, 224, 1790, 704
    else:
        px0, py0, px1, py1 = 290, 212, 1630, 702

    # Realistic TOYS plugin window close-up
    draw_shadow_round_rect(base, (px0, py0, px1, py1), radius=14, fill=BG_PANEL, outline=(90, 84, 76), outline_width=2)
    d = ImageDraw.Draw(base)
    # Walnut cheeks
    d.rounded_rectangle((px0, py0, px0 + 22, py1), radius=10, fill=WALNUT_MID)
    d.rounded_rectangle((px1 - 22, py0, px1, py1), radius=10, fill=WALNUT_MID)

    # Header bar
    hx0, hx1, hy1 = px0 + 24, px1 - 24, py0 + 68
    d.rectangle((hx0, py0 + 2, hx1, hy1), fill=BG_RECESS)
    d.line((hx0, hy1, hx1, hy1), fill=(62, 58, 52), width=2)
    d.rounded_rectangle((hx0 + 18, py0 + 22, hx0 + 26, py0 + 46), radius=3, fill=ACCENT)
    draw_tracked_text(d, (hx0 + 38, py0 + 22), "GUILLOTINE", font("bold", 23), INK_PRIMARY, tracking=2.4)
    d.text((hx0 + 250, py0 + 25), "TOYS  ·  Preset: Warm Tape Crunch", font=font("sans", 19), fill=INK_MUTED)

    # Highlighted Report button (top-right of plugin header)
    rb_w, rb_h = 116, 40
    rbx0, rby0 = hx1 - rb_w - 18, py0 + 14
    rbx1, rby1 = rbx0 + rb_w, rby0 + rb_h
    pulse = 0.5 + 0.5 * math.sin(t * 4.2)
    ring_pad = int(3 + pulse * 4)
    d.rounded_rectangle((rbx0 - ring_pad, rby0 - ring_pad, rbx1 + ring_pad, rby1 + ring_pad), radius=10, outline=ACCENT, width=3)
    d.rounded_rectangle((rbx0, rby0, rbx1, rby1), radius=6, fill=ACCENT)
    draw_centered_text(d, (rbx0, rby0, rbx1, rby1), "Report", font("bold", 20), INK_PRIMARY)

    # Body knobs (compact, clean)
    body_cy = (hy1 + py1 - 48) // 2 - 6
    span = hx1 - hx0
    knobs = [("INPUT", -18), ("DRIVE", 62), ("TONE", 20), ("OUTPUT", -8), ("MIX", 95)]
    for i, (lbl, ang) in enumerate(knobs):
        kx = hx0 + int(span * (0.13 + i * 0.145))
        draw_hardware_knob(d, kx, body_cy, 38, ang + math.sin(t * 1.2 + i) * 5, lbl, accent=ACCENT if lbl == "DRIVE" else ACCENT_WARM)

    # Output LED ladder
    mx = hx1 - 88
    draw_led_meter(d, mx, body_cy - 64, 18, 128, 0.64 + 0.2 * math.sin(t * 3.8))
    draw_led_meter(d, mx + 26, body_cy - 64, 18, 128, 0.60 + 0.2 * math.cos(t * 3.4))

    # Bottom hint bar with right-aligned build line
    by0 = py1 - 46
    d.rectangle((hx0, by0, hx1, py1 - 2), fill=BG_RECESS)
    d.line((hx0, by0, hx1, by0), fill=(58, 55, 50), width=1)
    d.text((hx0 + 18, by0 + 12), "Hover any control for help. Double-click a knob to reset.", font=font("sans", 17), fill=INK_MUTED)
    bl_f = font("mono", 17)
    bl_w = text_size(d, BUILD_LINE_EXAMPLE, bl_f)[0]
    blx = hx1 - bl_w - 20
    d.rounded_rectangle((blx - 10, by0 + 6, hx1 - 10, py1 - 8), radius=5, outline=ACCENT_WARM, width=2)
    d.text((blx, by0 + 13), BUILD_LINE_EXAMPLE, font=bl_f, fill=INK_PRIMARY)

    # Callout pointer 1: Top-right Report button
    cx1, cy1 = rbx0 + rb_w // 2, py0 - 78
    d.line((rbx0 + rb_w // 2, rby0 - 10, cx1, cy1 + 36), fill=ACCENT, width=3)
    d.polygon([(rbx0 + rb_w // 2, rby0 - 8), (rbx0 + rb_w // 2 - 7, rby0 - 22), (rbx0 + rb_w // 2 + 7, rby0 - 22)], fill=ACCENT)
    c1_box = (max(60, rbx1 - 540), py0 - 122, rbx1 + 30, py0 - 44)
    d.rounded_rectangle(c1_box, radius=10, fill=BG_RECESS, outline=ACCENT, width=2)
    d.text((c1_box[0] + 18, c1_box[1] + 12), "One-click Report button", font=font("bold", 21), fill=INK_PRIMARY)
    d.text((c1_box[0] + 18, c1_box[1] + 42), "Sends build, DAW, OS, presets & recent steps straight to Simon", font=font("sans", 16), fill=INK_SECONDARY)

    # Callout pointer 2: Bottom-right build line
    bl_mid = (blx + hx1 - 10) // 2
    d.line((bl_mid, py1 - 6, bl_mid, py1 + 42), fill=ACCENT_WARM, width=3)
    d.polygon([(bl_mid, py1 - 4), (bl_mid - 7, py1 + 10), (bl_mid + 7, py1 + 10)], fill=ACCENT_WARM)
    c2_box = (max(60, hx1 - 640), py1 + 40, hx1 + 26, py1 + 120)
    d.rounded_rectangle(c2_box, radius=10, fill=BG_RECESS, outline=ACCENT_WARM, width=2)
    d.text((c2_box[0] + 18, c2_box[1] + 12), "Bottom-right build line", font=font("bold", 21), fill=INK_PRIMARY)
    d.text((c2_box[0] + 18, c2_box[1] + 42), platform_note, font=font("sans", 16), fill=INK_SECONDARY)

    # Privacy / guide note bottom-left (non-Linux split)
    if not linux_split:
        info_box = (px0, py1 + 40, px0 + 620, py1 + 120)
        d.rounded_rectangle(info_box, radius=10, fill=BG_RECESS, outline=(74, 70, 64), width=2)
        d.text((info_box[0] + 18, info_box[1] + 12), "Offline user guide & crash reports", font=font("bold", 20), fill=INK_PRIMARY)
        d.text((info_box[0] + 18, info_box[1] + 42), guide_path, font=font("mono", 15), fill=INK_SECONDARY)

    draw_caption_bar(base, "Done", "Report bugs anytime from any TOYS window", progress=progress, badge_color=LED_OK)


# ---------------------------------------------------------------------------
# macOS Mocked UI Helpers & Scenes
# ---------------------------------------------------------------------------

def draw_macos_chrome(base: Image.Image, active_app: str = "Finder", active_dock: int = 0) -> None:
    d = ImageDraw.Draw(base)
    # Top menu bar
    d.rectangle((0, 0, WIDTH, 36), fill=(24, 26, 30))
    d.line((0, 36, WIDTH, 36), fill=(52, 50, 46), width=1)
    d.ellipse((20, 11, 34, 25), fill=ACCENT_WARM)
    d.text((52, 8), active_app, font=font("bold", 17), fill=INK_PRIMARY)
    menu_x = 52 + text_size(d, active_app, font("bold", 17))[0] + 34
    for item in ("File", "Edit", "View", "Window", "Help"):
        d.text((menu_x, 9), item, font=font("sans", 16), fill=INK_SECONDARY)
        menu_x += text_size(d, item, font("sans", 16))[0] + 28
    rt = "Tue 19:30"
    rw = text_size(d, rt, font("sans", 16))[0]
    d.text((WIDTH - rw - 24, 9), rt, font=font("sans", 16), fill=INK_SECONDARY)

    # Compact studio dock (zero purple)
    dock_w, dock_h = 330, 70
    dx0 = (WIDTH - dock_w) // 2
    dy0 = HEIGHT - 190
    d.rounded_rectangle((dx0, dy0, dx0 + dock_w, dy0 + dock_h), radius=16, fill=(28, 30, 35), outline=(72, 68, 62), width=1)
    icons = [
        ("F", (62, 110, 138)),
        ("S", (96, 94, 88)),
        ("T", BG_PANEL_ELEV),
        ("L", (142, 92, 42)),
    ]
    for i, (ch, col) in enumerate(icons):
        ix = dx0 + 26 + i * 74
        iy = dy0 + 9
        d.rounded_rectangle((ix, iy, ix + 44, iy + 44), radius=10, fill=col, outline=ACCENT_WARM if i == active_dock else (82, 78, 72), width=2 if i == active_dock else 1)
        draw_centered_text(d, (ix, iy, ix + 44, iy + 44), ch, font("bold", 22), INK_PRIMARY)
        if i == active_dock:
            d.ellipse((ix + 19, iy + 49, ix + 25, iy + 55), fill=ACCENT_WARM)


def draw_mac_window_frame(base: Image.Image, box: tuple[int, int, int, int], title: str) -> None:
    x0, y0, x1, y1 = box
    draw_shadow_round_rect(base, box, radius=14, fill=MAC_WIN_BG, outline=MAC_BORDER, outline_width=2)
    d = ImageDraw.Draw(base)
    d.rounded_rectangle((x0, y0, x1, y0 + 44), radius=14, fill=(230, 226, 218))
    d.rectangle((x0, y0 + 28, x1, y0 + 44), fill=(230, 226, 218))
    d.line((x0, y0 + 44, x1, y0 + 44), fill=MAC_BORDER, width=1)
    for i, col in enumerate((ACCENT, ACCENT_WARM, LED_OK)):
        cx = x0 + 22 + i * 22
        d.ellipse((cx - 6, y0 + 16, cx + 6, y0 + 28), fill=col)
    draw_centered_text(d, (x0, y0, x1, y0 + 44), title, font("bold", 17), MAC_TEXT)


def render_mac_s1_download(base: Image.Image, lt: float, dur: float, progress: float) -> None:
    draw_macos_chrome(base, active_app="Finder", active_dock=0)
    draw_context_pill(base, "macOS 11 or later  ·  Universal (Apple Silicon & Intel)")

    # Finder Downloads window (left)
    fw = (160, 168, 1010, 728)
    draw_mac_window_frame(base, fw, "Downloads")
    d = ImageDraw.Draw(base)
    # Sidebar
    d.rectangle((fw[0] + 1, fw[1] + 45, fw[0] + 188, fw[3] - 1), fill=MAC_SIDEBAR)
    d.line((fw[0] + 188, fw[1] + 45, fw[0] + 188, fw[3] - 1), fill=MAC_BORDER, width=1)
    side = [("FAVOURITES", True), ("Recents", False), ("Applications", False), ("Desktop", False), ("Downloads", "sel"), ("LOCATIONS", True), ("Macintosh HD", False)]
    sy = fw[1] + 70
    for lbl, kind in side:
        if kind is True:
            d.text((fw[0] + 20, sy), lbl, font=font("bold", 13), fill=MAC_TEXT_MUTED)
            sy += 30
        elif kind == "sel":
            d.rounded_rectangle((fw[0] + 12, sy - 6, fw[0] + 176, sy + 28), radius=7, fill=(212, 140, 56))
            d.text((fw[0] + 24, sy + 2), lbl, font=font("bold", 16), fill=BG_DEEP)
            sy += 40
        else:
            d.text((fw[0] + 24, sy + 2), lbl, font=font("sans", 16), fill=MAC_TEXT)
            sy += 38

    # Zip file row
    zip_selected = lt < dur * 0.42
    zy = fw[1] + 92
    if zip_selected:
        d.rounded_rectangle((fw[0] + 208, zy - 8, fw[2] - 24, zy + 82), radius=10, fill=(235, 224, 200), outline=ACCENT_WARM, width=2)
    draw_zip_icon(d, fw[0] + 226, zy, 58, 72)
    d.text((fw[0] + 306, zy + 10), f"Toys-{VERSION}-build-{EXAMPLE_BUILD}-macOS.zip", font=font("bold", 20), fill=MAC_TEXT)
    d.text((fw[0] + 306, zy + 42), "Private beta archive  ·  Unzip to open", font=font("sans", 16), fill=MAC_TEXT_MUTED)

    # Extracted .dmg row appears after click
    dmg_visible = lt >= dur * 0.25
    dmg_y = zy + 122
    if dmg_visible:
        if dur * 0.34 <= lt < dur * 0.65:
            d.rounded_rectangle((fw[0] + 208, dmg_y - 8, fw[2] - 24, dmg_y + 82), radius=10, fill=(235, 224, 200), outline=ACCENT_WARM, width=2)
        draw_dmg_icon(d, fw[0] + 226, dmg_y, 60, 68)
        d.text((fw[0] + 306, dmg_y + 10), f"Toys-{VERSION}-build-{EXAMPLE_BUILD}-macOS.dmg", font=font("bold", 20), fill=MAC_TEXT)
        d.text((fw[0] + 306, dmg_y + 42), "Disk image  ·  Double-click to mount", font=font("sans", 16), fill=MAC_TEXT_MUTED)

        # Read first & video files
        ry = dmg_y + 114
        draw_doc_icon(d, fw[0] + 230, ry, 50, 62, "TXT")
        d.text((fw[0] + 306, ry + 8), "Install TOYS - read first.txt", font=font("sans", 19), fill=MAC_TEXT)
        d.text((fw[0] + 306, ry + 36), "Quick written steps", font=font("sans", 15), fill=MAC_TEXT_MUTED)

        vy = ry + 96
        draw_doc_icon(d, fw[0] + 230, vy, 50, 62, "MP4")
        d.text((fw[0] + 306, vy + 8), "Install TOYS - video walkthrough.mp4", font=font("sans", 19), fill=MAC_TEXT)
        d.text((fw[0] + 306, vy + 36), "This video, offline", font=font("sans", 15), fill=MAC_TEXT_MUTED)

    # Mounted .dmg window (right)
    if lt >= dur * 0.45:
        dw = (1060, 240, 1764, 684)
        draw_mac_window_frame(base, dw, f"TOYS {VERSION}")
        d = ImageDraw.Draw(base)
        d.rectangle((dw[0] + 1, dw[1] + 45, dw[2] - 1, dw[3] - 1), fill=MAC_CARD)
        d.rounded_rectangle((dw[0] + 42, dw[1] + 84, dw[2] - 42, dw[1] + 148), radius=10, fill=BG_PANEL)
        draw_tracked_text(d, (dw[0] + 68, dw[1] + 104), f"TOYS  ·  BUILD {EXAMPLE_BUILD}  ·  MACOS UNIVERSAL", font("bold", 19), INK_PRIMARY, tracking=1.8)
        # .pkg icon
        pkg_x, pkg_y = dw[0] + 150, dw[1] + 206
        if lt >= dur * 0.68:
            d.rounded_rectangle((pkg_x - 24, pkg_y - 18, pkg_x + 124, pkg_y + 162), radius=12, fill=(235, 224, 200), outline=ACCENT, width=3)
        draw_pkg_icon(d, pkg_x + 4, pkg_y, 92, 92)
        d.text((pkg_x - 36, pkg_y + 108), f"Toys-{VERSION}.pkg", font=font("bold", 18), fill=MAC_TEXT)
        d.text((pkg_x - 16, pkg_y + 134), "Double-click to install", font=font("sans", 15), fill=MAC_TEXT_MUTED)

        # Read-first doc inside dmg
        tx_x, tx_y = dw[0] + 450, dw[1] + 206
        draw_doc_icon(d, tx_x + 12, tx_y, 74, 92, "TXT")
        d.text((tx_x - 24, tx_y + 108), "Read first.txt", font=font("bold", 18), fill=MAC_TEXT)
        d.text((tx_x - 26, tx_y + 134), "Offline instructions", font=font("sans", 15), fill=MAC_TEXT_MUTED)

    # Cursor keyframes
    p_zip = (fw[0] + 380, zy + 40)
    p_dmg = (fw[0] + 380, dmg_y + 40)
    p_pkg = (1060 + 200, 240 + 260)
    if lt < dur * 0.25:
        t = ease_in_out(lt / (dur * 0.22))
        cx, cy = lerp(p_zip[0] + 180, p_zip[0], t), lerp(p_zip[1] + 120, p_zip[1], t)
    elif lt < dur * 0.50:
        t = ease_in_out((lt - dur * 0.25) / (dur * 0.20))
        cx, cy = lerp(p_zip[0], p_dmg[0], t), lerp(p_zip[1], p_dmg[1], t)
    else:
        t = ease_in_out((lt - dur * 0.50) / (dur * 0.25))
        cx, cy = lerp(p_dmg[0], p_pkg[0], t), lerp(p_dmg[1], p_pkg[1], t)

    for click_t in (dur * 0.24, dur * 0.45, dur * 0.78):
        if click_t <= lt <= click_t + 0.75:
            draw_ripple(base, cx, cy, (lt - click_t) / 0.75)
    clicking = any(click_t <= lt <= click_t + 0.14 for click_t in (dur * 0.24, dur * 0.45, dur * 0.78))
    draw_cursor(base, cx, cy, clicking=clicking)

    draw_caption_bar(base, "Step 1", "Unzip, open the .dmg, then double-click the .pkg", progress=progress)


def render_mac_s2_sequoia(base: Image.Image, lt: float, dur: float, progress: float) -> None:
    draw_macos_chrome(base, active_app="System Settings", active_dock=1)
    draw_context_pill(base, "macOS 15 (Sequoia) or later")

    # Background System Settings window
    sw = (310, 152, 1610, 742)
    draw_mac_window_frame(base, sw, "Privacy & Security")
    d = ImageDraw.Draw(base)
    d.rectangle((sw[0] + 1, sw[1] + 45, sw[0] + 292, sw[3] - 1), fill=MAC_SIDEBAR)
    d.line((sw[0] + 292, sw[1] + 45, sw[0] + 292, sw[3] - 1), fill=MAC_BORDER, width=1)
    cats = ["Wi-Fi", "Bluetooth", "Sound", "General", "Appearance", "Displays", "Privacy & Security", "Users & Groups"]
    cy_i = sw[1] + 82
    for c in cats:
        if c == "Privacy & Security":
            d.rounded_rectangle((sw[0] + 16, cy_i - 10, sw[0] + 276, cy_i + 34), radius=8, fill=ACCENT_WARM)
            d.text((sw[0] + 34, cy_i + 2), c, font=font("bold", 19), fill=BG_DEEP)
        else:
            d.text((sw[0] + 34, cy_i + 2), c, font=font("sans", 19), fill=MAC_TEXT)
        cy_i += 58

    rx0 = sw[0] + 334
    rx1 = sw[2] - 48
    d.text((rx0, sw[1] + 76), "Privacy & Security", font=font("bold", 30), fill=MAC_TEXT)
    d.rounded_rectangle((rx0, sw[1] + 132, rx1, sw[1] + 240), radius=12, fill=MAC_CARD, outline=MAC_BORDER, width=1)
    d.text((rx0 + 24, sw[1] + 154), "Microphone", font=font("sans", 19), fill=MAC_TEXT)
    d.line((rx0 + 24, sw[1] + 186, rx1 - 24, sw[1] + 186), fill=MAC_BORDER, width=1)
    d.text((rx0 + 24, sw[1] + 200), "Full Disk Access", font=font("sans", 19), fill=MAC_TEXT)

    d.text((rx0, sw[1] + 280), "Security", font=font("bold", 20), fill=MAC_TEXT)
    d.rounded_rectangle((rx0, sw[1] + 316, rx1, sw[1] + 506), radius=12, fill=MAC_CARD, outline=MAC_BORDER, width=1)
    d.text((rx0 + 24, sw[1] + 340), "Allow applications from", font=font("sans", 19), fill=MAC_TEXT)
    d.text((rx1 - 294, sw[1] + 340), "App Store & Known Developers", font=font("bold", 17), fill=MAC_TEXT_MUTED)
    d.line((rx0 + 24, sw[1] + 384, rx1 - 24, sw[1] + 384), fill=MAC_BORDER, width=1)

    # Highlighted Open Anyway banner
    banner_box = (rx0 + 18, sw[1] + 402, rx1 - 18, sw[1] + 486)
    oa_btn = (rx1 - 184, sw[1] + 422, rx1 - 36, sw[1] + 466)
    if lt >= dur * 0.28:
        d.rounded_rectangle(banner_box, radius=10, fill=(244, 228, 198), outline=ACCENT_WARM, width=2)
    d.text((banner_box[0] + 20, banner_box[1] + 16), f'"Toys-{VERSION}-build-{EXAMPLE_BUILD}-macOS.pkg" was blocked', font=font("bold", 18), fill=MAC_TEXT)
    d.text((banner_box[0] + 20, banner_box[1] + 46), "to protect your Mac.", font=font("sans", 17), fill=MAC_TEXT_MUTED)
    d.rounded_rectangle(oa_btn, radius=8, fill=ACCENT_WARM if dur * 0.38 <= lt <= dur * 0.68 else MAC_WIN_BG, outline=ACCENT_WARM, width=2)
    draw_centered_text(d, oa_btn, "Open Anyway", font("bold", 17), BG_DEEP if dur * 0.38 <= lt <= dur * 0.68 else MAC_TEXT)

    # Phase 1: Gatekeeper "Not Opened" modal (clicks Done)
    done_btn = (1035, 514, 1185, 558)
    if lt < dur * 0.32:
        dim = Image.new("RGBA", base.size, (0, 0, 0, 125))
        base.alpha_composite(dim)
        mb = (685, 290, 1235, 586)
        draw_shadow_round_rect(base, mb, radius=16, fill=MAC_CARD, outline=MAC_BORDER, outline_width=2)
        d = ImageDraw.Draw(base)
        draw_shield_icon(d, 745, 360, 30, fill=ACCENT, inner=MAC_CARD)
        d.text((800, 330), f'"Toys-{VERSION}.pkg" Not Opened', font=font("bold", 22), fill=MAC_TEXT)
        lines = wrap_text(d, "Apple could not verify it is free of malware that may harm your Mac or compromise your privacy.", font("sans", 18), 400)
        ly = 374
        for line in lines:
            d.text((800, ly), line, font=font("sans", 18), fill=MAC_TEXT_MUTED)
            ly += 26
        d.rounded_rectangle((850, 514, 1018, 558), radius=8, fill=MAC_WIN_BG, outline=MAC_BORDER, width=1)
        draw_centered_text(d, (850, 514, 1018, 558), "Move to Bin", font("sans", 17), MAC_TEXT)
        d.rounded_rectangle(done_btn, radius=8, fill=ACCENT, outline=ACCENT, width=2)
        draw_centered_text(d, done_btn, "Done", font("bold", 17), INK_PRIMARY)

    # Phase 3: Password confirmation modal
    ok_btn = (1054, 520, 1190, 562)
    if lt >= dur * 0.68:
        dim = Image.new("RGBA", base.size, (0, 0, 0, 125))
        base.alpha_composite(dim)
        pb = (710, 296, 1210, 586)
        draw_shadow_round_rect(base, pb, radius=16, fill=MAC_CARD, outline=MAC_BORDER, outline_width=2)
        d = ImageDraw.Draw(base)
        draw_shield_icon(d, 766, 360, 28, fill=ACCENT_WARM, inner=MAC_CARD)
        d.text((814, 330), "Installer wants to open TOYS", font=font("bold", 21), fill=MAC_TEXT)
        d.text((814, 364), "Enter your password to allow this.", font=font("sans", 17), fill=MAC_TEXT_MUTED)
        d.text((754, 424), "Password:", font=font("sans", 17), fill=MAC_TEXT)
        pw_box = (852, 414, 1188, 456)
        d.rounded_rectangle(pw_box, radius=7, fill=(255, 255, 255), outline=ACCENT_WARM, width=2)
        dots = min(10, int(max(0.0, (lt - dur * 0.72) / 0.14)))
        d.text((pw_box[0] + 14, pw_box[1] + 10), "•" * dots, font=font("bold", 20), fill=MAC_TEXT)
        d.rounded_rectangle((900, 520, 1034, 562), radius=8, fill=MAC_WIN_BG, outline=MAC_BORDER, width=1)
        draw_centered_text(d, (900, 520, 1034, 562), "Cancel", font("sans", 17), MAC_TEXT)
        d.rounded_rectangle(ok_btn, radius=8, fill=ACCENT_WARM)
        draw_centered_text(d, ok_btn, "Open", font("bold", 17), BG_DEEP)

    # Animated cursor across Done -> Open Anyway -> Open (password)
    p_done = ((done_btn[0] + done_btn[2]) / 2, (done_btn[1] + done_btn[3]) / 2)
    p_oa = ((oa_btn[0] + oa_btn[2]) / 2, (oa_btn[1] + oa_btn[3]) / 2)
    p_ok = ((ok_btn[0] + ok_btn[2]) / 2, (ok_btn[1] + ok_btn[3]) / 2)
    if lt < dur * 0.32:
        t = ease_in_out(lt / (dur * 0.20))
        cx, cy = lerp(p_done[0] - 180, p_done[0], t), lerp(p_done[1] + 90, p_done[1], t)
    elif lt < dur * 0.68:
        t = ease_in_out((lt - dur * 0.32) / (dur * 0.22))
        cx, cy = lerp(p_done[0], p_oa[0], t), lerp(p_done[1], p_oa[1], t)
    else:
        t = ease_in_out((lt - dur * 0.68) / (dur * 0.16))
        cx, cy = lerp(p_oa[0], p_ok[0], t), lerp(p_oa[1], p_ok[1], t)

    for click_t in (dur * 0.24, dur * 0.60, dur * 0.88):
        if click_t <= lt <= click_t + 0.72:
            draw_ripple(base, cx, cy, (lt - click_t) / 0.72)
    clicking = any(click_t <= lt <= click_t + 0.14 for click_t in (dur * 0.24, dur * 0.60, dur * 0.88))
    draw_cursor(base, cx, cy, clicking=clicking)

    if lt < dur * 0.32:
        cap = "Done  →  System Settings  →  Privacy & Security"
    elif lt < dur * 0.68:
        cap = "Scroll to TOYS  →  Click Open Anyway"
    else:
        cap = "Confirm with your Mac password"
    draw_caption_bar(base, "Step 2", cap, progress=progress)


def render_mac_s3_older(base: Image.Image, lt: float, dur: float, progress: float) -> None:
    draw_macos_chrome(base, active_app="Finder", active_dock=0)
    draw_context_pill(base, "macOS 11 to 14  (Big Sur, Monterey, Ventura, Sonoma)")

    dw = (410, 180, 1510, 710)
    draw_mac_window_frame(base, dw, f"TOYS {VERSION}")
    d = ImageDraw.Draw(base)
    d.rectangle((dw[0] + 1, dw[1] + 45, dw[2] - 1, dw[3] - 1), fill=MAC_CARD)

    pkg_x, pkg_y = 610, 320
    d.rounded_rectangle((pkg_x - 24, pkg_y - 18, pkg_x + 148, pkg_y + 166), radius=12, fill=(235, 224, 200), outline=ACCENT_WARM, width=2)
    draw_pkg_icon(d, pkg_x + 14, pkg_y, 96, 96)
    d.text((pkg_x - 32, pkg_y + 112), f"Toys-{VERSION}.pkg", font=font("bold", 19), fill=MAC_TEXT)
    d.text((pkg_x - 28, pkg_y + 138), "Right-click / Ctrl-click", font=font("sans", 15), fill=MAC_TEXT_MUTED)

    # Context menu
    menu_open = (735, 360, 965, 404)
    if lt < dur * 0.56:
        mb = (725, 344, 975, 588)
        draw_shadow_round_rect(base, mb, radius=10, fill=MAC_CARD, outline=MAC_BORDER, outline_width=1, shadow_offset=(0, 8), shadow_alpha=95)
        d = ImageDraw.Draw(base)
        items = ["Open", "Open With", "Get Info", "Compress", "Copy", "Share..."]
        iy = mb[1] + 16
        for it in items:
            if it == "Open":
                d.rounded_rectangle(menu_open, radius=6, fill=ACCENT_WARM)
                d.text((menu_open[0] + 18, iy + 5), it, font=font("bold", 18), fill=BG_DEEP)
            else:
                d.text((menu_open[0] + 18, iy + 5), it, font=font("sans", 18), fill=MAC_TEXT)
            iy += 38

    # Confirm Open dialog
    dlg_open = (1130, 500, 1265, 544)
    if lt >= dur * 0.56:
        dim = Image.new("RGBA", base.size, (0, 0, 0, 115))
        base.alpha_composite(dim)
        db = (680, 290, 1300, 574)
        draw_shadow_round_rect(base, db, radius=16, fill=MAC_CARD, outline=MAC_BORDER, outline_width=2)
        d = ImageDraw.Draw(base)
        draw_shield_icon(d, 742, 360, 30, fill=ACCENT_WARM, inner=MAC_CARD)
        d.text((800, 330), "macOS cannot verify the developer", font=font("bold", 22), fill=MAC_TEXT)
        d.text((800, 370), f'Are you sure you want to open "Toys-{VERSION}.pkg"?', font=font("sans", 18), fill=MAC_TEXT_MUTED)
        d.text((800, 404), "Choosing Open allows this installer once.", font=font("sans", 17), fill=MAC_TEXT_MUTED)
        d.rounded_rectangle((978, 500, 1114, 544), radius=8, fill=MAC_WIN_BG, outline=MAC_BORDER, width=1)
        draw_centered_text(d, (978, 500, 1114, 544), "Cancel", font("sans", 17), MAC_TEXT)
        d.rounded_rectangle(dlg_open, radius=8, fill=ACCENT_WARM)
        draw_centered_text(d, dlg_open, "Open", font("bold", 17), BG_DEEP)

    p_pkg = (pkg_x + 60, pkg_y + 52)
    p_mopen = (845, 382)
    p_dopen = ((dlg_open[0] + dlg_open[2]) / 2, (dlg_open[1] + dlg_open[3]) / 2)
    if lt < dur * 0.25:
        t = ease_in_out(lt / (dur * 0.20))
        cx, cy = lerp(p_pkg[0] - 120, p_pkg[0], t), lerp(p_pkg[1] + 90, p_pkg[1], t)
    elif lt < dur * 0.56:
        t = ease_in_out((lt - dur * 0.25) / (dur * 0.18))
        cx, cy = lerp(p_pkg[0], p_mopen[0], t), lerp(p_pkg[1], p_mopen[1], t)
    else:
        t = ease_in_out((lt - dur * 0.56) / (dur * 0.20))
        cx, cy = lerp(p_mopen[0], p_dopen[0], t), lerp(p_mopen[1], p_dopen[1], t)

    for click_t in (dur * 0.22, dur * 0.48, dur * 0.80):
        if click_t <= lt <= click_t + 0.72:
            draw_ripple(base, cx, cy, (lt - click_t) / 0.72)
    draw_cursor(base, cx, cy)
    draw_caption_bar(base, "Step 3", "macOS 11–14: Right-click the .pkg  →  Open  →  Open", progress=progress)


def render_mac_s4_customise(base: Image.Image, lt: float, dur: float, progress: float) -> None:
    draw_macos_chrome(base, active_app="Installer", active_dock=2)
    draw_context_pill(base, "Single bypass  ·  installer handles all 23 plug-ins")

    iw = (300, 158, 1620, 742)
    draw_mac_window_frame(base, iw, "Install TOYS")
    d = ImageDraw.Draw(base)

    # Sidebar steps
    d.rectangle((iw[0] + 1, iw[1] + 45, iw[0] + 290, iw[3] - 1), fill=MAC_SIDEBAR)
    d.line((iw[0] + 290, iw[1] + 45, iw[0] + 290, iw[3] - 1), fill=MAC_BORDER, width=1)
    steps = ["Introduction", "Destination Select", "Installation Type", "Installation", "Summary"]
    cur_idx = 2 if lt < dur * 0.62 else (3 if lt < dur * 0.86 else 4)
    sy = iw[1] + 88
    for i, s in enumerate(steps):
        if i < cur_idx:
            d.ellipse((iw[0] + 28, sy + 5, iw[0] + 42, sy + 19), fill=LED_OK)
            col = MAC_TEXT_MUTED
        elif i == cur_idx:
            d.ellipse((iw[0] + 28, sy + 5, iw[0] + 42, sy + 19), fill=ACCENT)
            col = MAC_TEXT
        else:
            d.ellipse((iw[0] + 28, sy + 5, iw[0] + 42, sy + 19), outline=MAC_BORDER, width=2)
            col = MAC_TEXT_MUTED
        d.text((iw[0] + 56, sy), s, font=font("bold" if i == cur_idx else "sans", 19), fill=col)
        sy += 52

    bx0, bx1 = iw[0] + 332, iw[2] - 46
    cust_btn = (bx0, iw[3] - 74, bx0 + 160, iw[3] - 28)
    inst_btn = (bx1 - 154, iw[3] - 74, bx1, iw[3] - 28)

    if lt < dur * 0.62:
        d.text((bx0, iw[1] + 74), "Custom Install on Macintosh HD", font=font("bold", 28), fill=MAC_TEXT)
        d.text((bx0, iw[1] + 114), "Untick any format you do not use. Quarantine flags are cleared automatically.", font=font("sans", 18), fill=MAC_TEXT_MUTED)
        rows = [
            ("Audio Unit  (23 plug-ins)", "/Library/Audio/Plug-Ins/Components/", "AU"),
            ("VST3  (23 plug-ins)", "/Library/Audio/Plug-Ins/VST3/Toys/", "VST3"),
            ("CLAP  (23 plug-ins)", "/Library/Audio/Plug-Ins/CLAP/Toys/", "CLAP"),
            ("User guide & licences", "/Library/Application Support/Toys/", "DOCS"),
        ]
        ry = iw[1] + 168
        for title, path, badge in rows:
            d.rounded_rectangle((bx0, ry, bx1, ry + 70), radius=10, fill=MAC_CARD, outline=MAC_BORDER, width=1)
            draw_checkbox(d, bx0 + 20, ry + 23, 24, checked=True, accent=ACCENT_WARM)
            d.text((bx0 + 60, ry + 12), title, font=font("bold", 19), fill=MAC_TEXT)
            d.text((bx0 + 60, ry + 39), path, font=font("mono", 15), fill=MAC_TEXT_MUTED)
            d.rounded_rectangle((bx1 - 92, ry + 20, bx1 - 22, ry + 50), radius=5, fill=BG_PANEL)
            draw_centered_text(d, (bx1 - 92, ry + 20, bx1 - 22, ry + 50), badge, font("mono_bold", 14), ACCENT_WARM)
            ry += 84
        d.rounded_rectangle(cust_btn, radius=8, fill=(235, 224, 200), outline=ACCENT_WARM, width=2)
        draw_centered_text(d, cust_btn, "Customise", font("bold", 17), MAC_TEXT)
        d.rounded_rectangle(inst_btn, radius=8, fill=ACCENT)
        draw_centered_text(d, inst_btn, "Install", font("bold", 18), INK_PRIMARY)
    elif lt < dur * 0.86:
        d.text((bx0, iw[1] + 130), "Installing TOYS...", font=font("bold", 30), fill=MAC_TEXT)
        p = ease_out_cubic((lt - dur * 0.62) / (dur * 0.22))
        bar = (bx0, iw[1] + 220, bx1, iw[1] + 250)
        d.rounded_rectangle(bar, radius=10, fill=(214, 208, 196))
        fw_bar = max(18, int((bar[2] - bar[0]) * p))
        d.rounded_rectangle((bar[0], bar[1], bar[0] + fw_bar, bar[3]), radius=10, fill=ACCENT_WARM)
        status = "Running package scripts  ·  xattr -cr  ·  AudioComponentRegistrar" if p > 0.55 else "Writing AU, VST3, CLAP bundles & User guide.html..."
        d.text((bx0, iw[1] + 276), status, font=font("mono", 17), fill=MAC_TEXT_MUTED)
    else:
        d.ellipse((bx0 + 380, iw[1] + 150, bx0 + 480, iw[1] + 250), fill=LED_OK)
        draw_check(d, bx0 + 430, iw[1] + 200, 56, BG_DEEP, width=8)
        draw_centered_text(d, (bx0, iw[1] + 274, bx1, iw[1] + 324), "The installation was successful.", font("bold", 32), MAC_TEXT)
        draw_centered_text(d, (bx0, iw[1] + 332, bx1, iw[1] + 372), "23 AU  ·  23 VST3  ·  23 CLAP  ·  User guide.html installed.", font("sans", 20), MAC_TEXT_MUTED)
        d.rounded_rectangle(inst_btn, radius=8, fill=BG_PANEL)
        draw_centered_text(d, inst_btn, "Close", font("bold", 18), INK_PRIMARY)

    p_cust = ((cust_btn[0] + cust_btn[2]) / 2, (cust_btn[1] + cust_btn[3]) / 2)
    p_inst = ((inst_btn[0] + inst_btn[2]) / 2, (inst_btn[1] + inst_btn[3]) / 2)
    if lt < dur * 0.30:
        t = ease_in_out(lt / (dur * 0.22))
        cx, cy = lerp(p_cust[0] + 140, p_cust[0], t), lerp(p_cust[1] - 120, p_cust[1], t)
    elif lt < dur * 0.62:
        t = ease_in_out((lt - dur * 0.30) / (dur * 0.22))
        cx, cy = lerp(p_cust[0], p_inst[0], t), lerp(p_cust[1], p_inst[1], t)
    else:
        cx, cy = p_inst
    for click_t in (dur * 0.24, dur * 0.56):
        if click_t <= lt <= click_t + 0.72:
            draw_ripple(base, cx, cy, (lt - click_t) / 0.72)
    draw_cursor(base, cx, cy)
    draw_caption_bar(base, "Step 4", "Customise formats (AU / VST3 / CLAP / User guide), then Install", progress=progress)


def render_mac_s5_logic(base: Image.Image, lt: float, dur: float, progress: float) -> None:
    draw_macos_chrome(base, active_app="Logic Pro", active_dock=3)
    draw_context_pill(base, "Logic Pro  ·  Settings > Plug-in Manager")

    lw = (200, 152, 1720, 740)
    draw_shadow_round_rect(base, lw, radius=14, fill=(32, 34, 38), outline=(78, 74, 68), outline_width=2)
    d = ImageDraw.Draw(base)
    d.rounded_rectangle((lw[0], lw[1], lw[2], lw[1] + 46), radius=14, fill=(22, 24, 28))
    d.rectangle((lw[0], lw[1] + 28, lw[2], lw[1] + 46), fill=(22, 24, 28))
    for i, col in enumerate((ACCENT, ACCENT_WARM, LED_OK)):
        cx = lw[0] + 24 + i * 22
        d.ellipse((cx - 6, lw[1] + 16, cx + 6, lw[1] + 28), fill=col)
    draw_centered_text(d, (lw[0], lw[1], lw[2], lw[1] + 46), "Plug-in Manager — Audio Units > Toys", font("bold", 18), INK_PRIMARY)

    # Left tree
    d.rectangle((lw[0] + 1, lw[1] + 47, lw[0] + 320, lw[3] - 78), fill=(25, 27, 30))
    d.line((lw[0] + 320, lw[1] + 47, lw[0] + 320, lw[3] - 78), fill=(62, 58, 52), width=1)
    tree = [("Show All", 0), ("Apple", 0), ("Audio Units", 0), ("Toys  (23)", 1)]
    ty = lw[1] + 82
    for name, indent in tree:
        if "Toys" in name:
            d.rounded_rectangle((lw[0] + 18, ty - 8, lw[0] + 300, ty + 34), radius=7, fill=ACCENT_WARM)
            d.text((lw[0] + 46 + indent * 16, ty + 2), name, font=font("bold", 19), fill=BG_DEEP)
        else:
            d.text((lw[0] + 32 + indent * 16, ty + 2), name, font=font("sans", 19), fill=INK_SECONDARY)
        ty += 48

    # Right table
    tx0, tx1 = lw[0] + 344, lw[2] - 28
    d.text((tx0 + 18, lw[1] + 68), "Manufacturer", font=font("bold", 16), fill=INK_MUTED)
    d.text((tx0 + 210, lw[1] + 68), "Name", font=font("bold", 16), fill=INK_MUTED)
    d.text((tx0 + 560, lw[1] + 68), "Format", font=font("bold", 16), fill=INK_MUTED)
    d.text((tx0 + 740, lw[1] + 68), "Compatibility", font=font("bold", 16), fill=INK_MUTED)
    d.text((tx0 + 990, lw[1] + 68), "Use", font=font("bold", 16), fill=INK_MUTED)
    d.line((tx0, lw[1] + 98, tx1, lw[1] + 98), fill=(66, 62, 56), width=1)

    plugins = [
        "Guillotine", "Gremlin Deluxe", "EchoKid", "UltraPlate",
        "NebulaBlender", "AlterKid", "Klang-Q", "ToyBox Rack",
    ]
    ry = lw[1] + 114
    scanning = dur * 0.62 <= lt <= dur * 0.85
    for idx, pname in enumerate(plugins):
        sel = idx in (0, 7)
        if sel:
            d.rounded_rectangle((tx0, ry - 4, tx1, ry + 40), radius=6, fill=(52, 48, 42))
        d.text((tx0 + 18, ry + 8), "Toys", font=font("sans", 18), fill=INK_SECONDARY)
        d.text((tx0 + 210, ry + 8), pname, font=font("bold", 18), fill=INK_PRIMARY)
        d.text((tx0 + 560, ry + 8), "AU", font=font("mono", 17), fill=ACCENT_WARM)
        st = "rescanning..." if (scanning and sel) else "successfully validated"
        sc = ACCENT_WARM if (scanning and sel) else LED_OK
        d.text((tx0 + 740, ry + 8), st, font=font("sans", 17), fill=sc)
        draw_checkbox(d, tx0 + 994, ry + 7, 22, checked=True, accent=LED_OK)
        ry += 48

    # Bottom footer with Reset & Rescan Selection
    fy = lw[3] - 78
    d.line((lw[0] + 1, fy, lw[2] - 1, fy), fill=(64, 60, 54), width=1)
    d.text((lw[0] + 28, fy + 26), "Update tip: run a newer installer over this one, then rescan Toys here.", font=font("sans", 18), fill=INK_SECONDARY)
    rr_btn = (lw[2] - 320, fy + 16, lw[2] - 28, fy + 62)
    d.rounded_rectangle(rr_btn, radius=8, fill=ACCENT, outline=ACCENT_WARM, width=2)
    draw_centered_text(d, rr_btn, "Reset & Rescan Selection", font("bold", 18), INK_PRIMARY)

    p_rr = ((rr_btn[0] + rr_btn[2]) / 2, (rr_btn[1] + rr_btn[3]) / 2)
    t = ease_in_out(min(1.0, lt / (dur * 0.44)))
    cx, cy = lerp(tx0 + 260, p_rr[0], t), lerp(lw[1] + 220, p_rr[1], t)
    if dur * 0.56 <= lt <= dur * 0.56 + 0.78:
        draw_ripple(base, p_rr[0], p_rr[1], (lt - dur * 0.56) / 0.78)
    draw_cursor(base, cx, cy, clicking=dur * 0.56 <= lt <= dur * 0.56 + 0.14)
    draw_caption_bar(base, "Step 5", "Logic Pro: Audio Units > Toys  ·  Reset & Rescan Selection for updates", progress=progress)


# ---------------------------------------------------------------------------
# Windows Mocked UI Helpers & Scenes
# ---------------------------------------------------------------------------

def draw_windows_chrome(base: Image.Image) -> None:
    d = ImageDraw.Draw(base)
    ty0 = HEIGHT - 50
    d.rectangle((0, ty0, WIDTH, HEIGHT), fill=(20, 22, 26))
    d.line((0, ty0, WIDTH, ty0), fill=(58, 56, 52), width=1)
    # Minimal left-aligned Windows tiles icon + right clock (keeps center clear for caption plate)
    cx = 36
    for r in range(2):
        for c in range(2):
            d.rectangle((cx + c * 11, ty0 + 14 + r * 11, cx + c * 11 + 9, ty0 + 14 + r * 11 + 9), fill=ACCENT_WARM)
    d.rounded_rectangle((cx + 38, ty0 + 13, cx + 62, ty0 + 37), radius=5, fill=BG_PANEL_ELEV, outline=INK_MUTED, width=1)
    d.rounded_rectangle((cx + 74, ty0 + 13, cx + 98, ty0 + 37), radius=5, fill=ACCENT)
    clk = "19:30  ·  Win 10 / 11"
    cw = text_size(d, clk, font("sans", 15))[0]
    d.text((WIDTH - cw - 28, ty0 + 16), clk, font=font("sans", 15), fill=INK_MUTED)


def render_win_s1_extract(base: Image.Image, lt: float, dur: float, progress: float) -> None:
    draw_windows_chrome(base)
    draw_context_pill(base, "Windows 10 or 11  ·  64-bit x64")

    ew = (170, 150, 1750, 742)
    draw_shadow_round_rect(base, ew, radius=12, fill=WIN_LIGHT_BG, outline=(146, 140, 130), outline_width=2)
    d = ImageDraw.Draw(base)
    # Title bar
    d.rounded_rectangle((ew[0], ew[1], ew[2], ew[1] + 48), radius=12, fill=WIN_LIGHT_BAR)
    d.rectangle((ew[0], ew[1] + 28, ew[2], ew[1] + 48), fill=WIN_LIGHT_BAR)
    d.text((ew[0] + 24, ew[1] + 13), "Downloads — File Explorer", font=font("bold", 18), fill=WIN_TEXT)

    # Ribbon bar with Extract All button
    ry0 = ew[1] + 48
    d.rectangle((ew[0] + 1, ry0, ew[2] - 1, ry0 + 60), fill=(234, 231, 224))
    d.line((ew[0], ry0 + 60, ew[2], ry0 + 60), fill=MAC_BORDER, width=1)
    ext_btn = (ew[0] + 24, ry0 + 10, ew[0] + 214, ry0 + 50)
    d.rounded_rectangle(ext_btn, radius=7, fill=ACCENT_WARM, outline=(156, 98, 32), width=2)
    draw_centered_text(d, ext_btn, "Extract All", font("bold", 18), BG_DEEP)
    d.text((ew[0] + 242, ry0 + 20), "Always extract the zip before running Setup.exe", font=font("sans", 17), fill=WIN_MUTED)

    # Zip row
    zy = ry0 + 96
    d.rounded_rectangle((ew[0] + 28, zy - 10, ew[0] + 920, zy + 88), radius=10, fill=(235, 224, 200), outline=ACCENT_WARM, width=2)
    draw_zip_icon(d, ew[0] + 48, zy, 58, 72)
    d.text((ew[0] + 128, zy + 12), f"Toys-{VERSION}-build-{EXAMPLE_BUILD}-Windows.zip", font=font("bold", 21), fill=WIN_TEXT)
    d.text((ew[0] + 128, zy + 46), "Compressed (zipped) Folder  ·  Right-click or click Extract All", font=font("sans", 16), fill=WIN_MUTED)

    # Extracted contents panel (appears after clicking Extract All)
    setup_pos = (ew[0] + 260, zy + 186)
    if lt >= dur * 0.42:
        pbox = (ew[0] + 28, zy + 124, ew[2] - 28, ew[3] - 28)
        d.rounded_rectangle(pbox, radius=10, fill=(250, 248, 244), outline=ACCENT_WARM, width=2)
        d.text((pbox[0] + 24, pbox[1] + 16), f"Extracted folder: Downloads\\Toys-{VERSION}-build-{EXAMPLE_BUILD}-Windows\\", font=font("mono_bold", 17), fill=WIN_TEXT)
        # Setup.exe
        sy = pbox[1] + 68
        d.rounded_rectangle((pbox[0] + 20, sy - 6, pbox[0] + 660, sy + 88), radius=9, fill=(242, 232, 214), outline=ACCENT, width=2)
        draw_pkg_icon(d, pbox[0] + 38, sy + 2, 68, 76)
        d.text((pbox[0] + 126, sy + 14), "Setup.exe", font=font("bold", 23), fill=WIN_TEXT)
        d.text((pbox[0] + 126, sy + 48), "Double-click to install VST3 + CLAP (23 plug-ins)", font=font("sans", 16), fill=WIN_MUTED)
        setup_pos = (pbox[0] + 230, sy + 42)

        # Read first & video
        draw_doc_icon(d, pbox[0] + 720, sy + 6, 54, 68, "TXT")
        d.text((pbox[0] + 792, sy + 16), "Install TOYS - read first.txt", font=font("sans", 18), fill=WIN_TEXT)
        d.text((pbox[0] + 792, sy + 44), "Written instructions", font=font("sans", 15), fill=WIN_MUTED)

        vy = sy + 114
        draw_doc_icon(d, pbox[0] + 720, vy + 6, 54, 68, "MP4")
        d.text((pbox[0] + 792, vy + 16), "Install TOYS - video walkthrough.mp4", font=font("sans", 18), fill=WIN_TEXT)
        d.text((pbox[0] + 792, vy + 44), "Offline walkthrough", font=font("sans", 15), fill=WIN_MUTED)

    p_ext = ((ext_btn[0] + ext_btn[2]) / 2, (ext_btn[1] + ext_btn[3]) / 2)
    if lt < dur * 0.42:
        t = ease_in_out(lt / (dur * 0.25))
        cx, cy = lerp(p_ext[0] + 220, p_ext[0], t), lerp(p_ext[1] + 170, p_ext[1], t)
    else:
        t = ease_in_out((lt - dur * 0.42) / (dur * 0.28))
        cx, cy = lerp(p_ext[0], setup_pos[0], t), lerp(p_ext[1], setup_pos[1], t)

    for click_t in (dur * 0.30, dur * 0.78):
        if click_t <= lt <= click_t + 0.72:
            draw_ripple(base, cx, cy, (lt - click_t) / 0.72)
    draw_cursor(base, cx, cy)
    draw_caption_bar(base, "Step 1", "Click Extract All, open the new folder, then run Setup.exe", progress=progress)


def render_win_s2_smartscreen(base: Image.Image, lt: float, dur: float, progress: float) -> None:
    draw_windows_chrome(base)
    draw_context_pill(base, "Windows Defender SmartScreen  (unsigned beta)")

    sb = (430, 178, 1490, 718)
    draw_shadow_round_rect(base, sb, radius=10, fill=WIN_BLUE, outline=(120, 160, 198), outline_width=1)
    d = ImageDraw.Draw(base)
    d.text((sb[0] + 64, sb[1] + 68), "Windows protected your PC", font=font("bold", 42), fill=INK_PRIMARY)
    lines = wrap_text(
        d,
        "Microsoft Defender SmartScreen prevented an unrecognised app from starting. Running this app might put your PC at risk.",
        font("sans", 22),
        900,
    )
    ly = sb[1] + 144
    for line in lines:
        d.text((sb[0] + 64, ly), line, font=font("sans", 22), fill=(230, 236, 244))
        ly += 34

    expanded = lt >= dur * 0.42
    mi_box = (sb[0] + 64, ly + 18, sb[0] + 186, ly + 52)
    if not expanded:
        d.text((mi_box[0], mi_box[1]), "More info", font=font("bold", 21), fill=INK_PRIMARY)
        d.line((mi_box[0], mi_box[1] + 28, mi_box[0] + 100, mi_box[1] + 28), fill=INK_PRIMARY, width=2)
    else:
        d.text((sb[0] + 64, ly + 22), "App:  Setup.exe   (TOYS private beta)", font=font("bold", 21), fill=INK_PRIMARY)
        d.text((sb[0] + 64, ly + 58), "Publisher:  Unknown publisher   (expected until code-signed)", font=font("sans", 20), fill=(224, 230, 238))

    run_btn = (sb[2] - 398, sb[3] - 96, sb[2] - 230, sb[3] - 46)
    dont_btn = (sb[2] - 212, sb[3] - 96, sb[2] - 58, sb[3] - 46)
    if expanded:
        d.rounded_rectangle(run_btn, radius=4, fill=WIN_BLUE_DARK, outline=ACCENT_WARM, width=3)
        draw_centered_text(d, run_btn, "Run anyway", font("bold", 19), INK_PRIMARY)
    d.rounded_rectangle(dont_btn, radius=4, fill=(232, 234, 238))
    draw_centered_text(d, dont_btn, "Don't run", font("bold", 18), WIN_TEXT)

    p_mi = (mi_box[0] + 48, mi_box[1] + 14)
    p_run = ((run_btn[0] + run_btn[2]) / 2, (run_btn[1] + run_btn[3]) / 2)
    if lt < dur * 0.42:
        t = ease_in_out(lt / (dur * 0.25))
        cx, cy = lerp(p_mi[0] + 240, p_mi[0], t), lerp(p_mi[1] + 130, p_mi[1], t)
    else:
        t = ease_in_out((lt - dur * 0.42) / (dur * 0.24))
        cx, cy = lerp(p_mi[0], p_run[0], t), lerp(p_mi[1], p_run[1], t)
    for click_t in (dur * 0.34, dur * 0.78):
        if click_t <= lt <= click_t + 0.72:
            draw_ripple(base, cx, cy, (lt - click_t) / 0.72, color=ACCENT_WARM)
    draw_cursor(base, cx, cy)
    draw_caption_bar(base, "Step 2", "SmartScreen warning: click More info  →  Run anyway", progress=progress)


def render_win_s3_uac(base: Image.Image, lt: float, dur: float, progress: float) -> None:
    draw_windows_chrome(base)
    draw_context_pill(base, "User Account Control  &  Smart App Control note")

    ub = (560, 154, 1360, 560)
    draw_shadow_round_rect(base, ub, radius=10, fill=WIN_LIGHT_BG, outline=ACCENT_WARM, outline_width=2)
    d = ImageDraw.Draw(base)
    d.rounded_rectangle((ub[0], ub[1], ub[2], ub[1] + 84), radius=10, fill=ACCENT_WARM)
    d.rectangle((ub[0], ub[1] + 40, ub[2], ub[1] + 84), fill=ACCENT_WARM)
    d.text((ub[0] + 32, ub[1] + 24), "User Account Control", font=font("bold", 24), fill=BG_DEEP)

    d.text((ub[0] + 36, ub[1] + 114), "Do you want to allow this app from an unknown publisher", font=font("bold", 22), fill=WIN_TEXT)
    d.text((ub[0] + 36, ub[1] + 148), "to make changes to your device?", font=font("bold", 22), fill=WIN_TEXT)
    d.rounded_rectangle((ub[0] + 36, ub[1] + 206, ub[2] - 36, ub[1] + 286), radius=8, fill=(228, 224, 216))
    draw_pkg_icon(d, ub[0] + 54, ub[1] + 218, 52, 56)
    d.text((ub[0] + 126, ub[1] + 220), "Setup.exe   —   TOYS Installer", font=font("bold", 21), fill=WIN_TEXT)
    d.text((ub[0] + 126, ub[1] + 252), "Verified publisher: Unknown  (expected for private beta)", font=font("sans", 16), fill=WIN_MUTED)

    yes_btn = (ub[0] + 36, ub[3] - 78, ub[0] + 382, ub[3] - 28)
    no_btn = (ub[0] + 418, ub[3] - 78, ub[2] - 36, ub[3] - 28)
    d.rounded_rectangle(yes_btn, radius=6, fill=ACCENT, outline=ACCENT, width=2)
    draw_centered_text(d, yes_btn, "Yes", font("bold", 20), INK_PRIMARY)
    d.rounded_rectangle(no_btn, radius=6, fill=(216, 212, 204))
    draw_centered_text(d, no_btn, "No", font("bold", 19), WIN_TEXT)

    # Smart App Control note card below UAC
    nc = (380, 604, 1540, 742)
    draw_shadow_round_rect(base, nc, radius=12, fill=BG_PANEL, outline=ACCENT_WARM, outline_width=2)
    d = ImageDraw.Draw(base)
    draw_shield_icon(d, nc[0] + 52, nc[1] + 69, 28, fill=ACCENT_WARM, inner=BG_PANEL)
    d.text((nc[0] + 100, nc[1] + 22), "Windows 11 Smart App Control note", font=font("bold", 22), fill=ACCENT_WARM)
    d.text((nc[0] + 100, nc[1] + 58), "If Windows says Smart App Control blocked Setup.exe, there isn't a bypass for unsigned software yet.", font=font("sans", 19), fill=INK_PRIMARY)
    d.text((nc[0] + 100, nc[1] + 88), "Please reply to the beta email and let Simon know.", font=font("sans", 19), fill=INK_SECONDARY)

    p_yes = ((yes_btn[0] + yes_btn[2]) / 2, (yes_btn[1] + yes_btn[3]) / 2)
    t = ease_in_out(min(1.0, lt / (dur * 0.28)))
    cx, cy = lerp(p_yes[0] + 200, p_yes[0], t), lerp(p_yes[1] - 110, p_yes[1], t)
    if dur * 0.36 <= lt <= dur * 0.36 + 0.72:
        draw_ripple(base, p_yes[0], p_yes[1], (lt - dur * 0.36) / 0.72)
    draw_cursor(base, cx, cy)
    draw_caption_bar(base, "Step 3", "Click Yes on UAC  ·  Reply if Smart App Control blocks it", progress=progress)


def render_win_s4_setup(base: Image.Image, lt: float, dur: float, progress: float) -> None:
    draw_windows_chrome(base)
    draw_context_pill(base, "Inno Setup 6  ·  VST3 & CLAP plug-ins")

    wb = (320, 154, 1600, 742)
    draw_shadow_round_rect(base, wb, radius=10, fill=WIN_LIGHT_BG, outline=(140, 134, 122), outline_width=2)
    d = ImageDraw.Draw(base)
    d.rounded_rectangle((wb[0], wb[1], wb[2], wb[1] + 84), radius=10, fill=BG_PANEL)
    d.rectangle((wb[0], wb[1] + 44, wb[2], wb[1] + 84), fill=BG_PANEL)
    d.rounded_rectangle((wb[0] + 28, wb[1] + 22, wb[0] + 38, wb[1] + 62), radius=3, fill=ACCENT)
    d.text((wb[0] + 54, wb[1] + 18), "Setup — TOYS", font=font("bold", 26), fill=INK_PRIMARY)
    phase_title = "Select Components" if lt < dur * 0.48 else ("Installing..." if lt < dur * 0.80 else "Completing the TOYS Setup Wizard")
    d.text((wb[0] + 54, wb[1] + 50), phase_title, font=font("sans", 18), fill=ACCENT_WARM)

    bx0, bx1 = wb[0] + 56, wb[2] - 56
    next_btn = (wb[2] - 320, wb[3] - 66, wb[2] - 170, wb[3] - 20)
    canc_btn = (wb[2] - 156, wb[3] - 66, wb[2] - 34, wb[3] - 20)
    d.line((wb[0], wb[3] - 84, wb[2], wb[3] - 84), fill=MAC_BORDER, width=1)

    if lt < dur * 0.48:
        d.text((bx0, wb[1] + 116), "Choose which plug-in formats to install (previous beta builds are cleared cleanly):", font=font("sans", 20), fill=WIN_TEXT)
        rows = [
            ("VST3 Plug-ins  (23 plug-ins)", "C:\\Program Files\\Common Files\\VST3\\Toys\\", True),
            ("CLAP Plug-ins  (23 plug-ins)", "C:\\Program Files\\Common Files\\CLAP\\Toys\\", True),
            ("User guide & licences  (always installed)", "C:\\Program Files\\Toys\\", True),
        ]
        ry = wb[1] + 178
        for title, path, chk in rows:
            d.rounded_rectangle((bx0, ry, bx1, ry + 84), radius=9, fill=MAC_CARD, outline=MAC_BORDER, width=1)
            draw_checkbox(d, bx0 + 24, ry + 30, 24, checked=chk, accent=ACCENT_WARM)
            d.text((bx0 + 68, ry + 16), title, font=font("bold", 21), fill=WIN_TEXT)
            d.text((bx0 + 68, ry + 48), path, font=font("mono", 16), fill=WIN_MUTED)
            ry += 102
        d.rounded_rectangle(next_btn, radius=6, fill=ACCENT)
        draw_centered_text(d, next_btn, "Install", font("bold", 18), INK_PRIMARY)
        d.rounded_rectangle(canc_btn, radius=6, fill=(216, 212, 204))
        draw_centered_text(d, canc_btn, "Cancel", font("sans", 17), WIN_TEXT)
    elif lt < dur * 0.80:
        d.text((bx0, wb[1] + 164), "Installing TOYS plug-ins and documentation...", font=font("bold", 26), fill=WIN_TEXT)
        p = ease_out_cubic((lt - dur * 0.48) / (dur * 0.30))
        bar = (bx0, wb[1] + 246, bx1, wb[1] + 282)
        d.rounded_rectangle(bar, radius=8, fill=(214, 208, 196))
        d.rounded_rectangle((bar[0], bar[1], bar[0] + max(18, int((bar[2] - bar[0]) * p)), bar[3]), radius=8, fill=ACCENT_WARM)
        fname = "ToyBox Rack.vst3  /  ToyBox Rack.clap" if p > 0.6 else "Guillotine.vst3  /  EchoKid.clap  /  UltraPlate..."
        d.text((bx0, wb[1] + 306), f"Copying: {fname}", font=font("mono", 17), fill=WIN_MUTED)
        d.rounded_rectangle(next_btn, radius=6, fill=(196, 190, 178))
        draw_centered_text(d, next_btn, "Next", font("sans", 17), WIN_MUTED)
        d.rounded_rectangle(canc_btn, radius=6, fill=(216, 212, 204))
        draw_centered_text(d, canc_btn, "Cancel", font("sans", 17), WIN_TEXT)
    else:
        d.ellipse((bx0 + 488, wb[1] + 148, bx0 + 584, wb[1] + 244), fill=LED_OK)
        draw_check(d, bx0 + 536, wb[1] + 196, 54, BG_DEEP, width=8)
        draw_centered_text(d, (bx0, wb[1] + 270, bx1, wb[1] + 320), "TOYS is installed.", font("bold", 34), WIN_TEXT)
        draw_centered_text(d, (bx0, wb[1] + 332, bx1, wb[1] + 372), "Start Menu shortcuts added: TOYS user guide, Third-party licences, Uninstall TOYS.", font("sans", 19), WIN_MUTED)
        d.rounded_rectangle(next_btn, radius=6, fill=ACCENT)
        draw_centered_text(d, next_btn, "Finish", font("bold", 18), INK_PRIMARY)
        d.rounded_rectangle(canc_btn, radius=6, fill=(216, 212, 204))
        draw_centered_text(d, canc_btn, "Close", font("sans", 17), WIN_TEXT)

    p_next = ((next_btn[0] + next_btn[2]) / 2, (next_btn[1] + next_btn[3]) / 2)
    t = ease_in_out(min(1.0, lt / (dur * 0.30)))
    cx, cy = lerp(p_next[0] - 260, p_next[0], t), lerp(p_next[1] - 180, p_next[1], t)
    for click_t in (dur * 0.42, dur * 0.90):
        if click_t <= lt <= click_t + 0.72:
            draw_ripple(base, p_next[0], p_next[1], (lt - click_t) / 0.72)
    draw_cursor(base, cx, cy)
    draw_caption_bar(base, "Step 4", "Choose VST3 / CLAP, click Install, then Finish", progress=progress)


def render_win_s5_rescan(base: Image.Image, lt: float, dur: float, progress: float) -> None:
    draw_windows_chrome(base)
    draw_context_pill(base, "Restart your DAW or run a plug-in rescan")

    dw = (220, 152, 1700, 740)
    draw_shadow_round_rect(base, dw, radius=12, fill=(26, 28, 32), outline=(74, 70, 64), outline_width=2)
    d = ImageDraw.Draw(base)
    d.rounded_rectangle((dw[0], dw[1], dw[2], dw[1] + 52), radius=12, fill=BG_RECESS)
    d.rectangle((dw[0], dw[1] + 32, dw[2], dw[1] + 52), fill=BG_RECESS)
    d.text((dw[0] + 28, dw[1] + 14), "DAW Preferences  ·  Plug-in Locations (Ableton / Reaper / Bitwig / FL Studio)", font=font("bold", 19), fill=INK_PRIMARY)

    px0, px1 = dw[0] + 40, dw[2] - 40
    scan_btn = (px1 - 240, dw[1] + 82, px1, dw[1] + 132)
    d.rounded_rectangle((px0, dw[1] + 82, px1 - 264, dw[1] + 132), radius=8, fill=BG_PANEL, outline=(66, 62, 56), width=1)
    d.text((px0 + 20, dw[1] + 97), "C:\\Program Files\\Common Files\\VST3\\Toys\\   +   CLAP\\Toys\\", font=font("mono", 17), fill=ACCENT_WARM)
    d.rounded_rectangle(scan_btn, radius=8, fill=ACCENT)
    draw_centered_text(d, scan_btn, "Rescan Plug-ins", font("bold", 18), INK_PRIMARY)

    cols = [
        ("DISTORTION / DYN", ["Guillotine", "GlowTube", "PocketGlow", "Gremlin Deluxe", "Gremlin"]),
        ("DELAY / REVERB", ["EchoKid", "EchoKid Jr", "TimeWarp 93", "PrismGrain", "UltraPlate"]),
        ("MOD / PITCH / RACK", ["AlterKid", "FreakFilter 1", "PhaseQueen", "Klang-Q", "ToyBox Rack"]),
    ]
    cw = (px1 - px0 - 48) // 3
    for i, (hdr, items) in enumerate(cols):
        cx0 = px0 + i * (cw + 24)
        cy0 = dw[1] + 168
        d.rounded_rectangle((cx0, cy0, cx0 + cw, cy0 + 340), radius=10, fill=BG_PANEL, outline=(58, 56, 52), width=1)
        d.text((cx0 + 22, cy0 + 18), hdr, font=font("bold", 15), fill=INK_MUTED)
        iy = cy0 + 58
        for name in items:
            ready = lt >= dur * (0.28 + 0.06 * i)
            d.ellipse((cx0 + 22, iy + 8, cx0 + 32, iy + 18), fill=LED_OK if ready else ACCENT_WARM)
            d.text((cx0 + 46, iy), name, font=font("bold", 19), fill=INK_PRIMARY)
            d.text((cx0 + cw - 110, iy + 2), "VST3 · CLAP", font=font("mono", 13), fill=INK_MUTED)
            iy += 54

    d.text((px0, dw[3] - 48), "Updates: run the newer Setup.exe over this one.  Uninstall anytime from Settings > Apps.", font=font("sans", 18), fill=INK_SECONDARY)

    p_scan = ((scan_btn[0] + scan_btn[2]) / 2, (scan_btn[1] + scan_btn[3]) / 2)
    t = ease_in_out(min(1.0, lt / (dur * 0.25)))
    cx, cy = lerp(p_scan[0] - 240, p_scan[0], t), lerp(p_scan[1] + 160, p_scan[1], t)
    if dur * 0.28 <= lt <= dur * 0.28 + 0.72:
        draw_ripple(base, p_scan[0], p_scan[1], (lt - dur * 0.28) / 0.72)
    draw_cursor(base, cx, cy)
    draw_caption_bar(base, "Step 5", "Rescan plug-ins in your DAW — all 23 TOYS appear under Toys", progress=progress)


# ---------------------------------------------------------------------------
# Linux Mocked UI Helpers & Scenes (Zero Ubuntu Purple!)
# ---------------------------------------------------------------------------

def draw_linux_chrome(base: Image.Image) -> None:
    d = ImageDraw.Draw(base)
    d.rectangle((0, 0, WIDTH, 36), fill=(20, 22, 25))
    d.line((0, 36, WIDTH, 36), fill=(52, 50, 46), width=1)
    d.text((22, 9), "Activities", font=font("bold", 16), fill=INK_PRIMARY)
    rt = "Ubuntu 24.04+  ·  x86_64"
    rw = text_size(d, rt, font("mono", 15))[0]
    draw_centered_text(d, (0, 0, WIDTH, 36), "Tue 19:30", font("sans", 16), INK_SECONDARY)
    d.text((WIDTH - rw - 22, 9), rt, font=font("mono", 15), fill=ACCENT_WARM)


def draw_terminal_window(base: Image.Image, box: tuple[int, int, int, int], title: str) -> None:
    x0, y0, x1, y1 = box
    draw_shadow_round_rect(base, box, radius=12, fill=(14, 15, 18), outline=(74, 70, 64), outline_width=2)
    d = ImageDraw.Draw(base)
    d.rounded_rectangle((x0, y0, x1, y0 + 44), radius=12, fill=BG_PANEL)
    d.rectangle((x0, y0 + 28, x1, y0 + 44), fill=BG_PANEL)
    d.line((x0, y0 + 44, x1, y0 + 44), fill=(58, 55, 50), width=1)
    for i, col in enumerate((ACCENT, ACCENT_WARM, LED_OK)):
        cx = x0 + 22 + i * 22
        d.ellipse((cx - 6, y0 + 16, cx + 6, y0 + 28), fill=col)
    draw_centered_text(d, (x0, y0, x1, y0 + 44), title, font("mono_bold", 16), INK_SECONDARY)


def render_lin_s1_unzip(base: Image.Image, lt: float, dur: float, progress: float) -> None:
    draw_linux_chrome(base)
    draw_context_pill(base, "Ubuntu 24.04 or newer  ·  64-bit x86_64")

    fw = (200, 156, 1720, 742)
    draw_shadow_round_rect(base, fw, radius=12, fill=BG_PANEL, outline=(74, 70, 64), outline_width=2)
    d = ImageDraw.Draw(base)
    d.rounded_rectangle((fw[0], fw[1], fw[2], fw[1] + 50), radius=12, fill=BG_RECESS)
    d.rectangle((fw[0], fw[1] + 30, fw[2], fw[1] + 50), fill=BG_RECESS)
    d.text((fw[0] + 28, fw[1] + 14), "Files  ·  ~/Downloads", font=font("mono_bold", 18), fill=INK_PRIMARY)

    # Zip row
    zy = fw[1] + 84
    d.rounded_rectangle((fw[0] + 36, zy, fw[2] - 36, zy + 92), radius=10, fill=(44, 42, 38), outline=ACCENT_WARM, width=2)
    draw_zip_icon(d, fw[0] + 56, zy + 10, 56, 70)
    d.text((fw[0] + 134, zy + 18), f"Toys-{VERSION}-build-{EXAMPLE_BUILD}-Linux.zip", font=font("bold", 21), fill=INK_PRIMARY)
    d.text((fw[0] + 134, zy + 50), "Unzip in ~/Downloads to reveal the tarball and offline docs", font=font("sans", 16), fill=INK_SECONDARY)

    # Extracted items appear after click
    if lt >= dur * 0.36:
        items = [
            ("TAR", f"Toys-{VERSION}-build-{EXAMPLE_BUILD}-Linux-x64.tar.gz", "23 VST3 + 23 CLAP + install-linux.sh", ACCENT_WARM),
            ("HTML", "User guide.html", "Offline reference for all 23 plug-ins", LED_OK),
            ("TXT", "Third-party licences.txt", "AGPL-3.0 & dependency notices", INK_SECONDARY),
            ("TXT", "Install TOYS - read first.txt", "Quick written steps", INK_SECONDARY),
        ]
        iy = zy + 124
        for badge, name, desc, col in items:
            d.rounded_rectangle((fw[0] + 36, iy, fw[2] - 36, iy + 78), radius=9, fill=BG_RECESS, outline=(62, 58, 52), width=1)
            draw_doc_icon(d, fw[0] + 56, iy + 10, 48, 58, badge)
            d.text((fw[0] + 126, iy + 12), name, font=font("mono_bold", 19), fill=col if badge == "TAR" else INK_PRIMARY)
            d.text((fw[0] + 126, iy + 43), desc, font=font("sans", 16), fill=INK_MUTED)
            iy += 92

    p_zip = (fw[0] + 360, zy + 46)
    t = ease_in_out(min(1.0, lt / (dur * 0.25)))
    cx, cy = lerp(p_zip[0] + 240, p_zip[0], t), lerp(p_zip[1] + 140, p_zip[1], t)
    if dur * 0.32 <= lt <= dur * 0.32 + 0.72:
        draw_ripple(base, p_zip[0], p_zip[1], (lt - dur * 0.32) / 0.72)
    draw_cursor(base, cx, cy)
    draw_caption_bar(base, "Step 1", "Unzip the download in ~/Downloads (Ubuntu 24.04 or newer)", progress=progress)


def render_lin_s2_untar(base: Image.Image, lt: float, dur: float, progress: float) -> None:
    draw_linux_chrome(base)
    draw_context_pill(base, "Unpack Linux-x64.tar.gz  ·  Ubuntu 24.04 or newer")

    tw = (180, 160, 1740, 736)
    draw_terminal_window(base, tw, "Terminal — ~/Downloads")
    d = ImageDraw.Draw(base)
    fm = font("mono", 25)
    fmb = font("mono_bold", 25)

    lines = [
        (0.06, "cmd", "cd ~/Downloads"),
        (0.22, "cmd", f"tar -xzf Toys-{VERSION}-build-{EXAMPLE_BUILD}-Linux-x64.tar.gz"),
        (0.46, "cmd", f"cd Toys-{VERSION}-build-{EXAMPLE_BUILD}-Linux-x64"),
        (0.62, "cmd", "ls"),
        (0.70, "out", "CLAP/  VST3/  install-linux.sh  User guide.html  Third-party licences.txt"),
    ]
    ly = tw[1] + 92
    for start_frac, kind, txt in lines:
        if lt < dur * start_frac:
            continue
        elapsed = lt - dur * start_frac
        if kind == "cmd":
            shown = txt[: max(1, int(elapsed * 52))]
            d.text((tw[0] + 44, ly), "$", font=fmb, fill=ACCENT_WARM)
            d.text((tw[0] + 76, ly), shown, font=fm, fill=INK_PRIMARY)
            if len(shown) < len(txt):
                cw = text_size(d, shown, fm)[0]
                d.rectangle((tw[0] + 80 + cw, ly + 3, tw[0] + 94 + cw, ly + 28), fill=ACCENT)
        else:
            d.text((tw[0] + 44, ly + 10), txt, font=fmb, fill=LED_OK)
        ly += 70

    # Show subtle folder breakdown after ls
    if lt >= dur * 0.74:
        cards = [
            ("VST3/", "23 .vst3 bundles", ACCENT_WARM),
            ("CLAP/", "23 .clap plug-ins", ACCENT_TEAL),
            ("install-linux.sh", "Copies into ~/.vst3 & ~/.clap", LED_OK),
        ]
        cw = 450
        cx0 = tw[0] + 44
        cy0 = tw[3] - 166
        for name, sub, col in cards:
            d.rounded_rectangle((cx0, cy0, cx0 + cw, cy0 + 110), radius=10, fill=BG_PANEL, outline=col, width=2)
            d.text((cx0 + 24, cy0 + 22), name, font=font("mono_bold", 24), fill=col)
            d.text((cx0 + 24, cy0 + 60), sub, font=font("sans", 19), fill=INK_SECONDARY)
            cx0 += cw + 34

    draw_caption_bar(base, "Step 2", "Unpack Linux-x64.tar.gz inside ~/Downloads", progress=progress)


def render_lin_s3_install(base: Image.Image, lt: float, dur: float, progress: float) -> None:
    draw_linux_chrome(base)
    draw_context_pill(base, "Run ./install-linux.sh  —  or copy manually")

    tw = (130, 162, 1210, 738)
    draw_terminal_window(base, tw, "Terminal — install-linux.sh")
    d = ImageDraw.Draw(base)
    fm = font("mono", 23)
    fmb = font("mono_bold", 23)

    entries = [
        (0.05, "cmd", "chmod +x ./install-linux.sh"),
        (0.20, "cmd", "./install-linux.sh"),
        (0.42, "ok",  "==> Installed 23 VST3 -> ~/.vst3/Toys"),
        (0.56, "ok",  "==> Installed 23 CLAP -> ~/.clap/Toys"),
        (0.68, "dim", "    Restart Bitwig / Reaper / Ardour to rescan."),
    ]
    ly = tw[1] + 92
    for sf, kind, txt in entries:
        if lt < dur * sf:
            continue
        if kind == "cmd":
            shown = txt[: max(1, int((lt - dur * sf) * 48))]
            d.text((tw[0] + 38, ly), "$", font=fmb, fill=ACCENT_WARM)
            d.text((tw[0] + 66, ly), shown, font=fm, fill=INK_PRIMARY)
        elif kind == "ok":
            d.text((tw[0] + 38, ly), txt, font=fmb, fill=LED_OK)
        else:
            d.text((tw[0] + 38, ly), txt, font=fm, fill=INK_SECONDARY)
        ly += 66

    # Manual copy reference card (right)
    mc = (1256, 198, 1792, 696)
    draw_shadow_round_rect(base, mc, radius=12, fill=BG_PANEL, outline=ACCENT_WARM, outline_width=2)
    d = ImageDraw.Draw(base)
    d.text((mc[0] + 30, mc[1] + 30), "OR COPY MANUALLY", font=font("bold", 16), fill=ACCENT_WARM)
    d.text((mc[0] + 30, mc[1] + 64), "No root password needed", font=font("bold", 26), fill=INK_PRIMARY)
    d.text((mc[0] + 30, mc[1] + 108), "Copy the folders into your home plug-in directories:", font=font("sans", 18), fill=INK_SECONDARY)

    d.rounded_rectangle((mc[0] + 28, mc[1] + 162, mc[2] - 28, mc[1] + 266), radius=9, fill=BG_RECESS, outline=(66, 62, 56), width=1)
    d.text((mc[0] + 46, mc[1] + 180), "VST3 bundles (*.vst3)", font=font("bold", 18), fill=INK_PRIMARY)
    d.text((mc[0] + 46, mc[1] + 216), "-> ~/.vst3/Toys/", font=font("mono_bold", 20), fill=ACCENT_WARM)

    d.rounded_rectangle((mc[0] + 28, mc[1] + 288, mc[2] - 28, mc[1] + 392), radius=9, fill=BG_RECESS, outline=(66, 62, 56), width=1)
    d.text((mc[0] + 46, mc[1] + 306), "CLAP plug-ins (*.clap)", font=font("bold", 18), fill=INK_PRIMARY)
    d.text((mc[0] + 46, mc[1] + 342), "-> ~/.clap/Toys/", font=font("mono_bold", 20), fill=ACCENT_TEAL)

    d.text((mc[0] + 30, mc[1] + 422), "Requires Ubuntu 24.04 or newer (glibc 2.39+).", font=font("sans", 17), fill=INK_MUTED)

    draw_caption_bar(base, "Step 3", "Run ./install-linux.sh or copy to ~/.vst3/Toys/ and ~/.clap/Toys/", progress=progress)


def render_lin_s4_rescan(base: Image.Image, lt: float, dur: float, progress: float) -> None:
    draw_linux_chrome(base)
    draw_context_pill(base, "Bitwig Studio  ·  REAPER  ·  Ardour")

    dw = (220, 154, 1700, 740)
    draw_shadow_round_rect(base, dw, radius=12, fill=(24, 26, 30), outline=(74, 70, 64), outline_width=2)
    d = ImageDraw.Draw(base)
    d.rounded_rectangle((dw[0], dw[1], dw[2], dw[1] + 52), radius=12, fill=BG_RECESS)
    d.rectangle((dw[0], dw[1] + 32, dw[2], dw[1] + 52), fill=BG_RECESS)
    d.text((dw[0] + 28, dw[1] + 15), "DAW Plug-in Browser  ·  VST3 & CLAP", font=font("bold", 19), fill=INK_PRIMARY)

    px0, px1 = dw[0] + 40, dw[2] - 40
    scan_btn = (px1 - 240, dw[1] + 82, px1, dw[1] + 132)
    d.rounded_rectangle((px0, dw[1] + 82, px1 - 264, dw[1] + 132), radius=8, fill=BG_PANEL, outline=(66, 62, 56), width=1)
    d.text((px0 + 20, dw[1] + 97), "~/.vst3/Toys/   +   ~/.clap/Toys/", font=font("mono", 18), fill=ACCENT_WARM)
    d.rounded_rectangle(scan_btn, radius=8, fill=ACCENT)
    draw_centered_text(d, scan_btn, "Rescan Plug-ins", font("bold", 18), INK_PRIMARY)

    found = [
        ("Guillotine", "VST3 · CLAP"), ("Gremlin Deluxe", "VST3 · CLAP"), ("EchoKid", "VST3 · CLAP"),
        ("UltraPlate", "VST3 · CLAP"), ("AlterKid", "VST3 · CLAP"), ("FreakFilter 1", "VST3 · CLAP"),
        ("PhaseQueen", "VST3 · CLAP"), ("Klang-Q", "VST3 · CLAP"), ("ToyBox Rack", "VST3 · CLAP"),
    ]
    cw = (px1 - px0 - 40) // 3
    for idx, (name, fmt) in enumerate(found):
        col = idx % 3
        row = idx // 3
        cx0 = px0 + col * (cw + 20)
        cy0 = dw[1] + 178 + row * 108
        ready = lt >= dur * (0.28 + 0.04 * idx)
        d.rounded_rectangle((cx0, cy0, cx0 + cw, cy0 + 88), radius=10, fill=BG_PANEL, outline=LED_OK if ready else (64, 60, 54), width=2 if ready else 1)
        d.ellipse((cx0 + 22, cy0 + 36, cx0 + 36, cy0 + 50), fill=LED_OK if ready else ACCENT_WARM)
        d.text((cx0 + 52, cy0 + 18), name, font=font("bold", 21), fill=INK_PRIMARY)
        d.text((cx0 + 52, cy0 + 48), f"{fmt}  ·  {'Ready' if ready else 'Scanning'}", font=font("mono", 15), fill=LED_OK if ready else INK_MUTED)

    d.text((px0, dw[3] - 48), "23 VST3 + 23 CLAP plug-ins validated and ready.", font=font("bold", 19), fill=LED_OK if lt >= dur * 0.62 else INK_SECONDARY)

    p_scan = ((scan_btn[0] + scan_btn[2]) / 2, (scan_btn[1] + scan_btn[3]) / 2)
    t = ease_in_out(min(1.0, lt / (dur * 0.25)))
    cx, cy = lerp(p_scan[0] - 240, p_scan[0], t), lerp(p_scan[1] + 180, p_scan[1], t)
    if dur * 0.28 <= lt <= dur * 0.28 + 0.72:
        draw_ripple(base, p_scan[0], p_scan[1], (lt - dur * 0.28) / 0.72)
    draw_cursor(base, cx, cy)
    draw_caption_bar(base, "Step 4", "Rescan plug-ins in Bitwig, REAPER, or Ardour", progress=progress)


# ---------------------------------------------------------------------------
# Scene Specification & Rendering Engine
# ---------------------------------------------------------------------------

@dataclass
class Scene:
    name: str
    narration: str
    render: Callable[[Image.Image, float, float, float], None]
    pad_before: float = 0.25
    pad_after: float = 0.40
    min_duration: float = 6.0
    audio_path: Path | None = None
    duration: float = 6.0


def build_macos_scenes() -> list[Scene]:
    return [
        Scene(
            name="intro",
            narration=(
                "Here's how to install the TOYS private beta on a Mac. "
                "It includes twenty-two creative processors plus the eight-slot ToyBox Rack, "
                "in Audio Unit, VST3, and CLAP formats. "
                "Because this beta isn't signed yet, macOS will ask for permission once. Let's walk through it."
            ),
            render=lambda img, lt, dur, prog: render_intro(
                img,
                "Installing the beta on Mac",
                "macOS 11 or later  ·  Apple Silicon & Intel",
                f"Build {EXAMPLE_BUILD}  ·  about ninety seconds.",
                "AU  ·  VST3  ·  CLAP",
                prog,
                lt,
            ),
        ),
        Scene(
            name="step1_dmg",
            narration=(
                "First, unzip your download in Finder, then open the disk image. "
                "Inside, you'll see the TOYS installer package and a quick read-first note. "
                "Double-click the package to begin."
            ),
            render=render_mac_s1_download,
        ),
        Scene(
            name="step2_sequoia",
            narration=(
                "On macOS 15 Sequoia or later, Gatekeeper blocks the package the first time. "
                "Click Done, open System Settings, then Privacy and Security. "
                "Scroll down to the message about TOYS, click Open Anyway, and confirm with your Mac password."
            ),
            render=render_mac_s2_sequoia,
        ),
        Scene(
            name="step3_older",
            narration=(
                "If you're on macOS 11 through 14, it's even quicker. "
                "Right-click or Control-click the package, choose Open from the menu, "
                "and click Open again when macOS asks you to confirm."
            ),
            render=render_mac_s3_older,
        ),
        Scene(
            name="step4_customise",
            narration=(
                "The installer handles all twenty-three plug-ins and clears quarantine flags automatically, "
                "so you only bypass Gatekeeper once. "
                "Click Customise if you want to untick Audio Unit, VST3, CLAP, or the user guide, "
                "then click Install and wait for it to finish."
            ),
            render=render_mac_s4_customise,
        ),
        Scene(
            name="step5_logic",
            narration=(
                "Restart your DAW or rescan plug-ins. In Logic Pro, look under Audio Units, then Toys. "
                "When you install a newer beta later, open Plug-in Manager, select Toys, "
                "and click Reset and Rescan Selection so Logic picks up the new build."
            ),
            render=render_mac_s5_logic,
        ),
        Scene(
            name="outro",
            narration=(
                "That's it — you're ready to make noise. "
                "If anything looks off, click the Report button in the top bar of any TOYS window "
                "to send feedback straight to Simon, with your build line, DAW, and preset state attached automatically. "
                "You'll also find the build number in the bottom-right corner and the full user guide in Application Support. "
                "Thanks for testing."
            ),
            render=lambda img, lt, dur, prog: render_outro_plugin_closeup(
                img,
                "Include or reference this line (e.g. v1.0.0-beta  build 12 (d1bcf92))",
                "/Library/Application Support/Toys/User guide.html",
                prog,
                lt,
            ),
        ),
    ]


def build_windows_scenes() -> list[Scene]:
    return [
        Scene(
            name="intro",
            narration=(
                "Here's how to install the TOYS private beta on 64-bit Windows 10 or 11. "
                "It installs all twenty-two creative processors plus the ToyBox Rack in VST3 and CLAP formats. "
                "Because it isn't code-signed yet, Windows will show a warning once. Let's walk through it."
            ),
            render=lambda img, lt, dur, prog: render_intro(
                img,
                "Installing the beta on Windows",
                "Windows 10 or 11  ·  64-bit",
                f"Build {EXAMPLE_BUILD}  ·  about eighty seconds.",
                "VST3  ·  CLAP  ·  x64",
                prog,
                lt,
            ),
        ),
        Scene(
            name="step1_extract",
            narration=(
                "First, extract the downloaded zip folder rather than running directly from inside it. "
                "Select the zip, click Extract All, and inside the new folder double-click Setup.exe."
            ),
            render=render_win_s1_extract,
        ),
        Scene(
            name="step2_smartscreen",
            narration=(
                "Windows SmartScreen warns you because this private beta isn't signed with a commercial certificate yet. "
                "Click More info, and then click Run anyway."
            ),
            render=render_win_s2_smartscreen,
        ),
        Scene(
            name="step3_uac",
            narration=(
                "Click Yes on the User Account Control prompt to let the installer write to Program Files. "
                "Quick note: if Windows 11 says Smart App Control blocked it, there's no bypass for unsigned software yet — "
                "just reply to the beta email and let Simon know."
            ),
            render=render_win_s3_uac,
        ),
        Scene(
            name="step4_setup",
            narration=(
                "Leave both VST3 and CLAP ticked, or untick whichever format you don't use. "
                "Old beta builds in the TOYS folder are cleared out cleanly before installing. "
                "Click Install, wait a few seconds, and press Finish."
            ),
            render=render_win_s4_setup,
        ),
        Scene(
            name="step5_rescan",
            narration=(
                "Now restart your DAW or run a plug-in rescan. "
                "Your DAW will find all twenty-three TOYS under the Toys folder. "
                "To update later, run the newer Setup.exe over the top, or uninstall anytime from Settings, then Apps."
            ),
            render=render_win_s5_rescan,
        ),
        Scene(
            name="outro",
            narration=(
                "You're all set. If you hit a bug or want to send notes, "
                "click the Report button inside any TOYS window — it attaches your build line, DAW, and preset state automatically. "
                "You can also open the user guide from the Start Menu, and keep backups of your sessions. Thanks for testing."
            ),
            render=lambda img, lt, dur, prog: render_outro_plugin_closeup(
                img,
                "Example build stamp shown bottom-right of every plug-in window",
                "Start Menu > TOYS user guide  (C:\\Program Files\\Toys\\)",
                prog,
                lt,
            ),
        ),
    ]


def build_linux_scenes() -> list[Scene]:
    return [
        Scene(
            name="intro",
            narration=(
                "Here's how to install the TOYS private beta on Linux. "
                "It's built for 64-bit Ubuntu 24.04 or newer, "
                "and includes twenty-two processors plus the ToyBox Rack as VST3 and CLAP plug-ins. "
                "Let's get it installed in about a minute."
            ),
            render=lambda img, lt, dur, prog: render_intro(
                img,
                "Installing the beta on Linux",
                "64-bit  ·  Ubuntu 24.04 or newer",
                f"Build {EXAMPLE_BUILD}  ·  about seventy seconds.",
                "VST3  ·  CLAP  ·  x86_64",
                prog,
                lt,
            ),
        ),
        Scene(
            name="step1_unzip",
            narration=(
                "Unzip the download inside your Downloads folder. "
                "You'll find the Linux tarball alongside the offline user guide, licence notices, and a read-first note."
            ),
            render=render_lin_s1_unzip,
        ),
        Scene(
            name="step2_untar",
            narration=(
                "Open a terminal in Downloads and unpack the tarball with tar dash x z f. "
                "That extracts the VST3 and CLAP folders together with the helper install script."
            ),
            render=render_lin_s2_untar,
        ),
        Scene(
            name="step3_install",
            narration=(
                "Run dot slash install-linux.sh to copy all twenty-three VST3 bundles into dot vst3 Toys, "
                "and all twenty-three CLAP files into dot clap Toys. "
                "If you prefer doing it manually, just copy them straight into those two folders."
            ),
            render=render_lin_s3_install,
        ),
        Scene(
            name="step4_rescan",
            narration=(
                "Finally, restart your DAW or rescan plug-in paths. "
                "Bitwig, REAPER, and Ardour will pick up both VST3 and CLAP builds automatically."
            ),
            render=render_lin_s4_rescan,
        ),
        Scene(
            name="outro",
            narration=(
                "Open User guide.html from your extracted folder for notes on every processor and preset tips. "
                "If anything misbehaves, click Report inside any TOYS window to send feedback "
                "with your build line, host, and session state attached. Thanks for testing."
            ),
            render=lambda img, lt, dur, prog: render_outro_plugin_closeup(
                img,
                "Example build stamp in bottom-right of every plug-in window",
                "~/Downloads/Toys-.../User guide.html",
                prog,
                lt,
                linux_split=True,
            ),
        ),
    ]


# ---------------------------------------------------------------------------
# TTS Generation (edge-tts primary, espeak-ng en-gb offline fallback)
# ---------------------------------------------------------------------------

def probe_duration(path: Path) -> float:
    res = subprocess.run(
        ["ffprobe", "-v", "error", "-show_entries", "format=duration", "-of", "default=nw=1:nk=1", str(path)],
        capture_output=True,
        text=True,
        check=True,
    )
    return float(res.stdout.strip())


async def _edge_tts_save(text: str, voice: str, rate: str, out_mp3: Path) -> None:
    import edge_tts

    comm = edge_tts.Communicate(text, voice=voice, rate=rate)
    await comm.save(str(out_mp3))


def synthesize_tts(text: str, voice: str = DEFAULT_VOICE, rate: str = DEFAULT_RATE, use_cache: bool = True) -> tuple[Path, str]:
    CACHE_DIR.mkdir(parents=True, exist_ok=True)
    digest = hashlib.sha256(f"{voice}|{rate}|{text}".encode("utf-8")).hexdigest()[:16]
    wav_path = CACHE_DIR / f"{digest}.wav"
    if use_cache and wav_path.exists() and wav_path.stat().st_size > 1000:
        return wav_path, "cache"

    raw_mp3 = CACHE_DIR / f"{digest}.mp3"
    engine_used = f"edge-tts ({voice})"
    try:
        asyncio.run(_edge_tts_save(text, voice, rate, raw_mp3))
        if not raw_mp3.exists() or raw_mp3.stat().st_size < 500:
            raise RuntimeError("edge-tts produced empty output")
        subprocess.run(
            ["ffmpeg", "-y", "-v", "error", "-i", str(raw_mp3), "-ar", str(SAMPLE_RATE), "-ac", "2", str(wav_path)],
            check=True,
        )
    except Exception as exc:
        print(f"  [warn] edge-tts failed ({exc}); falling back to espeak-ng -v en-gb", file=sys.stderr)
        engine_used = "espeak-ng (en-gb fallback)"
        raw_wav = CACHE_DIR / f"{digest}_espeak.wav"
        subprocess.run(
            ["espeak-ng", "-v", "en-gb", "-s", "152", "-w", str(raw_wav), text],
            check=True,
        )
        subprocess.run(
            ["ffmpeg", "-y", "-v", "error", "-i", str(raw_wav), "-ar", str(SAMPLE_RATE), "-ac", "2", str(wav_path)],
            check=True,
        )
        if raw_wav.exists():
            raw_wav.unlink()
    finally:
        if raw_mp3.exists():
            raw_mp3.unlink()

    return wav_path, engine_used


# ---------------------------------------------------------------------------
# Video Assembly & Encoding
# ---------------------------------------------------------------------------

def build_combined_audio(scenes: list[Scene], out_wav: Path) -> float:
    """Concatenate scene TTS WAVs with exact lead/tail silence padding."""
    with tempfile.TemporaryDirectory(prefix="toys_audio_") as tmp:
        tmp_dir = Path(tmp)
        list_lines: list[str] = []
        total = 0.0
        for idx, sc in enumerate(scenes):
            assert sc.audio_path is not None
            speech_dur = probe_duration(sc.audio_path)
            sc.duration = max(sc.min_duration, sc.pad_before + speech_dur + sc.pad_after)
            tail = max(0.05, sc.duration - sc.pad_before - speech_dur)
            seg_wav = tmp_dir / f"seg_{idx:02d}.wav"
            delay_ms = int(round(sc.pad_before * 1000))
            af = f"adelay={delay_ms}|{delay_ms},apad=pad_dur={tail:.3f},atrim=0:{sc.duration:.3f},asetpts=PTS-STARTPTS"
            subprocess.run(
                [
                    "ffmpeg", "-y", "-v", "error",
                    "-i", str(sc.audio_path),
                    "-af", af,
                    "-ar", str(SAMPLE_RATE), "-ac", "2",
                    str(seg_wav),
                ],
                check=True,
            )
            list_lines.append(f"file '{seg_wav}'")
            total += sc.duration
        concat_txt = tmp_dir / "concat.txt"
        concat_txt.write_text("\n".join(list_lines) + "\n", encoding="utf-8")
        subprocess.run(
            ["ffmpeg", "-y", "-v", "error", "-f", "concat", "-safe", "0", "-i", str(concat_txt), "-c", "copy", str(out_wav)],
            check=True,
        )
    return total


def render_video(platform: str, scenes: list[Scene], out_mp4: Path, voice: str, use_cache: bool) -> dict[str, object]:
    print(f"\n=== Building {platform}: {out_mp4.name} ===")
    engines: set[str] = set()
    for sc in scenes:
        wav, eng = synthesize_tts(sc.narration, voice=voice, use_cache=use_cache)
        sc.audio_path = wav
        engines.add(eng)

    out_mp4.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix=f"toys_vid_{platform}_") as tmp:
        combined_wav = Path(tmp) / "narration.wav"
        total_dur = build_combined_audio(scenes, combined_wav)
        total_frames = int(round(total_dur * FPS))
        print(f"  TTS: {', '.join(sorted(engines))} | scenes: {len(scenes)} | duration: {total_dur:.2f}s | frames: {total_frames}")

        cmd = [
            "ffmpeg", "-y", "-v", "error",
            "-f", "rawvideo",
            "-vcodec", "rawvideo",
            "-pix_fmt", "rgb24",
            "-s", f"{WIDTH}x{HEIGHT}",
            "-r", str(FPS),
            "-i", "pipe:0",
            "-i", str(combined_wav),
            "-c:v", "libx264",
            "-pix_fmt", "yuv420p",
            "-crf", "26",
            "-preset", "medium",
            "-movflags", "+faststart",
            "-c:a", "aac",
            "-b:a", "96k",
            "-ar", str(SAMPLE_RATE),
            "-ac", "2",
            "-shortest",
            str(out_mp4),
        ]
        proc = subprocess.Popen(cmd, stdin=subprocess.PIPE)
        assert proc.stdin is not None

        frame_idx = 0
        elapsed = 0.0
        for sc in scenes:
            sc_frames = int(round(sc.duration * FPS))
            for f in range(sc_frames):
                lt = f / FPS
                global_t = elapsed + lt
                prog = global_t / total_dur if total_dur > 0 else 1.0
                canvas = BACKDROP_CACHE.copy()
                sc.render(canvas, lt, sc.duration, prog)
                proc.stdin.write(canvas.convert("RGB").tobytes())
                frame_idx += 1
            elapsed += sc.duration
            print(f"    rendered {sc.name} ({sc.duration:.1f}s)")

        proc.stdin.close()
        rc = proc.wait()
        if rc != 0:
            raise RuntimeError(f"ffmpeg failed for {platform} with exit code {rc}")

    size_bytes = out_mp4.stat().st_size
    final_dur = probe_duration(out_mp4)
    print(f"  DONE: {out_mp4} ({final_dur:.2f}s, {size_bytes / (1024 * 1024):.2f} MB)")
    return {"platform": platform, "path": str(out_mp4), "duration": final_dur, "size_bytes": size_bytes, "engines": sorted(engines)}


def main() -> int:
    parser = argparse.ArgumentParser(description="Build TOYS beta narrated 1080p walkthrough MP4s.")
    parser.add_argument("--only", choices=["macos", "windows", "linux"], help="Build only one platform video.")
    parser.add_argument("--voice", default=DEFAULT_VOICE, help=f"edge-tts voice (default: {DEFAULT_VOICE}).")
    parser.add_argument("--no-cache", action="store_true", help="Regenerate TTS audio ignoring cache.")
    args = parser.parse_args()

    if shutil.which("ffmpeg") is None or shutil.which("ffprobe") is None:
        print("Error: ffmpeg and ffprobe must be installed on PATH.", file=sys.stderr)
        return 1

    builders = {
        "macos": ("install-macos.mp4", build_macos_scenes),
        "windows": ("install-windows.mp4", build_windows_scenes),
        "linux": ("install-linux.mp4", build_linux_scenes),
    }
    targets = [args.only] if args.only else ["macos", "windows", "linux"]
    results = []
    for plat in targets:
        fname, fn = builders[plat]
        results.append(render_video(plat, fn(), OUT_DIR / fname, voice=args.voice, use_cache=not args.no_cache))

    print("\nSummary:")
    for r in results:
        mb = r["size_bytes"] / (1024 * 1024)
        print(f"  {r['platform']:8s}  {r['duration']:6.2f}s  {mb:4.2f} MB  {r['path']}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
