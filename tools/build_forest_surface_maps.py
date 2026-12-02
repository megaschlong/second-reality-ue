#!/usr/bin/env python3
"""
Decode Future Crew's original 1993 FOREST surface UV lookup tables (POS1.DAT,
POS2.DAT, POS3.DAT) and scrolling font strip (O2.SCI) into crisp 4K textures
so UE 5.8 maps "ANOTHER WAY TO SCROLL" directly onto the 3D contours of the
rolling hills/clouds, passing naturally behind the foreground tree foliage.
"""
import os
import struct
import subprocess
import zlib
import numpy as np
from PIL import Image, ImageFilter

REPO = "/home/saxon/ChatGPT/Misc/second-reality-ue"
FOREST_REF = os.path.join(REPO, "reference/SecondReality/FOREST")
TEX_DIR = os.path.join(REPO, "SecondRealityUE/Content/SecondRealityData/Textures")
ESRGAN_BIN = os.path.join(REPO, "tools/realesrgan/realesrgan-ncnn-vulkan")
ESRGAN_MODELS = os.path.join(REPO, "tools/realesrgan/models")


def gaussian_blur_2d(arr: np.ndarray, sigma: float) -> np.ndarray:
    rad = max(1, int(np.ceil(sigma * 3.0)))
    x = np.arange(-rad, rad + 1, dtype=np.float32)
    k = np.exp(-0.5 * (x / sigma) ** 2)
    k /= k.sum()
    # Horizontal pass
    pad_h = np.pad(arr, ((0, 0), (rad, rad)), mode="edge")
    tmp = np.zeros_like(arr, dtype=np.float32)
    for i, w in enumerate(k):
        tmp += w * pad_h[:, i : i + arr.shape[1]]
    # Vertical pass
    pad_v = np.pad(tmp, ((rad, rad), (0, 0)), mode="edge")
    out = np.zeros_like(arr, dtype=np.float32)
    for i, w in enumerate(k):
        out += w * pad_v[i : i + arr.shape[0], :]
    return out


def save_png_rgba16(path: str, rgba16: np.ndarray):
    """Write a standard 16-bit-per-channel RGBA PNG (big-endian uint16) using stdlib zlib."""
    h, w, c = rgba16.shape
    assert c == 4 and rgba16.dtype == np.uint16
    be = rgba16.astype(">u2").tobytes()
    stride = w * 8
    raw = bytearray()
    for y in range(h):
        raw.append(0)  # filter type 0 (None)
        raw.extend(be[y * stride : (y + 1) * stride])

    def chunk(tag: bytes, data: bytes) -> bytes:
        crc = zlib.crc32(tag + data) & 0xFFFFFFFF
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", crc)

    ihdr = struct.pack(">IIBBBBB", w, h, 16, 6, 0, 0, 0)  # 16-bit RGBA
    compressed = zlib.compress(bytes(raw), level=6)
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n")
        f.write(chunk(b"IHDR", ihdr))
        f.write(chunk(b"IDAT", compressed))
        f.write(chunk(b"IEND", b""))


def dilate_masked_rgb(rgb: np.ndarray, mask: np.ndarray, iters: int = 12) -> np.ndarray:
    """Fill pixels outside `mask` from nearest pixels inside `mask` so upscaling never bleeds background colors."""
    out = rgb.astype(np.float32).copy()
    filled = mask.copy()
    for _ in range(iters):
        pad_c = np.pad(out, ((1, 1), (1, 1), (0, 0)), mode="edge")
        pad_f = np.pad(filled.astype(np.float32), 1, mode="constant", constant_values=0.0)
        w = pad_f[:-2, 1:-1] + pad_f[2:, 1:-1] + pad_f[1:-1, :-2] + pad_f[1:-1, 2:]
        nz = (~filled) & (w > 0)
        if not np.any(nz):
            break
        for ch in range(3):
            out[..., ch][nz] = (
                pad_c[:-2, 1:-1, ch][nz] * pad_f[:-2, 1:-1][nz]
                + pad_c[2:, 1:-1, ch][nz] * pad_f[2:, 1:-1][nz]
                + pad_c[1:-1, :-2, ch][nz] * pad_f[1:-1, :-2][nz]
                + pad_c[1:-1, 2:, ch][nz] * pad_f[1:-1, 2:][nz]
            ) / w[nz]
        filled[nz] = True
    return np.clip(np.round(out), 0, 255).astype(np.uint8)


