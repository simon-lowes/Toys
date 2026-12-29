#!/usr/bin/env python3
"""
Packs Blender Cycles 3D hardware renders and Imagen macro chassis textures into
optimized seamless assets for both Web Studio (web/assets/) and native JUCE
BinaryData (plugins/shared/assets/), enforcing <= 480 KB for JUCE assets.
"""

import glob
import os
import sys
import numpy as np
from PIL import Image, ImageEnhance, ImageFilter

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ARTIFACT_DIR = sys.argv[1] if len(sys.argv) > 1 else ""
RAW_3D_DIR = "/tmp/toys-3d-raw"

WEB_TEX_DIR = os.path.join(REPO, "web", "assets", "textures")
WEB_HW_DIR = os.path.join(REPO, "web", "assets", "hardware")
JUCE_DIR = os.path.join(REPO, "plugins", "shared", "assets")

for d in (WEB_TEX_DIR, WEB_HW_DIR, JUCE_DIR):
    os.makedirs(d, exist_ok=True)


def find_artifact(prefix):
    if not ARTIFACT_DIR:
        raise RuntimeError("Pass artifact dir path as argv[1]")
    hits = sorted(glob.glob(os.path.join(ARTIFACT_DIR, f"{prefix}_*.jpg")) + glob.glob(os.path.join(ARTIFACT_DIR, f"{prefix}_*.png")))
    if not hits:
        raise FileNotFoundError(f"No artifact matching {prefix}_* in {ARTIFACT_DIR}")
    return hits[-1]


