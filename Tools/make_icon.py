#!/usr/bin/env python3
"""Generates the MK Dub Machine application icon.

The icon is drawn procedurally at 4x resolution and downsampled with Lanczos so
it stays crisp at every iOS size. Output is an opaque (alpha-free) 1024x1024
PNG, which is what App Store Connect requires and what JUCE's juceaide converts
into the Windows .ico, the macOS .icns and the iOS asset catalog.

Usage:  python Tools/make_icon.py [output_dir]
"""

import math
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

SIZE = 1024
SS = 4                      # supersampling factor
N = SIZE * SS

AMBER = (255, 158, 58)
AMBER_HOT = (255, 205, 130)
AMBER_DEEP = (196, 96, 22)
BRASS_DARK = (92, 66, 34)
BRASS_LIT = (226, 176, 96)
CHARCOAL_TOP = (58, 54, 49)
CHARCOAL_BOTTOM = (20, 18, 17)


def smoothstep(edge0, edge1, x):
    t = np.clip((x - edge0) / max(1e-9, (edge1 - edge0)), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def panel_background():
    """Brushed charcoal studio faceplate with warm key light and vignette."""
    y, x = np.mgrid[0:N, 0:N].astype(np.float32)
    u = x / (N - 1)
    v = y / (N - 1)

    t = (v ** 0.85)[..., None]
    base = np.array(CHARCOAL_TOP, np.float32) * (1.0 - t) + np.array(CHARCOAL_BOTTOM, np.float32) * t

    # Brushed metal: vertically streaked 1/f noise across the x axis.
    rng = np.random.default_rng(20050917)
    streaks = rng.normal(0.0, 1.0, N)
    kernel = np.hanning(9)
    kernel /= kernel.sum()
    streaks = np.convolve(streaks, kernel, mode="same")
    streaks = np.convolve(streaks, kernel, mode="same")
    streaks /= max(1e-6, np.abs(streaks).max())
    base = base * (1.0 + 0.035 * streaks[None, :, None])

    # Warm key light from the upper left.
    d = np.sqrt((u - 0.22) ** 2 + (v - 0.02) ** 2)
    key = np.exp(-(d ** 2) / 0.30) * 0.16
    base = base + np.array(AMBER, np.float32) * key[..., None]

    # Cool separation at the lower right, then a heavy vignette.
    d2 = np.sqrt((u - 0.95) ** 2 + (v - 1.0) ** 2)
    base = base + np.array((30, 26, 22), np.float32) * (np.exp(-(d2 ** 2) / 0.25) * 0.35)[..., None]

    r = np.sqrt((u - 0.5) ** 2 + (v - 0.5) ** 2) / 0.7071
    base = base * (1.0 - 0.40 * smoothstep(0.40, 1.20, r))[..., None]

    return base


def radial_glow(size, radius, colour, intensity):
    y, x = np.mgrid[0:size, 0:size].astype(np.float32)
    c = (size - 1) / 2.0
    d = np.sqrt((x - c) ** 2 + (y - c) ** 2)
    falloff = np.clip(1.0 - d / radius, 0.0, 1.0) ** 2.2
    glow = np.zeros((size, size, 3), np.float32)
    glow += np.array(colour, np.float32) * (falloff * intensity)[..., None]
    return glow


def draw_knob():
    """Returns (emblem_rgba, glow_rgb) for the central tape-reel knob."""
    emblem = Image.new("RGBA", (N, N), (0, 0, 0, 0))
    draw = ImageDraw.Draw(emblem, "RGBA")

    cx = cy = N / 2.0
    R = 0.286 * N              # outer knurled radius
    face = 0.221 * N           # polished face radius
    hub = 0.099 * N

    # --- outer bezel -----------------------------------------------------
    draw.ellipse([cx - R, cy - R, cx + R, cy + R], fill=(18, 16, 14, 255))
    draw.ellipse([cx - R * 0.985, cy - R * 0.985, cx + R * 0.985, cy + R * 0.985],
                 outline=(78, 64, 46, 255), width=int(N * 0.004))

    # --- knurled rim -----------------------------------------------------
    teeth = 108
    for i in range(teeth):
        a = 2.0 * math.pi * i / teeth
        # Light the upper-left teeth, shade the lower-right ones.
        light = 0.5 + 0.5 * math.cos(a - 2.4)
        col = tuple(int(BRASS_DARK[k] * (1 - light) + BRASS_LIT[k] * light) for k in range(3))
        r0 = face * 1.02
        r1 = R * 0.985
        x0, y0 = cx + r0 * math.cos(a), cy + r0 * math.sin(a)
        x1, y1 = cx + r1 * math.cos(a), cy + r1 * math.sin(a)
        draw.line([x0, y0, x1, y1], fill=col + (255,), width=max(2, int(N * 0.0055)))

    # Rim bevel highlight.
    draw.ellipse([cx - R * 0.955, cy - R * 0.955, cx + R * 0.955, cy + R * 0.955],
                 outline=(255, 216, 160, 70), width=int(N * 0.0035))

    # --- polished face with radial shading ---------------------------------
    steps = 220
    for i in range(steps):
        t = i / (steps - 1.0)
        rad = face * (1.0 - t)
        shade = int(26 + 34 * t)          # brighter towards the centre
        col = (shade, shade - 2, shade - 5, 255)
        draw.ellipse([cx - rad, cy - rad, cx + rad, cy + rad], fill=col)

    # Concentric machining marks.
    for i in range(34):
        rad = face * (0.14 + 0.85 * i / 34.0)
        draw.ellipse([cx - rad, cy - rad, cx + rad, cy + rad],
                     outline=(255, 190, 120, 12), width=max(1, int(N * 0.0012)))

    # --- reel slots -------------------------------------------------------
    # Three tapered openings give the knob a tape-reel identity and read as a
    # strong silhouette at 60 px.
    for i in range(3):
        a = math.radians(-90.0 + 120.0 * i + 28.0)
        half = math.radians(15.0)
        r0 = face * 0.30
        r1 = face * 0.80
        pts = []
        for ang, rad in ((a - half, r0), (a + half, r0), (a + half * 0.72, r1), (a - half * 0.72, r1)):
            pts.append((cx + rad * math.cos(ang), cy + rad * math.sin(ang)))
        draw.polygon(pts, fill=(6, 6, 7, 255))
        draw.line(pts + [pts[0]], fill=(255, 172, 80, 105), width=int(N * 0.0026))

    # --- hub --------------------------------------------------------------
    draw.ellipse([cx - hub, cy - hub, cx + hub, cy + hub], fill=(20, 18, 16, 255))
    draw.ellipse([cx - hub * 0.72, cy - hub * 0.72, cx + hub * 0.72, cy + hub * 0.72],
                 fill=(10, 9, 8, 255))
    draw.ellipse([cx - hub, cy - hub, cx + hub, cy + hub],
                 outline=(255, 168, 74, 150), width=int(N * 0.0035))

    # --- pointer ----------------------------------------------------------
    a = math.radians(-122.0)
    length = face * 0.86
    width = N * 0.020
    tipx, tipy = cx + length * math.cos(a), cy + length * math.sin(a)
    basex, basey = cx + hub * 0.5 * math.cos(a), cy + hub * 0.5 * math.sin(a)
    nx, ny = -math.sin(a) * width * 0.5, math.cos(a) * width * 0.5
    draw.polygon([(tipx + nx * 0.35, tipy + ny * 0.35),
                  (tipx - nx * 0.35, tipy - ny * 0.35),
                  (basex - nx, basey - ny),
                  (basex + nx, basey + ny)], fill=(255, 196, 112, 255))

    # --- LED --------------------------------------------------------------
    lx, ly = cx, cy - face * 0.90
    led = face * 0.042
    draw.ellipse([lx - led * 1.9, ly - led * 1.9, lx + led * 1.9, ly + led * 1.9],
                 fill=(255, 150, 60, 46))
    draw.ellipse([lx - led, ly - led, lx + led, ly + led], fill=AMBER_HOT + (255,))

    # --- VU arc under the knob -------------------------------------------
    arc_r = R * 1.16
    start, end = 22.0, 158.0
    segs = 110
    draw.arc([cx - arc_r, cy - arc_r, cx + arc_r, cy + arc_r], start - 3.0, end + 3.0,
             fill=(0, 0, 0, 210), width=int(N * 0.026))
    for i in range(segs):
        f0 = start + (end - start) * i / segs
        f1 = start + (end - start) * (i + 1) / segs + 0.5
        f = i / (segs - 1.0)
        if f < 0.62:
            col = (104, 206, 116)
        elif f < 0.86:
            col = (255, 182, 70)
        else:
            col = (242, 82, 48)
        alpha = int(190 + 65 * f)
        draw.arc([cx - arc_r, cy - arc_r, cx + arc_r, cy + arc_r], f0, f1,
                 fill=col + (alpha,), width=int(N * 0.016))

    # Tick marks around the arc.
    for i in range(11):
        f = i / 10.0
        a = math.radians(start + (end - start) * f)
        r_in = arc_r - N * 0.017
        r_out = arc_r + N * 0.014
        col = (255, 196, 120, 120) if i % 5 else (255, 220, 170, 210)
        draw.line([cx + r_in * math.cos(a), cy + r_in * math.sin(a),
                   cx + r_out * math.cos(a), cy + r_out * math.sin(a)],
                  fill=col, width=int(N * 0.0032))

    # Bezel shadow so the knob sits on the plate.
    shadow = Image.new("RGBA", (N, N), (0, 0, 0, 0))
    sd = ImageDraw.Draw(shadow)
    sd.ellipse([cx - R * 1.04, cy - R * 0.99, cx + R * 1.04, cy + R * 1.12], fill=(0, 0, 0, 190))
    shadow = shadow.filter(ImageFilter.GaussianBlur(N * 0.022))
    shadow.paste(emblem, (0, 0), emblem)

    return shadow


def echo_rings():
    """Concentric amber rings standing in for repeating tape-echo decays."""
    layer = Image.new("RGBA", (N, N), (0, 0, 0, 0))
    cx = cy = N / 2.0
    base_r = 0.300 * N
    for i, (mult, alpha, width_scale) in enumerate(((1.26, 210, 1.25), (1.45, 150, 1.0), (1.64, 96, 0.8), (1.83, 58, 0.62))):
        r = base_r * mult
        ring = Image.new("RGBA", (N, N), (0, 0, 0, 0))
        d = ImageDraw.Draw(ring)
        w = max(3, int(N * 0.0095 * width_scale))
        d.ellipse([cx - r, cy - r, cx + r, cy + r], outline=AMBER + (alpha,), width=w)
        ring = ring.filter(ImageFilter.GaussianBlur(N * (0.0022 + 0.0038 * i)))
        layer = Image.alpha_composite(layer, ring)
    return layer


def compose():
    base = panel_background()

    # Warm halo behind the emblem.
    halo = radial_glow(N, 0.46 * N, (255, 138, 44), 0.20)

    # Subtle top-edge amber strip, like a lit rack unit.
    y, x = np.mgrid[0:N, 0:N].astype(np.float32)
    strip = np.exp(-((y - 0.022 * N) ** 2) / (2 * (0.009 * N) ** 2)) * 0.10
    strip = strip * (0.35 + 0.65 * np.exp(-((x - 0.5 * N) ** 2) / (2 * (0.42 * N) ** 2)))
    halo = halo + np.array(AMBER, np.float32) * strip[..., None]

    canvas = base + halo

    rings = echo_rings()
    emblem = draw_knob()

    canvas_img = Image.fromarray(np.clip(canvas, 0, 255).astype(np.uint8), "RGB").convert("RGBA")
    canvas_img = Image.alpha_composite(canvas_img, rings)
    canvas_img = Image.alpha_composite(canvas_img, emblem)

    arr = np.asarray(canvas_img.convert("RGB"), np.float32)

    # Emblem glow bloom: blur the bright pixels and add them back.
    bright = np.clip(arr - 150.0, 0.0, None) * 0.55
    bloom = Image.fromarray(np.clip(bright, 0, 255).astype(np.uint8), "RGB")
    bloom = bloom.filter(ImageFilter.GaussianBlur(N * 0.010))
    arr = arr + np.asarray(bloom, np.float32) * 0.85

    # Film grain.
    rng = np.random.default_rng(7)
    arr = arr + rng.normal(0.0, 2.1, arr.shape).astype(np.float32)

    arr = np.clip(arr, 0, 255).astype(np.uint8)
    full = Image.fromarray(arr, "RGB")
    return full.resize((SIZE, SIZE), Image.LANCZOS)


def write_xcassets(icon, out_dir):
    """Writes a complete iPad/iPhone app icon asset catalogue for Xcode."""
    catalog = os.path.join(out_dir, "AppIcon.appiconset")
    os.makedirs(catalog, exist_ok=True)

    entries = [
        ("ipad", "20x20", "1x", 20), ("ipad", "20x20", "2x", 40),
        ("ipad", "29x29", "1x", 29), ("ipad", "29x29", "2x", 58),
        ("ipad", "40x40", "1x", 40), ("ipad", "40x40", "2x", 80),
        ("ipad", "76x76", "1x", 76), ("ipad", "76x76", "2x", 152),
        ("ipad", "83.5x83.5", "2x", 167),
        ("iphone", "20x20", "2x", 40), ("iphone", "20x20", "3x", 60),
        ("iphone", "29x29", "2x", 58), ("iphone", "29x29", "3x", 87),
        ("iphone", "40x40", "2x", 80), ("iphone", "40x40", "3x", 120),
        ("iphone", "60x60", "2x", 120), ("iphone", "60x60", "3x", 180),
        ("ios-marketing", "1024x1024", "1x", 1024),
    ]

    images = []
    written = {}

    for idiom, size, scale, px in entries:
        name = "AppIcon-%s-%s@%s.png" % (size.replace(".", "_"), idiom, scale)

        if px not in written:
            written[px] = True
            icon.resize((px, px), Image.LANCZOS).save(os.path.join(catalog, name), "PNG", optimize=True)
        else:
            # Re-use the already-rendered pixel size under its own file name.
            icon.resize((px, px), Image.LANCZOS).save(os.path.join(catalog, name), "PNG", optimize=True)

        images.append({"filename": name, "idiom": idiom, "scale": scale, "size": size})

    import json
    with open(os.path.join(catalog, "Contents.json"), "w", encoding="utf-8") as f:
        json.dump({"images": images, "info": {"author": "xcode", "version": 1}}, f, indent=2)

    return catalog


def main():
    out_dir = sys.argv[1] if len(sys.argv) > 1 else os.path.join(
        os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "Resources")
    os.makedirs(out_dir, exist_ok=True)

    icon = compose()
    master = os.path.join(out_dir, "Icon-1024.png")
    icon.save(master, "PNG", optimize=True)

    icon.resize((512, 512), Image.LANCZOS).save(
        os.path.join(out_dir, "Icon-512.png"), "PNG", optimize=True)

    # Small renders are the honest legibility check for a home-screen icon.
    icon.resize((120, 120), Image.LANCZOS).save(
        os.path.join(out_dir, "preview-120.png"), "PNG", optimize=True)
    icon.resize((60, 60), Image.LANCZOS).save(
        os.path.join(out_dir, "preview-60.png"), "PNG", optimize=True)

    catalog = write_xcassets(icon, out_dir)

    print("wrote", master, icon.size, icon.mode)
    print("wrote", catalog)


if __name__ == "__main__":
    main()