def build_forest_hills_hybrid():
    """
    Build hybrid 2560x1920 forest_hills.png from authentic 1993 FOREST/HILLBACK.CLX:
      - Background moonlit blue clouds (palette 1..18): kept crisp LOW-RES 1993 320x200 pixel art (nearest-neighbor)!
      - Foreground oak foliage & branches (palette >= 32): upscaled to HIGH-RES 4K via GPU Real-ESRGAN
        with razor-sharp 4K anti-aliased leaf silhouettes!
    Returns (hills_rgb_float, foliage_alpha_hi_float).
    """
    print("Building hybrid Forest background (4K high-res foreground foliage + low-res 1993 clouds)...")
    raw = open(os.path.join(FOREST_REF, "HILLBACK.CLX"), "rb").read()
    pal = np.frombuffer(raw[10:778], dtype=np.uint8).reshape(256, 3) * 4
    pix = np.frombuffer(raw[778 : 778 + 64000], dtype=np.uint8).reshape(200, 320)
    rgb_lo = pal[pix]

    # Exact palette separation in HILLBACK.CLX:
    #   1..18 = moonlit cobalt-blue clouds & deep night sky
    #   >=32 (excluding blue cloud-edge anti-alias indices 69,70,89..96,106,107) = foreground oak leaves & branches!
    cloud_edge_idxs = {69, 70, 89, 90, 91, 93, 94, 95, 96, 106, 107}
    is_cloud_lo = (pix <= 18) | np.isin(pix, list(cloud_edge_idxs))
    is_foliage_lo = ~is_cloud_lo

    W, H = 2560, 1920

    # 1. Low-res 1993 clouds (inpaint under foliage edges by 3px so smooth 4K leaf edges never expose dark green!)
    clouds_clean_lo = dilate_masked_rgb(rgb_lo, is_cloud_lo, iters=6)
    clouds_lo_hi = np.array(
        Image.fromarray(clouds_clean_lo, mode="RGB").resize((W, H), Image.Resampling.NEAREST),
        dtype=np.float32,
    ) / 255.0

    # 2. High-res 4K foreground foliage RGB (dilate foliage outward into cloud space so zero blue fringe in ESRGAN!)
    foliage_dil_lo = dilate_masked_rgb(rgb_lo, is_foliage_lo, iters=10)
    tmp_fol_in = "/tmp/forest_foliage_rgb_in.png"
    tmp_fol_photo = "/tmp/forest_foliage_rgb_photo.png"
    tmp_fol_anime = "/tmp/forest_foliage_rgb_anime.png"
    tmp_mask_in = "/tmp/forest_foliage_mask_in.png"
    tmp_mask_x4 = "/tmp/forest_foliage_mask_x4.png"

    Image.fromarray(foliage_dil_lo, mode="RGB").save(tmp_fol_in)
    mask_u8 = (is_foliage_lo.astype(np.uint8)) * 255
    Image.fromarray(np.stack([mask_u8, mask_u8, mask_u8], axis=-1), mode="RGB").save(tmp_mask_in)

    if os.path.exists(ESRGAN_BIN):
        # Blend 70% realesrgan-x4plus (organic leaf detail & bark without anime black outlines) + 30% anime (crispness)
        subprocess.run(
            [ESRGAN_BIN, "-i", tmp_fol_in, "-o", tmp_fol_photo, "-m", ESRGAN_MODELS, "-n", "realesrgan-x4plus", "-s", "4", "-x"],
            check=True,
        )
        subprocess.run(
            [ESRGAN_BIN, "-i", tmp_fol_in, "-o", tmp_fol_anime, "-m", ESRGAN_MODELS, "-n", "realesrgan-x4plus-anime", "-s", "4"],
            check=True,
        )
        subprocess.run(
            [ESRGAN_BIN, "-i", tmp_mask_in, "-o", tmp_mask_x4, "-m", ESRGAN_MODELS, "-n", "realesrgan-x4plus-anime", "-s", "4"],
            check=True,
        )
        fp = np.array(Image.open(tmp_fol_photo).convert("RGB").resize((W, H), Image.Resampling.LANCZOS), dtype=np.float32) / 255.0
        fa = np.array(Image.open(tmp_fol_anime).convert("RGB").resize((W, H), Image.Resampling.LANCZOS), dtype=np.float32) / 255.0
        foliage_hi = np.clip(fp * 0.72 + fa * 0.28, 0.0, 1.0)
        mask_hi = np.array(Image.open(tmp_mask_x4).convert("L").resize((W, H), Image.Resampling.BICUBIC), dtype=np.float32) / 255.0
    else:
        foliage_hi = np.array(
            Image.fromarray(foliage_dil_lo, mode="RGB").resize((W, H), Image.Resampling.BICUBIC),
            dtype=np.float32,
        ) / 255.0
        mask_hi = np.array(
            Image.fromarray(mask_u8, mode="L").resize((W, H), Image.Resampling.BICUBIC),
            dtype=np.float32,
        ) / 255.0

    # Crisp 4K anti-aliased oak-leaf silhouette alpha
    foliage_alpha = np.clip((mask_hi - 0.36) / 0.28, 0.0, 1.0)
    foliage_alpha = foliage_alpha * foliage_alpha * (3.0 - 2.0 * foliage_alpha)

    # Composite high-res 4K oak foliage cleanly over low-res 1993 chunky pixel-art clouds!
    comp = np.clip(clouds_lo_hi * (1.0 - foliage_alpha[..., None]) + foliage_hi * foliage_alpha[..., None], 0.0, 1.0)
    comp_u8 = np.clip(np.round(comp * 255.0), 0, 255).astype(np.uint8)
    hills_path = os.path.join(TEX_DIR, "forest_hills.png")
    Image.fromarray(comp_u8, mode="RGB").convert("RGBA").save(hills_path, optimize=True)
    print(f"Saved hybrid Forest background (4K foliage + low-res clouds) -> {hills_path} ({W}x{H})")
    return comp, foliage_alpha


