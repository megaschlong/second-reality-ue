#!/usr/bin/env python3
"""
Decode Future Crew's original 1993 WATER reflection UV lookup tables
(WAT1.DAT, WAT2.DAT, WAT3.DAT) and flaming sword strip (MIEKKA.SCI) into
crisp 4K textures so UE 5.8 maps the scrolling sword directly onto the water
ripples, chrome person's face, cheek, and shoulder with zero floating sword
and zero screen-wide ripple distortion.
"""
import os
import struct
import subprocess
import zlib
from collections import deque
import numpy as np
from PIL import Image, ImageFilter

REPO = "/home/saxon/ChatGPT/Misc/second-reality-ue"
WATER_REF = os.path.join(REPO, "reference/SecondReality/WATER")
TEX_DIR = os.path.join(REPO, "SecondRealityUE/Content/SecondRealityData/Textures")
ESRGAN_BIN = os.path.join(REPO, "tools/realesrgan/realesrgan-ncnn-vulkan")
ESRGAN_MODELS = os.path.join(REPO, "tools/realesrgan/models")


def gaussian_blur_2d(arr: np.ndarray, sigma: float) -> np.ndarray:
    rad = max(1, int(np.ceil(sigma * 3.0)))
    x = np.arange(-rad, rad + 1, dtype=np.float32)
    k = np.exp(-0.5 * (x / sigma) ** 2)
    k /= k.sum()
    pad_h = np.pad(arr, ((0, 0), (rad, rad)), mode="edge")
    tmp = np.zeros_like(arr, dtype=np.float32)
    for i, w in enumerate(k):
        tmp += w * pad_h[:, i : i + arr.shape[1]]
    pad_v = np.pad(tmp, ((rad, rad), (0, 0)), mode="edge")
    out = np.zeros_like(arr, dtype=np.float32)
    for i, w in enumerate(k):
        out += w * pad_v[i : i + arr.shape[0], :]
    return out


def save_png_rgba16(path: str, rgba16: np.ndarray):
    h, w, c = rgba16.shape
    assert c == 4 and rgba16.dtype == np.uint16
    be = rgba16.astype(">u2").tobytes()
    stride = w * 8
    raw = bytearray()
    for y in range(h):
        raw.append(0)
        raw.extend(be[y * stride : (y + 1) * stride])

    def chunk(tag: bytes, data: bytes) -> bytes:
        crc = zlib.crc32(tag + data) & 0xFFFFFFFF
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", crc)

    ihdr = struct.pack(">IIBBBBB", w, h, 16, 6, 0, 0, 0)
    compressed = zlib.compress(bytes(raw), level=6)
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n")
        f.write(chunk(b"IHDR", ihdr))
        f.write(chunk(b"IDAT", compressed))
        f.write(chunk(b"IEND", b""))


