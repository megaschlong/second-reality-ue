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


def build_forest_hills_4k():
    """Extract authentic 1993 FOREST/HILLBACK.CLX (moonlit blue clouds + dark green oak trees)
    and upscale to 2560x1920 via GPU Real-ESRGAN."""
    print("Extracting authentic FOREST/HILLBACK.CLX (blue moonlit clouds + green trees)...")
    raw = open(os.path.join(FOREST_REF, "HILLBACK.CLX"), "rb").read()
    pal = np.frombuffer(raw[10:778], dtype=np.uint8).reshape(256, 3) * 4
    pix = np.frombuffer(raw[778 : 778 + 64000], dtype=np.uint8).reshape(200, 320)
    rgb = pal[pix]

    tmp_in = "/tmp/forest_hillback_raw.png"
    tmp_x4 = "/tmp/forest_hillback_x4.png"
    Image.fromarray(rgb, mode="RGB").save(tmp_in)

    if os.path.exists(ESRGAN_BIN):
        subprocess.run(
            [ESRGAN_BIN, "-i", tmp_in, "-o", tmp_x4, "-m", ESRGAN_MODELS, "-n", "realesrgan-x4plus-anime", "-s", "4"],
            check=True,
        )
        hi = Image.open(tmp_x4).convert("RGB").resize((2560, 1920), Image.Resampling.LANCZOS)
    else:
        hi = Image.fromarray(rgb, mode="RGB").resize((2560, 1920), Image.Resampling.BICUBIC)

    hills_path = os.path.join(TEX_DIR, "forest_hills.png")
    hi.save(hills_path, optimize=True)
    print(f"Saved authentic 4K blue-cloud Forest background -> {hills_path} {hi.size}")
    return hi


def build_forest_uv_map():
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

    # Load 4K forest_hills.png to match dimensions and sharpen foreground leaf occlusion mask!
    hills_path = os.path.join(TEX_DIR, "forest_hills.png")
    hills_img = Image.open(hills_path).convert("RGB")
    W, H = hills_img.size
    print(f"Target 4K forest_hills.png dimensions: {W}x{H}")

    # Upscale smooth U, V to target resolution with bicubic interpolation
    u_hi = np.array(Image.fromarray(u_fill, mode="F").resize((W, H), Image.Resampling.BICUBIC), dtype=np.float32)
    v_hi = np.array(Image.fromarray(v_fill, mode="F").resize((W, H), Image.Resampling.BICUBIC), dtype=np.float32)
    u_hi = np.clip(u_hi, 0.0, 1.0)
    v_hi = np.clip(v_hi, 0.0, 1.0)

    # Upscale original POS surface mask, then refine foreground leaf silhouettes from 4K forest_hills.png!
    mask_lo = valid.astype(np.float32)
    mask_dil_u8 = np.array(
        Image.fromarray((mask_lo * 255).astype(np.uint8)).filter(ImageFilter.MaxFilter(5)),
        dtype=np.float32,
    ) / 255.0
    mask_dil = gaussian_blur_2d(mask_dil_u8, 1.4)
    mask_base_hi = np.array(
        Image.fromarray(gaussian_blur_2d(mask_lo, 1.2), mode="F").resize((W, H), Image.Resampling.BICUBIC),
        dtype=np.float32,
    )
    mask_dil_hi = np.array(Image.fromarray(mask_dil, mode="F").resize((W, H), Image.Resampling.BICUBIC), dtype=np.float32)

    hills_np = np.array(hills_img, dtype=np.float32) / 255.0
    r_c, g_c, b_c = hills_np[..., 0], hills_np[..., 1], hills_np[..., 2]
    # Authentic HILLBACK.CLX has moonlit COBALT-BLUE clouds (B > G and B > 0.14) vs dark GREEN/BROWN oak leaves (G >= B or dark)!
    cloud_blue = np.clip((b_c - 0.12) / 0.14, 0.0, 1.0) * np.clip(((b_c - g_c) - 0.03) / 0.08, 0.0, 1.0)

    # Inside the smooth POS cloud corridor, carve crisp 4K foreground oak-leaf occlusion directly from blue-vs-green!
    refined_mask = np.clip(mask_dil_hi * 1.15, 0.0, 1.0) * np.clip(mask_base_hi * 0.22 + cloud_blue * 0.96, 0.0, 1.0)
    refined_mask = np.clip((refined_mask - 0.28) / 0.34, 0.0, 1.0)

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
    build_forest_hills_4k()
    u_hi, v_hi, mask, hills_np = build_forest_uv_map()
    text_strip = build_forest_text_strip()
    render_preview(u_hi, v_hi, mask, hills_np, text_strip)