def build_forest_uv_map(hills_np: np.ndarray, foliage_alpha: np.ndarray):
    print("Decoding POS1.DAT, POS2.DAT, POS3.DAT (320x200 raytraced UV tables)...")
    u_sum = np.zeros((200, 320), dtype=np.float64)
    v_sum = np.zeros((200, 320), dtype=np.float64)
    cnt_map = np.zeros((200, 320), dtype=np.float64)

    for idx, fname in enumerate(["POS1.DAT", "POS2.DAT", "POS3.DAT"]):
        data = open(os.path.join(FOREST_REF, fname), "rb").read()
        pos = 0
        for row in range(31):
            for col in range(237):
                cnt = struct.unpack_from("<H", data, pos)[0]
                pos += 2
                for _ in range(cnt):
                    addr = struct.unpack_from("<H", data, pos)[0]
                    pos += 2
                    sy = addr // 320
                    sx = addr % 320
                    if 0 <= sy < 200 and 0 <= sx < 320:
                        u_sum[sy, sx] += (col + idx / 3.0) / 237.0
                        v_sum[sy, sx] += row / 30.0
                        cnt_map[sy, sx] += 1.0

    valid = cnt_map > 0
    u = np.zeros((200, 320), dtype=np.float32)
    v = np.zeros((200, 320), dtype=np.float32)
    u[valid] = (u_sum[valid] / cnt_map[valid]).astype(np.float32)
    v[valid] = (v_sum[valid] / cnt_map[valid]).astype(np.float32)

    # Smooth valid U and V slightly inside the mask (removes 1px staircase quantization)
    # and harmonically diffuse/inpaint into invalid pixels so bilinear filtering never bleeds 0!
    u_fill = u.copy()
    v_fill = v.copy()
    filled = valid.copy()

    # Fast nearest-neighbor dilation then Jacobi harmonic smoothing outside valid region
    for _ in range(60):
        # 4-neighbor average
        pad_u = np.pad(u_fill, 1, mode="edge")
        pad_v = np.pad(v_fill, 1, mode="edge")
        pad_f = np.pad(filled.astype(np.float32), 1, mode="constant", constant_values=0.0)
        w = pad_f[:-2, 1:-1] + pad_f[2:, 1:-1] + pad_f[1:-1, :-2] + pad_f[1:-1, 2:]
        nz = (~filled) & (w > 0)
        if np.any(nz):
            u_fill[nz] = (
                pad_u[:-2, 1:-1][nz] * pad_f[:-2, 1:-1][nz]
                + pad_u[2:, 1:-1][nz] * pad_f[2:, 1:-1][nz]
                + pad_u[1:-1, :-2][nz] * pad_f[1:-1, :-2][nz]
                + pad_u[1:-1, 2:][nz] * pad_f[1:-1, 2:][nz]
            ) / w[nz]
            v_fill[nz] = (
                pad_v[:-2, 1:-1][nz] * pad_f[:-2, 1:-1][nz]
                + pad_v[2:, 1:-1][nz] * pad_f[2:, 1:-1][nz]
                + pad_v[1:-1, :-2][nz] * pad_f[1:-1, :-2][nz]
                + pad_v[1:-1, 2:][nz] * pad_f[1:-1, 2:][nz]
            ) / w[nz]
            filled[nz] = True

    # Smooth inpainted U and V cleanly to eliminate 320x200 integer quantization stairsteps!
    # The underlying raytraced hill surface is completely smooth, so Gaussian filtering the
    # harmonically-extended U and V fields produces razor-sharp, silky-smooth 4K curved letters!
    for _ in range(45):
        pad_u = np.pad(u_fill, 1, mode="edge")
        pad_v = np.pad(v_fill, 1, mode="edge")
        avg_u = 0.25 * (pad_u[:-2, 1:-1] + pad_u[2:, 1:-1] + pad_u[1:-1, :-2] + pad_u[1:-1, 2:])
        avg_v = 0.25 * (pad_v[:-2, 1:-1] + pad_v[2:, 1:-1] + pad_v[1:-1, :-2] + pad_v[1:-1, 2:])
        u_fill = np.where(valid, u * 0.25 + avg_u * 0.75, avg_u)
        v_fill = np.where(valid, v * 0.25 + avg_v * 0.75, avg_v)

    # Final pure Gaussian blur (sigma=2.0px in 320x200 space) for completely stairstep-free 4K curves
    u_fill = gaussian_blur_2d(u_fill, 2.0)
    v_fill = gaussian_blur_2d(v_fill, 2.0)

    # Target 2560x1920 UV map matching hybrid forest_hills.png (4K foliage over low-res clouds)
    H, W = foliage_alpha.shape
    print(f"Target 4K UV map dimensions: {W}x{H} (occluding cleanly behind 4K foreground foliage)")

    # Upscale smooth U, V to target resolution with bicubic interpolation
    u_hi = np.array(Image.fromarray(u_fill, mode="F").resize((W, H), Image.Resampling.BICUBIC), dtype=np.float32)
    v_hi = np.array(Image.fromarray(v_fill, mode="F").resize((W, H), Image.Resampling.BICUBIC), dtype=np.float32)
    u_hi = np.clip(u_hi, 0.0, 1.0)
    v_hi = np.clip(v_hi, 0.0, 1.0)

    # Smooth POS cloud-corridor envelope (dilated slightly so 4K leaf gaps expose scrolling text cleanly!)
    # multiplied by exact (1 - foliage_alpha) so every 4K foreground oak leaf & twig cleanly occludes the text!
    mask_lo = valid.astype(np.float32)
    mask_dil_u8 = np.array(
        Image.fromarray((mask_lo * 255).astype(np.uint8)).filter(ImageFilter.MaxFilter(5)),
        dtype=np.float32,
    ) / 255.0
    corridor_hi = np.array(
        Image.fromarray(gaussian_blur_2d(mask_dil_u8, 1.2), mode="F").resize((W, H), Image.Resampling.BICUBIC),
        dtype=np.float32,
    )
    corridor_hi = np.clip((corridor_hi - 0.18) / 0.35, 0.0, 1.0)
    refined_mask = np.clip(corridor_hi * (1.0 - foliage_alpha), 0.0, 1.0)

    # Pack into 16-bit RGBA linear PNG (65,535 UV levels -> sub-pixel silky-smooth 4K curves with ZERO stairsteps!):
    #  R = U (16-bit), G = V (16-bit), B = crisp 4K leaf-occlusion surface mask (16-bit), A = 65535
    out_w, out_h = W, H
    out_rgba16 = np.zeros((out_h, out_w, 4), dtype=np.uint16)
    out_rgba16[..., 0] = np.clip(np.round(u_hi * 65535.0), 0, 65535).astype(np.uint16)
    out_rgba16[..., 1] = np.clip(np.round(v_hi * 65535.0), 0, 65535).astype(np.uint16)
    out_rgba16[..., 2] = np.clip(np.round(refined_mask * 65535.0), 0, 65535).astype(np.uint16)
    out_rgba16[..., 3] = 65535

    uv_out = os.path.join(TEX_DIR, "forest_uv.png")
    save_png_rgba16(uv_out, out_rgba16)
    print(f"Saved 16-bit 4K Forest UV + leaf-occlusion map -> {uv_out} ({out_w}x{out_h})")
    return u_hi, v_hi, refined_mask, hills_np