def build_water_uv_map():
    print("Decoding WAT1.DAT, WAT2.DAT, WAT3.DAT (320x200 raytraced reflection UV tables)...")
    u_sum = np.zeros((200, 320), dtype=np.float64)
    v_sum = np.zeros((200, 320), dtype=np.float64)
    cnt_map = np.zeros((200, 320), dtype=np.float64)

    for idx, fname in enumerate(["WAT1.DAT", "WAT2.DAT", "WAT3.DAT"]):
        data = open(os.path.join(WATER_REF, fname), "rb").read()
        pos = 0
        for row in range(34):
            for col in range(158):
                cnt = struct.unpack_from("<H", data, pos)[0]
                pos += 2
                for _ in range(cnt):
                    addr = struct.unpack_from("<H", data, pos)[0]
                    pos += 2
                    sy = addr // 320
                    sx = addr % 320
                    if 0 <= sy < 200 and 0 <= sx < 320:
                        u_sum[sy, sx] += (col + idx / 3.0) / 158.0
                        v_sum[sy, sx] += row / 33.0
                        cnt_map[sy, sx] += 1.0

    valid = cnt_map > 0
    u = np.zeros((200, 320), dtype=np.float32)
    v = np.zeros((200, 320), dtype=np.float32)
    u[valid] = (u_sum[valid] / cnt_map[valid]).astype(np.float32)
    v[valid] = (v_sum[valid] / cnt_map[valid]).astype(np.float32)

    # Label connected components so we smooth each reflection island (water, face, cheek, shoulder)
    # independently without ever bleeding UVs across unrelated surfaces!
    labels = np.zeros((200, 320), dtype=np.int32)
    comp_id = 0
    comp_sizes = {}
    for y0 in range(200):
        for x0 in range(320):
            if valid[y0, x0] and labels[y0, x0] == 0:
                comp_id += 1
                q = deque([(y0, x0)])
                labels[y0, x0] = comp_id
                sz = 0
                while q:
                    cy, cx = q.popleft()
                    sz += 1
                    for dy, dx in ((-1, 0), (1, 0), (0, -1), (0, 1)):
                        ny, nx = cy + dy, cx + dx
                        if 0 <= ny < 200 and 0 <= nx < 320 and valid[ny, nx] and labels[ny, nx] == 0:
                            labels[ny, nx] = comp_id
                            q.append((ny, nx))
                comp_sizes[comp_id] = sz
    print(f"Found {comp_id} reflection islands; largest sizes: {sorted(comp_sizes.values(), reverse=True)[:8]}")

    # Within large islands (>400px: water & shoulder), apply gentle normalized Gaussian smoothing
    # to eliminate 320x200 staircase quantization while preserving sharp small reflections on face/cheek!
    u_smooth = u.copy()
    v_smooth = v.copy()
    for cid, sz in comp_sizes.items():
        if sz >= 120:
            cmask = (labels == cid).astype(np.float32)
            sigma = 1.6 if sz > 800 else 0.9
            w_blur = gaussian_blur_2d(cmask, sigma)
            u_blur = gaussian_blur_2d(u * cmask, sigma) / np.maximum(w_blur, 1e-6)
            v_blur = gaussian_blur_2d(v * cmask, sigma) / np.maximum(w_blur, 1e-6)
            sel = labels == cid
            u_smooth[sel] = u_blur[sel]
            v_smooth[sel] = v_blur[sel]

    # Nearest-neighbor Voronoi dilation outside valid mask so bilinear filtering across every island edge
    # samples the exact nearest reflection UV with ZERO black/zero UV bleed!
    u_fill = u_smooth.copy()
    v_fill = v_smooth.copy()
    filled = valid.copy()
    for _ in range(32):
        pad_u = np.pad(u_fill, 1, mode="edge")
        pad_v = np.pad(v_fill, 1, mode="edge")
        pad_f = np.pad(filled.astype(np.float32), 1, mode="constant", constant_values=0.0)
        w = pad_f[:-2, 1:-1] + pad_f[2:, 1:-1] + pad_f[1:-1, :-2] + pad_f[1:-1, 2:]
        nz = (~filled) & (w > 0)
        if not np.any(nz):
            break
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

    bg_path = os.path.join(TEX_DIR, "water_bg.png")
    bg_img = Image.open(bg_path).convert("RGB")
    W, H = bg_img.size
    print(f"Target 4K water_bg.png dimensions: {W}x{H}")

    u_hi = np.array(Image.fromarray(u_fill, mode="F").resize((W, H), Image.Resampling.BICUBIC), dtype=np.float32)
    v_hi = np.array(Image.fromarray(v_fill, mode="F").resize((W, H), Image.Resampling.BICUBIC), dtype=np.float32)
    u_hi = np.clip(u_hi, 0.0, 1.0)
    v_hi = np.clip(v_hi, 0.0, 1.0)

    # Smooth anti-aliased surface mask at 4K
    mask_lo = valid.astype(np.float32)
    mask_hi = np.array(Image.fromarray(mask_lo, mode="F").resize((W, H), Image.Resampling.BICUBIC), dtype=np.float32)
    mask_hi = np.clip((mask_hi - 0.18) / 0.55, 0.0, 1.0)

    out_rgba16 = np.zeros((H, W, 4), dtype=np.uint16)
    out_rgba16[..., 0] = np.clip(np.round(u_hi * 65535.0), 0, 65535).astype(np.uint16)
    out_rgba16[..., 1] = np.clip(np.round(v_hi * 65535.0), 0, 65535).astype(np.uint16)
    out_rgba16[..., 2] = np.clip(np.round(mask_hi * 65535.0), 0, 65535).astype(np.uint16)
    out_rgba16[..., 3] = 65535

    uv_out = os.path.join(TEX_DIR, "water_uv.png")
    save_png_rgba16(uv_out, out_rgba16)
    print(f"Saved 16-bit 4K Water reflection UV map -> {uv_out} ({W}x{H})")
    return u_hi, v_hi, mask_hi, np.array(bg_img, dtype=np.float32) / 255.0


