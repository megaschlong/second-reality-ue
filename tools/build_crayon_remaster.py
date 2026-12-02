#!/usr/bin/env python3
"""
Generate a high-resolution transparent 4K RGBA texture of hand-scribbled wax crayon text:
  "and now remaster by AI"
tilted slightly upward toward the right (~7.5 deg CCW) with authentic bumpy wax-crayon
grain, uneven kid-handwriting strokes, and slight per-letter organic variation.
"""
import math
import os
import numpy as np
from PIL import Image, ImageFilter

OUT_PATH = "/home/saxon/ChatGPT/Misc/second-reality-ue/SecondRealityUE/Content/SecondRealityData/Textures/crayon_remaster.png"


def catmull_rom_chain(pts, steps_per_seg=22):
    """Smooth organic hand-drawn curve through control points."""
    if len(pts) < 2:
        return np.array(pts, dtype=np.float32)
    p = [pts[0]] + list(pts) + [pts[-1]]
    out = []
    for i in range(1, len(p) - 2):
        p0, p1, p2, p3 = [np.array(x, dtype=np.float32) for x in p[i - 1 : i + 3]]
        for s in range(steps_per_seg):
            t = s / float(steps_per_seg)
            t2 = t * t
            t3 = t2 * t
            pt = 0.5 * (
                (2.0 * p1)
                + (-p0 + p2) * t
                + (2.0 * p0 - 5.0 * p1 + 4.0 * p2 - p3) * t2
                + (-p0 + 3.0 * p1 - 3.0 * p2 + p3) * t3
            )
            out.append(pt)
    out.append(np.array(pts[-1], dtype=np.float32))
    return np.array(out, dtype=np.float32)


def sample_polyline(pts, step=2.0):
    """Resample polyline evenly by arc length."""
    if len(pts) < 2:
        return pts
    diffs = np.diff(pts, axis=0)
    seg_lens = np.hypot(diffs[:, 0], diffs[:, 1])
    cum = np.concatenate([[0.0], np.cumsum(seg_lens)])
    total = cum[-1]
    if total < 1e-4:
        return pts[:1]
    n = max(2, int(math.ceil(total / step)))
    ds = np.linspace(0.0, total, n)
    xs = np.interp(ds, cum, pts[:, 0])
    ys = np.interp(ds, cum, pts[:, 1])
    return np.stack([xs, ys], axis=1)


# Hand-drawn letter strokes in normalized box x in [0..1], y in [0..1] (0=top, 1=baseline)
# Lowercase body sits roughly y in [0.32..1.0], ascenders [0.0..1.0], descenders [0.32..1.35]
GLYPHS = {
    "a": (
        0.74,
        [
            [(0.64, 0.44), (0.46, 0.34), (0.16, 0.44), (0.06, 0.72), (0.20, 0.98), (0.48, 0.94), (0.64, 0.72)],
            [(0.65, 0.38), (0.63, 0.70), (0.68, 0.99)],
        ],
    ),
    "n": (
        0.72,
        [
            [(0.10, 0.36), (0.11, 0.99)],
            [(0.12, 0.56), (0.28, 0.36), (0.52, 0.38), (0.62, 0.62), (0.64, 0.99)],
        ],
    ),
    "d": (
        0.74,
        [
            [(0.64, 0.44), (0.42, 0.36), (0.14, 0.48), (0.08, 0.76), (0.24, 0.98), (0.50, 0.94), (0.64, 0.76)],
            [(0.63, 0.02), (0.64, 0.52), (0.66, 0.99)],
        ],
    ),
    "o": (
        0.72,
        [
            [(0.38, 0.35), (0.12, 0.46), (0.07, 0.75), (0.24, 0.98), (0.52, 0.96), (0.66, 0.72), (0.60, 0.44), (0.36, 0.35)],
        ],
    ),
    "w": (
        0.96,
        [
            [(0.05, 0.36), (0.20, 0.98), (0.44, 0.52), (0.68, 0.98), (0.90, 0.35)],
        ],
    ),
    "r": (
        0.56,
        [
            [(0.12, 0.36), (0.10, 0.99)],
            [(0.12, 0.56), (0.26, 0.37), (0.48, 0.38)],
        ],
    ),
    "e": (
        0.70,
        [
            [(0.10, 0.68), (0.42, 0.65), (0.64, 0.57), (0.54, 0.36), (0.28, 0.35), (0.09, 0.54), (0.11, 0.84), (0.34, 0.99), (0.62, 0.93)],
        ],
    ),
    "m": (
        1.04,
        [
            [(0.08, 0.38), (0.09, 0.99)],
            [(0.10, 0.56), (0.26, 0.36), (0.46, 0.42), (0.51, 0.98)],
            [(0.52, 0.56), (0.68, 0.36), (0.88, 0.42), (0.95, 0.99)],
        ],
    ),
    "s": (
        0.64,
        [
            [(0.56, 0.42), (0.38, 0.34), (0.14, 0.42), (0.14, 0.59), (0.38, 0.67), (0.58, 0.77), (0.54, 0.95), (0.28, 1.00), (0.08, 0.91)],
        ],
    ),
    "t": (
        0.58,
        [
            [(0.28, 0.08), (0.26, 0.80), (0.36, 0.98), (0.52, 0.94)],
            [(0.06, 0.39), (0.32, 0.36), (0.54, 0.35)],
        ],
    ),
    "b": (
        0.74,
        [
            [(0.12, 0.02), (0.11, 0.99)],
            [(0.13, 0.54), (0.36, 0.36), (0.62, 0.46), (0.66, 0.74), (0.50, 0.97), (0.24, 0.97), (0.12, 0.84)],
        ],
    ),
    "y": (
        0.70,
        [
            [(0.08, 0.37), (0.24, 0.72), (0.36, 0.94)],
            [(0.64, 0.36), (0.44, 0.82), (0.24, 1.24), (0.10, 1.36)],
        ],
    ),
    "A": (
        0.86,
        [
            [(0.06, 0.99), (0.26, 0.44), (0.44, 0.02)],
            [(0.44, 0.03), (0.64, 0.50), (0.80, 0.99)],
            [(0.17, 0.65), (0.46, 0.62), (0.72, 0.60)],
        ],
    ),
    "I": (
        0.54,
        [
            [(0.27, 0.04), (0.26, 0.98)],
            [(0.08, 0.05), (0.28, 0.04), (0.48, 0.06)],
            [(0.08, 0.98), (0.28, 0.97), (0.49, 0.96)],
        ],
    ),
    " ": (0.44, []),
}