def build_forest_text_strip():
    print("Extracting and 4K-enhancing O2.SCI ('ANOTHER WAY TO SCROLL')...")
    o2 = open(os.path.join(FOREST_REF, "O2.SCI"), "rb").read()
    pix = np.frombuffer(o2[778 : 778 + 640 * 31], dtype=np.uint8).reshape(31, 640)

    # Pad with generous margins top/bottom (so V=0 and V=1 never clip) and seamless scroll space
    # Original strip is 640px wide; add 260px blank tail so the loop has breathing room!
    strip_w = 900
    strip_h = 39
    padded = np.zeros((strip_h, strip_w), dtype=np.uint8)
    padded[4:35, 40:680] = (pix > 0).astype(np.uint8) * 255

    tmp_in = "/tmp/forest_o2_padded.png"
    tmp_x4 = "/tmp/forest_o2_x4.png"
    Image.fromarray(np.stack([padded, padded, padded], axis=-1), mode="RGB").save(tmp_in)

    # Upscale 4x via GPU Real-ESRGAN anime model for ultra-clean curved vector-like strokes!
    if os.path.exists(ESRGAN_BIN):
        cmd = [
            ESRGAN_BIN,
            "-i", tmp_in,
            "-o", tmp_x4,
            "-m", ESRGAN_MODELS,
            "-n", "realesrgan-x4plus-anime",
            "-s", "4",
        ]
        subprocess.run(cmd, check=True)
        hi = Image.open(tmp_x4).convert("L")
    else:
        hi = Image.open(tmp_in).convert("L").resize((strip_w * 4, strip_h * 4), Image.Resampling.BICUBIC)

    # Resize to clean power-friendly 4096x192 and apply crisp anti-aliased threshold
    hi = hi.resize((4096, 192), Image.Resampling.BICUBIC)
    arr = np.array(hi, dtype=np.float32) / 255.0
    # Smooth crisp anti-aliased edge around 0.45..0.58
    crisp = np.clip((arr - 0.40) / 0.22, 0.0, 1.0)
    # Smoothstep for silky 4K anti-aliasing
    crisp = crisp * crisp * (3.0 - 2.0 * crisp)

    out_u8 = np.clip(np.round(crisp * 255.0), 0, 255).astype(np.uint8)
    out_rgb = np.stack([out_u8, out_u8, out_u8], axis=-1)
    text_out = os.path.join(TEX_DIR, "forest_text.png")
    Image.fromarray(out_rgb, mode="RGB").save(text_out, optimize=True)
    print(f"Saved 4K Forest scrolling text strip -> {text_out} (4096x192)")
    return crisp