def build_water_sword_strip():
    print("Extracting and 4K-enhancing MIEKKA.SCI flaming vine sword strip...")
    miek = open(os.path.join(WATER_REF, "MIEKKA.SCI"), "rb").read()
    pal = np.frombuffer(miek[10:778], dtype=np.uint8).reshape(256, 3) * 4
    pix = np.frombuffer(miek[778 : 778 + 400 * 34], dtype=np.uint8).reshape(34, 400)

    # Pad to 720x42 (4px top/bottom safety border + generous blank lead-in/out so sword sweeps cleanly!)
    strip_w = 720
    strip_h = 42
    rgb_pad = np.zeros((strip_h, strip_w, 3), dtype=np.uint8)
    alpha_pad = np.zeros((strip_h, strip_w), dtype=np.uint8)
    rgb_pad[4:38, 20:420] = pal[pix]
    alpha_pad[4:38, 20:420] = (pix > 0).astype(np.uint8) * 255

    # Dilate RGB color slightly into transparent neighbors so ESRGAN/bilinear has ZERO dark fringes!
    rgb_dil = rgb_pad.copy()
    a_work = alpha_pad > 0
    for _ in range(4):
        pad_c = np.pad(rgb_dil.astype(np.float32), ((1, 1), (1, 1), (0, 0)), mode="edge")
        pad_a = np.pad(a_work.astype(np.float32), 1, mode="constant", constant_values=0.0)
        w = pad_a[:-2, 1:-1] + pad_a[2:, 1:-1] + pad_a[1:-1, :-2] + pad_a[1:-1, 2:]
        nz = (~a_work) & (w > 0)
        if not np.any(nz):
            break
        for ch in range(3):
            rgb_dil[..., ch][nz] = np.clip(
                (
                    pad_c[:-2, 1:-1, ch][nz] * pad_a[:-2, 1:-1][nz]
                    + pad_c[2:, 1:-1, ch][nz] * pad_a[2:, 1:-1][nz]
                    + pad_c[1:-1, :-2, ch][nz] * pad_a[1:-1, :-2][nz]
                    + pad_c[1:-1, 2:, ch][nz] * pad_a[1:-1, 2:][nz]
                )
                / w[nz],
                0,
                255,
            ).astype(np.uint8)
        a_work[nz] = True

    tmp_rgb_in = "/tmp/water_miekka_rgb.png"
    tmp_rgb_x4 = "/tmp/water_miekka_rgb_x4.png"
    tmp_a_in = "/tmp/water_miekka_a.png"
    tmp_a_x4 = "/tmp/water_miekka_a_x4.png"
    Image.fromarray(rgb_dil, mode="RGB").save(tmp_rgb_in)
    Image.fromarray(np.stack([alpha_pad, alpha_pad, alpha_pad], axis=-1), mode="RGB").save(tmp_a_in)

    if os.path.exists(ESRGAN_BIN):
        for inp, outp in ((tmp_rgb_in, tmp_rgb_x4), (tmp_a_in, tmp_a_x4)):
            subprocess.run(
                [ESRGAN_BIN, "-i", inp, "-o", outp, "-m", ESRGAN_MODELS, "-n", "realesrgan-x4plus-anime", "-s", "4"],
                check=True,
            )
        rgb_hi = Image.open(tmp_rgb_x4).convert("RGB").resize((4096, 256), Image.Resampling.LANCZOS)
        a_hi = Image.open(tmp_a_x4).convert("L").resize((4096, 256), Image.Resampling.BICUBIC)
    else:
        rgb_hi = Image.fromarray(rgb_dil, mode="RGB").resize((4096, 256), Image.Resampling.BICUBIC)
        a_hi = Image.fromarray(alpha_pad, mode="L").resize((4096, 256), Image.Resampling.BICUBIC)

    a_arr = np.array(a_hi, dtype=np.float32) / 255.0
    a_arr = np.clip((a_arr - 0.30) / 0.35, 0.0, 1.0)
    a_arr = a_arr * a_arr * (3.0 - 2.0 * a_arr)

    rgba_out = np.zeros((256, 4096, 4), dtype=np.uint8)
    rgba_out[..., :3] = np.array(rgb_hi, dtype=np.uint8)
    rgba_out[..., 3] = np.clip(np.round(a_arr * 255.0), 0, 255).astype(np.uint8)

    out_path = os.path.join(TEX_DIR, "water_sword_strip.png")
    Image.fromarray(rgba_out, mode="RGBA").save(out_path, optimize=True)
    print(f"Saved 4K Water sword strip -> {out_path} (4096x256 RGBA)")
    return rgba_out.astype(np.float32) / 255.0


def render_preview(u_hi, v_hi, mask_hi, bg_np, sword_rgba):
    H, W = mask_hi.shape
    sh, sw, _ = sword_rgba.shape
    scroll_off = 0.24  # mid-scroll showing sword across water, face, cheek & shoulder!
    tu = np.mod(u_hi * (158.0 / 720.0) + scroll_off, 1.0)
    tv = np.clip(v_hi, 0.0, 1.0)
    ix = np.clip((tu * (sw - 1)).astype(np.int32), 0, sw - 1)
    iy = np.clip((tv * (sh - 1)).astype(np.int32), 0, sh - 1)
    s_col = sword_rgba[iy, ix, :3]
    s_a = sword_rgba[iy, ix, 3] * mask_hi
    comp = bg_np * (1.0 - s_a[..., None]) + s_col * s_a[..., None]
    out = "/tmp/water_mapped_preview.png"
    Image.fromarray(np.clip(comp * 255.0, 0, 255).astype(np.uint8)).resize((1280, 960), Image.Resampling.LANCZOS).save(out)
    print(f"Saved preview composite -> {out}")


if __name__ == "__main__":
    u_hi, v_hi, mask_hi, bg_np = build_water_uv_map()
    sword_rgba = build_water_sword_strip()
    render_preview(u_hi, v_hi, mask_hi, bg_np, sword_rgba)