def make_seamless_tile(img_path, out_size=512, flatten_sigma=0.22, contrast=1.18, sat=1.08, blend_frac=0.28):
    """Removes low-frequency studio lighting gradients and makes a truly seamless toroidal tile."""
    im = Image.open(img_path).convert("RGB")
    # Crop slightly inward to avoid any camera edge softness
    w, h = im.size
    m = int(min(w, h) * 0.04)
    im = im.crop((m, m, w - m, h - m)).resize((out_size, out_size), Image.Resampling.LANCZOS)

    arr = np.asarray(im, dtype=np.float32)

    # Flatten vignette / uneven light via Gaussian high-pass keeping mean color
    blur_r = max(8, int(out_size * flatten_sigma))
    low = np.asarray(im.filter(ImageFilter.GaussianBlur(radius=blur_r)), dtype=np.float32)
    mean_col = arr.mean(axis=(0, 1), keepdims=True)
    flat = np.clip((arr - low) * 0.92 + mean_col, 0, 255)

    def edge_weight(t, bw):
        d = np.minimum(t, 1.0 - t)
        w1 = np.clip(d / bw, 0.0, 1.0)
        return 0.5 - 0.5 * np.cos(np.pi * w1)

    y = np.linspace(0, 1, out_size, endpoint=False)
    x = np.linspace(0, 1, out_size, endpoint=False)
    wx = edge_weight(x, blend_frac)[None, :, None]
    wy = edge_weight(y, blend_frac)[:, None, None]

    # Separable pass 1: seamless horizontally (eliminates X seam at border AND midpoint)
    rolled_x = np.roll(flat, out_size // 2, axis=1)
    tile_x = flat * wx + rolled_x * (1.0 - wx)

    # Separable pass 2: seamless vertically
    rolled_y = np.roll(tile_x, out_size // 2, axis=0)
    tile = tile_x * wy + rolled_y * (1.0 - wy)

    out = Image.fromarray(np.clip(tile, 0, 255).astype(np.uint8), mode="RGB")
    if sat != 1.0:
        out = ImageEnhance.Color(out).enhance(sat)
    if contrast != 1.0:
        out = ImageEnhance.Contrast(out).enhance(contrast)
    return out


def pack_textures():
    specs = [
        # (artifact_prefix, web_name, juce_name, contrast, sat)
        ("hw_mat_walnut", "walnut.webp", "tex_walnut.jpg", 1.24, 1.12),
        ("hw_mat_wrinkle", "wrinkle.webp", "tex_wrinkle.jpg", 1.32, 0.95),
        ("hw_mat_brushed_dark", "brushed.webp", "tex_brushed_dark.jpg", 1.26, 0.92),
        ("hw_mat_brushed_silver", "brushed-silver.webp", "tex_brushed_silver.jpg", 1.22, 0.90),
        ("hw_mat_hammered_olive", "hammered-olive.webp", "tex_hammered_olive.jpg", 1.28, 1.05),
        ("hw_mat_hammertone_slate", "hammertone-slate.webp", "tex_hammertone_slate.jpg", 1.28, 1.08),
        ("hw_mat_putty_bronze", "putty-bronze.webp", "tex_putty_bronze.jpg", 1.24, 1.04),
    ]
    for prefix, web_name, juce_name, contrast, sat in specs:
        src = find_artifact(prefix)
        tile_web = make_seamless_tile(src, out_size=512, contrast=contrast, sat=sat)
        web_out = os.path.join(WEB_TEX_DIR, web_name)
        tile_web.save(web_out, format="WEBP", quality=84, method=6)

        tile_juce = tile_web.resize((256, 256), Image.Resampling.LANCZOS)
        juce_out = os.path.join(JUCE_DIR, juce_name)
        tile_juce.save(juce_out, format="JPEG", quality=80, optimize=True)
        print(f"TEX  {web_name}: {os.path.getsize(web_out)} B | {juce_name}: {os.path.getsize(juce_out)} B")


def pack_knob_strip(style):
    src = os.path.join(RAW_3D_DIR, f"knob_{style}.png")
    sheet = Image.open(src).convert("RGBA")
    sw, sh = sheet.size
    grid = 7
    cw, ch = sw // grid, sh // grid

    web_cell = 112
    juce_cell = 84
    web_strip = Image.new("RGBA", (web_cell * 49, web_cell), (0, 0, 0, 0))
    juce_strip = Image.new("RGBA", (juce_cell * 49, juce_cell), (0, 0, 0, 0))

    for idx in range(49):
        row = idx // grid
        col = idx % grid
        cell = sheet.crop((col * cw, row * ch, (col + 1) * cw, (row + 1) * ch))
        web_strip.paste(cell.resize((web_cell, web_cell), Image.Resampling.LANCZOS), (idx * web_cell, 0))
        juce_strip.paste(cell.resize((juce_cell, juce_cell), Image.Resampling.LANCZOS), (idx * juce_cell, 0))

    web_out = os.path.join(WEB_HW_DIR, f"knob-{style}.webp")
    web_strip.save(web_out, format="WEBP", quality=86, alpha_quality=90, method=6)

    juce_out = os.path.join(JUCE_DIR, f"knob_{style}.png")
    quant = juce_strip.quantize(colors=256, method=Image.Quantize.FASTOCTREE, dither=Image.Dither.NONE)
    quant.save(juce_out, format="PNG", optimize=True)
    print(f"KNOB knob-{style}.webp: {os.path.getsize(web_out)} B | knob_{style}.png: {os.path.getsize(juce_out)} B")


def pack_toggle_and_vu():
    # Toggle (2 frames side-by-side)
    t_src = os.path.join(RAW_3D_DIR, "switch_toggle.png")
    t_im = Image.open(t_src).convert("RGBA")
    tw, th = t_im.size
    f0 = t_im.crop((0, 0, tw // 2, th))
    f1 = t_im.crop((tw // 2, 0, tw, th))

    web_t = Image.new("RGBA", (88 * 2, 104), (0, 0, 0, 0))
    web_t.paste(f0.resize((88, 104), Image.Resampling.LANCZOS), (0, 0))
    web_t.paste(f1.resize((88, 104), Image.Resampling.LANCZOS), (88, 0))
    web_t_out = os.path.join(WEB_HW_DIR, "switch-toggle.webp")
    web_t.save(web_t_out, format="WEBP", quality=88, alpha_quality=92, method=6)

    juce_t = Image.new("RGBA", (72 * 2, 84), (0, 0, 0, 0))
    juce_t.paste(f0.resize((72, 84), Image.Resampling.LANCZOS), (0, 0))
    juce_t.paste(f1.resize((72, 84), Image.Resampling.LANCZOS), (72, 0))
    juce_t_out = os.path.join(JUCE_DIR, "switch_toggle.png")
    juce_t.quantize(colors=256, method=Image.Quantize.FASTOCTREE, dither=Image.Dither.NONE).save(juce_t_out, format="PNG", optimize=True)
    print(f"SW   switch-toggle.webp: {os.path.getsize(web_t_out)} B | switch_toggle.png: {os.path.getsize(juce_t_out)} B")

    # VU frame (close 4 small corner seam gaps between horizontal & vertical beveled bars)
    from PIL import ImageDraw
    v_src = os.path.join(RAW_3D_DIR, "vu_frame.png")
    v_im = Image.open(v_src).convert("RGBA")
    vw, vh = v_im.size
    draw = ImageDraw.Draw(v_im)
    # Dark corner backing behind the 4 beveled rail intersections
    bar_fill = (20, 22, 24, 255)
    draw.rectangle([0, 0, vw - 1, int(vh * 0.145)], fill=None)
    for cx, cy in ((28, 28), (vw - 29, 28), (28, vh - 29), (vw - 29, vh - 29)):
        draw.rectangle([cx - 10, cy - 10, cx + 10, cy + 10], fill=bar_fill)
    # Re-composite original frame on top so screws/highlights stay 100% intact
    v_orig = Image.open(v_src).convert("RGBA")
    v_im.alpha_composite(v_orig)
    v_im = v_im.resize((264, 168), Image.Resampling.LANCZOS)
    web_v_out = os.path.join(WEB_HW_DIR, "vu-frame.webp")
    v_im.save(web_v_out, format="WEBP", quality=88, alpha_quality=92, method=6)
    juce_v_out = os.path.join(JUCE_DIR, "vu_frame.png")
    v_im.quantize(colors=256, method=Image.Quantize.FASTOCTREE, dither=Image.Dither.NONE).save(juce_v_out, format="PNG", optimize=True)
    print(f"VU   vu-frame.webp: {os.path.getsize(web_v_out)} B | vu_frame.png: {os.path.getsize(juce_v_out)} B")


def main():
    pack_textures()
    for style in ("bakelite", "collet", "fluted", "chickenhead"):
        pack_knob_strip(style)
    pack_toggle_and_vu()

    juce_total = sum(
        os.path.getsize(os.path.join(JUCE_DIR, f))
        for f in os.listdir(JUCE_DIR)
        if os.path.isfile(os.path.join(JUCE_DIR, f))
    )
    web_total = sum(
        os.path.getsize(os.path.join(d, f))
        for d in (WEB_TEX_DIR, WEB_HW_DIR)
        for f in os.listdir(d)
        if os.path.isfile(os.path.join(d, f))
    )
    print(f"TOTAL JUCE assets: {juce_total / 1024:.1f} KB (limit 480 KB)")
    print(f"TOTAL WEB  assets: {web_total / 1024:.1f} KB")
    if juce_total > 480 * 1024:
        raise SystemExit(f"JUCE assets exceed 480 KB ({juce_total} B)")


if __name__ == "__main__":
    main()