def render_preview(u_hi, v_hi, mask, hills_np, text_strip):
    # Preview exactly what the UE5 Mode 6 shader will render!
    H, W = mask.shape
    tw = text_strip.shape[1]
    th = text_strip.shape[0]
    scroll_off = 0.08
    # Visible window = 237/900 of our padded strip
    tu = np.mod(u_hi * (237.0 / 900.0) + scroll_off, 1.0)
    tv = np.clip(v_hi, 0.0, 1.0)
    ix = np.clip((tu * (tw - 1)).astype(np.int32), 0, tw - 1)
    iy = np.clip((tv * (th - 1)).astype(np.int32), 0, th - 1)
    ink = text_strip[iy, ix] * mask

    # Exact HILLBACK.CLX +128 palette shift: moonlit blue clouds -> luminous lavender-silver/amethyst text!
    cloud_lum = np.clip(hills_np[..., 2] * 1.15 + hills_np[..., 1] * 0.35, 0.0, 1.0)[..., None]
    lum_p = np.power(cloud_lum, 0.85)
    text_col = (1.0 - lum_p) * np.array([0.14, 0.10, 0.20]) + lum_p * np.array([0.88, 0.76, 0.96])
    comp = np.clip(hills_np * (1.0 - ink[..., None]) + text_col * ink[..., None], 0.0, 1.0)
    out = "/tmp/forest_mapped_preview.png"
    Image.fromarray((comp * 255).astype(np.uint8)).resize((1280, 800), Image.Resampling.LANCZOS).save(out)
    print(f"Saved preview composite -> {out}")


if __name__ == "__main__":
    hills_np, foliage_alpha = build_forest_hills_hybrid()
    u_hi, v_hi, mask, hills_np = build_forest_uv_map(hills_np, foliage_alpha)
    text_strip = build_forest_text_strip()
    render_preview(u_hi, v_hi, mask, hills_np, text_strip)