def make_paper_grain(h, w, rng):
    """Multi-octave rough paper-tooth texture so crayon wax skips across grain valleys authentically."""
    # Coarse tooth
    g1 = rng.uniform(0.0, 1.0, (h // 6 + 2, w // 6 + 2)).astype(np.float32)
    g1 = np.array(Image.fromarray(g1, mode="F").resize((w, h), Image.Resampling.BILINEAR), dtype=np.float32)
    # Medium tooth
    g2 = rng.uniform(0.0, 1.0, (h // 3 + 2, w // 3 + 2)).astype(np.float32)
    g2 = np.array(Image.fromarray(g2, mode="F").resize((w, h), Image.Resampling.BILINEAR), dtype=np.float32)
    # Fine tooth
    g3 = rng.uniform(0.0, 1.0, (h, w)).astype(np.float32)
    return 0.48 * g1 + 0.34 * g2 + 0.18 * g3


def paint_crayon_stroke(coverage, pressure_map, pts, radius, rng):
    """Stamp textured wax-crayon dabs with irregular bristle/wax clumps & edge roughness along a stroke."""
    H, W = coverage.shape
    sampled = sample_polyline(pts, step=max(1.8, radius * 0.22))
    n = len(sampled)
    for i, (cx, cy) in enumerate(sampled):
        t = i / max(1.0, float(n - 1))
        # Subtle natural hand pressure variation along stroke (heavier in middle, taper slightly at tips)
        p_env = 0.80 + 0.25 * math.sin(t * math.pi) + rng.normal(0.0, 0.06)
        r = radius * np.clip(p_env, 0.68, 1.18)

        # Stamp a cluster of 5 overlapping irregular wax nib lobes per step for rough crayon edges!
        for k in range(5):
            ang = rng.uniform(0.0, math.tau)
            dist = rng.uniform(0.0, r * 0.42)
            sx = cx + math.cos(ang) * dist
            sy = cy + math.sin(ang) * dist
            sr = r * rng.uniform(0.45, 0.85)

            x0 = max(0, int(math.floor(sx - sr - 1)))
            x1 = min(W, int(math.ceil(sx + sr + 2)))
            y0 = max(0, int(math.floor(sy - sr - 1)))
            y1 = min(H, int(math.ceil(sy + sr + 2)))
            if x0 >= x1 or y0 >= y1:
                continue

            yy, xx = np.mgrid[y0:y1, x0:x1]
            d = np.hypot(xx - sx, yy - sy) / max(1e-4, sr)
            dab = np.clip(1.0 - d * d, 0.0, 1.0)
            # Soft wax buildup
            coverage[y0:y1, x0:x1] = np.maximum(coverage[y0:y1, x0:x1], dab * rng.uniform(0.75, 1.0))
            pressure_map[y0:y1, x0:x1] += dab * 0.22


def main():
    text = "and now remaster by AI"
    rng = np.random.default_rng(199308)

    # Render straight on a generous canvas, then rotate ~7.5 deg CCW so right edge is higher than left!
    W, H = 2600, 680
    coverage = np.zeros((H, W), dtype=np.float32)
    pressure = np.zeros((H, W), dtype=np.float32)

    glyph_h = 152.0
    base_scale_x = 134.0
    stroke_r = 12.2

    # Compute total width to center horizontally
    advances = []
    for ch in text:
        adv, _ = GLYPHS[ch]
        advances.append(adv * base_scale_x)
    total_w = sum(advances)
    cur_x = (W - total_w) * 0.5
    base_y = H * 0.46 - glyph_h * 0.35

    for idx, ch in enumerate(text):
        adv, strokes = GLYPHS[ch]
        # Per-letter organic kid-handwriting jitter (size, slight tilt, baseline bounce!)
        dy = rng.uniform(-7.5, 7.5)
        sc_x = base_scale_x * rng.uniform(0.94, 1.07)
        sc_y = glyph_h * rng.uniform(0.93, 1.08)
        slant = rng.uniform(-0.08, 0.08)

        # Make "AI" slightly bolder/bigger for cheeky emphasis!
        if idx >= len(text) - 2:
            sc_x *= 1.08
            sc_y *= 1.08
            dy -= 4.0

        for st in strokes:
            # Perturb control points slightly for unique hand-drawn strokes even on repeated letters
            jpts = []
            for px, py in st:
                wx = cur_x + (px + (0.5 - py) * slant) * sc_x + rng.normal(0.0, 2.8)
                wy = base_y + dy + py * sc_y + rng.normal(0.0, 2.8)
                jpts.append((wx, wy))
            curve = catmull_rom_chain(jpts, steps_per_seg=18)
            paint_crayon_stroke(coverage, pressure, curve, stroke_r, rng)
            # Light second pass on 35% of strokes for authentic waxy scribble double-stroke feel!
            if rng.random() < 0.35:
                jpts2 = [(x + rng.normal(0.0, 3.2), y + rng.normal(0.0, 3.2)) for (x, y) in jpts]
                curve2 = catmull_rom_chain(jpts2, steps_per_seg=16)
                paint_crayon_stroke(coverage, pressure, curve2, stroke_r * 0.72, rng)

        cur_x += adv * base_scale_x + rng.uniform(-3.0, 4.0)

    # Apply realistic wax-crayon paper-tooth grain!
    # Thick high-pressure centers fill more paper tooth; lighter edges skip over paper valleys!
    grain = make_paper_grain(H, W, rng)
    density = np.clip(coverage * 0.68 + np.tanh(pressure * 0.85) * 0.50, 0.0, 1.20)
    # Wax threshold modulated strongly by paper tooth -> unmistakable gritty Crayola wax gaps & rough crumbly edges!
    alpha = np.clip((density - grain * 0.64) / 0.30, 0.0, 1.0)
    alpha = np.clip(alpha * (0.25 + 0.75 * np.clip((grain - 0.14) / 0.28, 0.0, 1.0)), 0.0, 1.0)

    # Bright vivid cherry-coral wax crayon color (#FF4A42 with warm waxy highlights where wax piles thick!)
    # Pops unmistakably against the dark navy-black starry intro sky AND contrasts with gold "Assembly '93"!
    wax_thick = np.clip(pressure * 0.45, 0.0, 1.0)
    speckle = make_paper_grain(H, W, rng)
    base_col = np.array([1.00, 0.30, 0.25], dtype=np.float32)   # vivid wax crayon red-coral
    hi_col   = np.array([1.00, 0.52, 0.38], dtype=np.float32)   # lighter waxy highlight ridge
    lo_col   = np.array([0.82, 0.16, 0.16], dtype=np.float32)   # deeper wax pigment

    rgb = (
        base_col[None, None, :] * (1.0 - wax_thick[..., None] * 0.45)
        + hi_col[None, None, :] * (wax_thick[..., None] * 0.45)
    )
    rgb = rgb * (0.88 + 0.24 * speckle[..., None]) + lo_col[None, None, :] * (0.10 * (1.0 - speckle[..., None]))
    rgb = np.clip(rgb, 0.0, 1.0)

    rgba = np.zeros((H, W, 4), dtype=np.uint8)
    rgba[..., :3] = np.clip(np.round(rgb * 255.0), 0, 255).astype(np.uint8)
    rgba[..., 3] = np.clip(np.round(alpha * 255.0), 0, 255).astype(np.uint8)

    im = Image.fromarray(rgba, mode="RGBA")
    # Rotate counter-clockwise by +7.5 degrees so the RIGHT edge is higher than the LEFT!
    rot = im.rotate(7.5, resample=Image.Resampling.BICUBIC, expand=True, fillcolor=(0, 0, 0, 0))

    # Tight crop with clean margin
    bbox = rot.getbbox()
    if bbox:
        pad = 24
        x0 = max(0, bbox[0] - pad)
        y0 = max(0, bbox[1] - pad)
        x1 = min(rot.width, bbox[2] + pad)
        y1 = min(rot.height, bbox[3] + pad)
        rot = rot.crop((x0, y0, x1, y1))

    rot.save(OUT_PATH, optimize=True)
    print(f"Saved crayon overlay -> {OUT_PATH} ({rot.size[0]}x{rot.size[1]} RGBA)")

    # Also save a dark-space preview so we can visually inspect legibility & crayon texture!
    bg = Image.new("RGBA", (rot.width + 120, rot.height + 120), (8, 12, 28, 255))
    bg.alpha_composite(rot, (60, 60))
    bg.convert("RGB").save("/tmp/crayon_preview.png")
    print("Saved dark-space preview -> /tmp/crayon_preview.png")


if __name__ == "__main__":
    main()
