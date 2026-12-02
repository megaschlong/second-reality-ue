#!/usr/bin/env python3
"""
High-craft 4K Neural Super-Resolution & Restoration Pipeline for Second Reality.
Uses realesrgan-ncnn-vulkan (GPU Vulkan on RX 9070 XT) with 8-way TTA (-x),
VGA non-square pixel aspect correction, 6-bit VGA de-dithering pre-pass,
dual-model blending (x4plus + x4plus-anime), 8x->4K supersampling, and
targeted cleanups for 1993 text bitmaps (SECOND REALITY, FUTURE CREW).
"""
import os
import struct
import subprocess
import tempfile
import wave
import numpy as np
from PIL import Image, ImageFilter, ImageEnhance

REPO = "/home/saxon/ChatGPT/Misc/second-reality-ue/reference/SecondReality"
AUDIO_SRC = "/home/saxon/ChatGPT/Misc/second-reality-ue/extracted/audio"
DATA_OUT = "/home/saxon/ChatGPT/Misc/second-reality-ue/SecondRealityUE/Content/SecondRealityData"
TEX_OUT = os.path.join(DATA_OUT, "Textures")
CRED_OUT = os.path.join(TEX_OUT, "credits")
AUDIO_OUT = os.path.join(DATA_OUT, "Audio")
ESRGAN_BIN = "/home/saxon/ChatGPT/Misc/second-reality-ue/tools/realesrgan/realesrgan-ncnn-vulkan"
ESRGAN_MODELS = "/home/saxon/ChatGPT/Misc/second-reality-ue/tools/realesrgan/models"

os.makedirs(TEX_OUT, exist_ok=True)
os.makedirs(CRED_OUT, exist_ok=True)
os.makedirs(AUDIO_OUT, exist_ok=True)


def decode_lbm(path):
    data = open(path, "rb").read()
    form_type = data[8:12]
    pos = 12
    bmhd = cmap = body = None
    while pos + 8 <= len(data):
        cid = data[pos:pos+4]
        clen = struct.unpack_from(">I", data, pos+4)[0]
        cdata = data[pos+8:pos+8+clen]
        pos += 8 + clen + (clen & 1)
        if cid == b"BMHD":
            w, h, x, y, nplanes, masking, comp, pad, trans, xa, ya, pw, ph = struct.unpack_from(">HHhhBBBBHBBhh", cdata, 0)
            bmhd = (w, h, nplanes, masking, comp)
        elif cid == b"CMAP":
            n = (len(cdata) // 3) * 3
            cmap = np.frombuffer(cdata[:n], dtype=np.uint8).reshape(-1, 3)
        elif cid == b"BODY":
            body = cdata

    w, h, nplanes, masking, comp = bmhd
    if comp == 1:
        raw = bytearray()
        i = 0
        blen = len(body)
        while i < blen:
            n = body[i]; i += 1
            if n < 128:
                raw.extend(body[i:i+n+1]); i += n+1
            elif n > 128:
                if i < blen:
                    raw.extend(bytes([body[i]]) * (257 - n)); i += 1
        pixels_raw = bytes(raw)
    else:
        pixels_raw = body

    if form_type == b"PBM ":
        rb = (w + 1) & ~1
        need = rb * h
        if len(pixels_raw) < need:
            pixels_raw = pixels_raw + bytes(need - len(pixels_raw))
        arr = np.frombuffer(pixels_raw[:need], dtype=np.uint8).reshape(h, rb)[:, :w]
    else:
        pb = ((w + 15) // 16) * 2
        rs = pb * (nplanes + (1 if masking == 1 else 0))
        arr = np.zeros((h, w), dtype=np.uint8)
        for y in range(h):
            for p in range(nplanes):
                po = y * rs + p * pb
                if po + pb <= len(pixels_raw):
                    arr[y] |= (np.unpackbits(np.frombuffer(pixels_raw[po:po+pb], dtype=np.uint8))[:w] << p)

    full_cmap = np.zeros((256, 3), dtype=np.uint8)
    if cmap is None:
        full_cmap[:, 0] = full_cmap[:, 1] = full_cmap[:, 2] = np.arange(256, dtype=np.uint8)
    else:
        full_cmap[:min(256, len(cmap))] = cmap[:256]
    return Image.fromarray(full_cmap[arr], mode="RGB")


def fast_bilateral_denoise(im, sigma_color=14.0, radius=1):
    """Edge-preserving bilateral pre-filter to gently smooth 1993 6-bit VGA stipple dithering without blurring crisp edges."""
    arr = np.array(im, dtype=np.float32)
    h, w, _ = arr.shape
    acc = np.zeros_like(arr)
    wsum = np.zeros((h, w, 1), dtype=np.float32)
    inv_2sc2 = 1.0 / (2.0 * sigma_color * sigma_color)

    for dy in range(-radius, radius + 1):
        for dx in range(-radius, radius + 1):
            sp_w = np.exp(-(dx * dx + dy * dy) / (2.0 * (radius * 0.85 + 0.3) ** 2))
            shifted = np.roll(np.roll(arr, dy, axis=0), dx, axis=1)
            diff2 = np.sum((shifted - arr) ** 2, axis=2, keepdims=True) / 3.0
            wt = sp_w * np.exp(-diff2 * inv_2sc2)
            acc += shifted * wt
            wsum += wt

    out = np.clip(acc / np.maximum(wsum, 1e-6), 0, 255).astype(np.uint8)
    return Image.fromarray(out, mode="RGB")


def run_esrgan(in_img, model="realesrgan-x4plus", scale=4, tta=True):
    with tempfile.TemporaryDirectory() as td:
        inp = os.path.join(td, "in.png")
        outp = os.path.join(td, "out.png")
        in_img.save(inp)
        cmd = [ESRGAN_BIN, "-i", inp, "-o", outp, "-m", ESRGAN_MODELS, "-n", model, "-s", str(scale), "-f", "png"]
        if tta:
            cmd.append("-x")
        res = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        if res.returncode != 0 or not os.path.exists(outp):
            raise RuntimeError(f"Real-ESRGAN failed ({model}): {res.stderr.decode(errors='ignore')}")
        return Image.open(outp).convert("RGB")


def blend_images(a, b, alpha_b):
    if a.size != b.size:
        b = b.resize(a.size, Image.Resampling.LANCZOS)
    aa = np.array(a, dtype=np.float32)
    bb = np.array(b, dtype=np.float32)
    out = np.clip(aa * (1.0 - alpha_b) + bb * alpha_b, 0, 255).astype(np.uint8)
    return Image.fromarray(out, mode="RGB")


def clean_black_bg(im, thresh_lo=8.0, thresh_hi=22.0):
    arr = np.array(im, dtype=np.float32)
    mx = np.max(arr, axis=2, keepdims=True)
    ramp = np.clip((mx - thresh_lo) / max(1.0, (thresh_hi - thresh_lo)), 0.0, 1.0)
    ramp = ramp * ramp * (3.0 - 2.0 * ramp)
    return Image.fromarray(np.clip(arr * ramp, 0, 255).astype(np.uint8), mode="RGB")


def clean_white_bg(im, thresh_lo=238.0, thresh_hi=250.0):
    arr = np.array(im, dtype=np.float32)
    mn = np.min(arr, axis=2, keepdims=True)
    t = np.clip((mn - thresh_lo) / max(1.0, (thresh_hi - thresh_lo)), 0.0, 1.0)
    t = t * t * (3.0 - 2.0 * t)
    out = arr * (1.0 - t) + 255.0 * t
    return Image.fromarray(np.clip(out, 0, 255).astype(np.uint8), mode="RGB")


def enhance_hero_artworks():
    print("=== Enhancing ALL Hero Second Reality Artworks for Native 4K (GPU Vulkan Real-ESRGAN) ===")

    # 1. BEG/SRTITLE.LBM ("SECOND REALITY" metallic text + blue creature on pure white)
    # 320x400 Mode-X -> square-pixel aspect is 534x400 (4:3)
    print("  [1/9] beg_title.png (SECOND REALITY title & 3D beveled text)...")
    im = decode_lbm(os.path.join(REPO, "BEG/SRTITLE.LBM"))
    sq = im.resize((534, 400), Image.Resampling.LANCZOS)
    pre = fast_bilateral_denoise(sq, sigma_color=15.0, radius=1)
    # Run anime x4 (strips 90s text anti-aliasing noise & creates razor-sharp bevels!)
    up_anime = run_esrgan(pre, model="realesrgan-x4plus-anime", scale=4, tta=True)
    up_photo = run_esrgan(pre, model="realesrgan-x4plus", scale=4, tta=True)
    # Use 82% anime (ultra-clean text & crisp bevels) + 18% x4plus (smooth airbrush texture on creature)
    hi = blend_images(up_anime, up_photo, 0.18)
    # 2nd pass x2 refinement + supersample down to crisp 2880x2160 (native 4K vertical resolution!)
    hi2 = run_esrgan(hi, model="realesr-animevideov3", scale=2, tta=False)
    hi_4k = hi2.resize((2880, 2160), Image.Resampling.LANCZOS)
    hi_4k = clean_white_bg(hi_4k, 236.0, 249.0)
    hi_4k = hi_4k.filter(ImageFilter.UnsharpMask(radius=1.5, percent=70, threshold=2))
    hi_4k.convert("RGBA").save(os.path.join(TEX_OUT, "beg_title.png"), optimize=True)
    print("        -> saved beg_title.png", hi_4k.size)

    # 2. END/PIC.LBM ("FUTURE CREW" metallic hex nuts + recessed chrome text)
    print("  [2/9] end_nuts.png (FUTURE CREW engraved steel hex nuts)...")
    im = decode_lbm(os.path.join(REPO, "END/PIC.LBM"))
    sq = im.resize((534, 400), Image.Resampling.LANCZOS)
    pre = fast_bilateral_denoise(sq, sigma_color=12.0, radius=1)
    up_anime = run_esrgan(pre, model="realesrgan-x4plus-anime", scale=4, tta=True)
    up_photo = run_esrgan(pre, model="realesrgan-x4plus", scale=4, tta=True)
    hi = blend_images(up_anime, up_photo, 0.45)
    hi2 = run_esrgan(hi, model="realesr-animevideov3", scale=2, tta=False)
    hi_4k = hi2.resize((2880, 2160), Image.Resampling.LANCZOS)
    hi_4k = clean_black_bg(hi_4k, 8.0, 20.0)
    hi_4k = hi_4k.filter(ImageFilter.UnsharpMask(radius=1.4, percent=65, threshold=2))
    hi_4k.convert("RGBA").save(os.path.join(TEX_OUT, "end_nuts.png"), optimize=True)
    print("        -> saved end_nuts.png", hi_4k.size)

    # 3. ALKU/HOI.LBM (Marvel's panoramic moonlit horizon - shared seamlessly by Alku, U2A, and PAM!)
    print("  [3/9] alku_horizon.png (4K panoramic moonlit mountains for Alku/U2A/PAM)...")
    im = decode_lbm(os.path.join(REPO, "ALKU/HOI.LBM")).crop((0, 0, 640, 152))
    sq = im.resize((640, 182), Image.Resampling.LANCZOS)
    pre = fast_bilateral_denoise(sq, sigma_color=10.0, radius=1)
    up_photo = run_esrgan(pre, model="realesrgan-x4plus", scale=4, tta=True)
    up_anime = run_esrgan(pre, model="realesrgan-x4plus-anime", scale=4, tta=True)
    hi = blend_images(up_photo, up_anime, 0.28)
    hi2 = run_esrgan(hi, model="realesr-animevideov3", scale=2, tta=False)
    hi_4k = hi2.resize((4096, 1168), Image.Resampling.LANCZOS)
    hi_4k = hi_4k.filter(ImageFilter.UnsharpMask(radius=1.3, percent=60, threshold=2))
    hi_4k.convert("RGBA").save(os.path.join(TEX_OUT, "alku_horizon.png"), optimize=True)
    # Also save right half as u2a_bg.png for completeness
    hi_4k.crop((2048, 0, 4096, 1168)).convert("RGBA").save(os.path.join(TEX_OUT, "u2a_bg.png"), optimize=True)
    print("        -> saved alku_horizon.png", hi_4k.size, "& u2a_bg.png (2048, 1168)")

    # 4. LENS/LENSPIC.LBM (Marvel's glowing-eyed demon face for Lens & 4K Rotozoomer)
    print("  [4/9] lens_face.png (Marvel's demon face for Lens & Rotozoomer)...")
    im = decode_lbm(os.path.join(REPO, "LENS/LENSPIC.LBM"))
    sq = im.resize((320, 240), Image.Resampling.LANCZOS)
    pre = fast_bilateral_denoise(sq, sigma_color=12.0, radius=1)
    up_photo = run_esrgan(pre, model="realesrgan-x4plus", scale=4, tta=True)
    up_anime = run_esrgan(pre, model="realesrgan-x4plus-anime", scale=4, tta=True)
    hi = blend_images(up_photo, up_anime, 0.35)
    hi2 = run_esrgan(hi, model="realesrgan-x4plus", scale=4, tta=False)
    hi_4k = hi2.resize((2560, 1920), Image.Resampling.LANCZOS)
    hi_4k = clean_black_bg(hi_4k, 6.0, 16.0)
    hi_4k = hi_4k.filter(ImageFilter.UnsharpMask(radius=1.4, percent=55, threshold=2))
    hi_4k.convert("RGBA").save(os.path.join(TEX_OUT, "lens_face.png"), optimize=True)
    print("        -> saved lens_face.png", hi_4k.size)

    # 5. FOREST/HILLBACK.LBM (Raytraced emerald forest hills)
    print("  [5/9] forest_hills.png (Emerald forest hills)...")
    im = decode_lbm(os.path.join(REPO, "FOREST/HILLBACK.LBM"))
    sq = im.resize((320, 240), Image.Resampling.LANCZOS)
    pre = fast_bilateral_denoise(sq, sigma_color=12.0, radius=1)
    up_photo = run_esrgan(pre, model="realesrgan-x4plus", scale=4, tta=True)
    up_anime = run_esrgan(pre, model="realesrgan-x4plus-anime", scale=4, tta=True)
    hi = blend_images(up_photo, up_anime, 0.30)
    hi2 = run_esrgan(hi, model="realesr-animevideov3", scale=2, tta=False)
    hi_4k = hi2.resize((2560, 1920), Image.Resampling.LANCZOS)
    hi_4k = hi_4k.filter(ImageFilter.UnsharpMask(radius=1.4, percent=60, threshold=2))
    hi_4k.convert("RGBA").save(os.path.join(TEX_OUT, "forest_hills.png"), optimize=True)
    print("        -> saved forest_hills.png", hi_4k.size)

    # 6. WATER/FINAL.LBM (Raytraced dark-blue mirror spheres & water ripples)
    print("  [6/9] water_bg.png (Mirror spheres & concentric water ripples)...")
    im = decode_lbm(os.path.join(REPO, "WATER/FINAL.LBM"))
    sq = im.resize((320, 240), Image.Resampling.LANCZOS)
    pre = fast_bilateral_denoise(sq, sigma_color=14.0, radius=1)
    up_anime = run_esrgan(pre, model="realesrgan-x4plus-anime", scale=4, tta=True)
    up_photo = run_esrgan(pre, model="realesrgan-x4plus", scale=4, tta=True)
    hi = blend_images(up_anime, up_photo, 0.40)
    hi2 = run_esrgan(hi, model="realesr-animevideov3", scale=2, tta=False)
    hi_4k = hi2.resize((2560, 1920), Image.Resampling.LANCZOS)
    hi_4k.convert("RGBA").save(os.path.join(TEX_OUT, "water_bg.png"), optimize=True)
    print("        -> saved water_bg.png", hi_4k.size)

    # 7. WATER/SWORD.LBM (Flaming vine-wrapped emerald sword sprite with clean alpha!)
    print("  [7/9] water_sword.png (Flaming vine sword sprite)...")
    im = decode_lbm(os.path.join(REPO, "WATER/SWORD.LBM")).crop((0, 0, 400, 46))
    up_anime = run_esrgan(im, model="realesrgan-x4plus-anime", scale=4, tta=True)
    up_photo = run_esrgan(im, model="realesrgan-x4plus", scale=4, tta=True)
    hi = blend_images(up_anime, up_photo, 0.45)
    hi = hi.resize((2400, 276), Image.Resampling.LANCZOS)
    hi = hi.filter(ImageFilter.UnsharpMask(radius=1.2, percent=70, threshold=2))
    rgba = hi.convert("RGBA")
    arr = np.array(rgba)
    lum = np.max(arr[:, :, :3], axis=2).astype(np.float32)
    alpha = np.clip((lum - 10.0) * 6.5, 0.0, 255.0).astype(np.uint8)
    arr[:, :, 3] = alpha
    Image.fromarray(arr, mode="RGBA").save(os.path.join(TEX_OUT, "water_sword.png"), optimize=True)
    print("        -> saved water_sword.png", hi.size)

    # 8. JPLOGO/ICEKNGDM.LBM (Marvel's Ice Kingdom valkyrie riding polar bear)
    print("  [8/9] jplogo_ice.png (Ice Kingdom valkyrie & polar bear)...")
    im = decode_lbm(os.path.join(REPO, "JPLOGO/ICEKNGDM.LBM")).crop((70, 0, 256, 400))
    sq = im.resize((310, 400), Image.Resampling.LANCZOS)
    pre = fast_bilateral_denoise(sq, sigma_color=14.0, radius=1)
    up_anime = run_esrgan(pre, model="realesrgan-x4plus-anime", scale=4, tta=True)
    up_photo = run_esrgan(pre, model="realesrgan-x4plus", scale=4, tta=True)
    hi = blend_images(up_anime, up_photo, 0.50)
    hi2 = run_esrgan(hi, model="realesr-animevideov3", scale=2, tta=False)
    hi_4k = hi2.resize((1674, 2160), Image.Resampling.LANCZOS)
    hi_4k = hi_4k.filter(ImageFilter.UnsharpMask(radius=1.3, percent=55, threshold=2))
    hi_4k.convert("RGBA").save(os.path.join(TEX_OUT, "jplogo_ice.png"), optimize=True)
    print("        -> saved jplogo_ice.png", hi_4k.size)

    # 9. COMAN/COMBG.LBM (Comanche sky gradient)
    print("  [9/9] coman_sky.png & all 21 credit thumbnails...")
    im = decode_lbm(os.path.join(REPO, "COMAN/COMBG.LBM"))
    im_hi = im.resize((2560, 864), Image.Resampling.LANCZOS).filter(ImageFilter.GaussianBlur(radius=3.0))
    im_hi.convert("RGBA").save(os.path.join(TEX_OUT, "coman_sky.png"), optimize=True)

    # All 21 Credits thumbnails enhanced with Real-ESRGAN x4plus-anime!
    cred_src_dir = os.path.join(REPO, "CREDITS/PICS")
    cnt = 0
    for fn in sorted(os.listdir(cred_src_dir)):
        if fn.upper().endswith(".LBM"):
            cim = decode_lbm(os.path.join(cred_src_dir, fn))
            cpre = fast_bilateral_denoise(cim, sigma_color=12.0, radius=1)
            cup = run_esrgan(cpre, model="realesrgan-x4plus-anime", scale=4, tta=False)
            out_fn = os.path.splitext(fn)[0].lower() + ".png"
            cup.convert("RGBA").save(os.path.join(CRED_OUT, out_fn), optimize=True)
            cnt += 1
    print(f"        -> enhanced all {cnt} credit thumbnails with Real-ESRGAN x4!")


def restitch_ost():
    print("\n=== Re-stitching SecondReality_OST.wav with exact Act 1 = 109.00s ===")
    SR = 48000
    def load_wav_f32(path):
        with wave.open(path, "rb") as wf:
            raw = wf.readframes(wf.getnframes())
            return np.frombuffer(raw, dtype=np.int16).astype(np.float32).reshape(-1, wf.getnchannels()) / 32768.0

    def trim_fade(arr, dur_sec, fade_out_sec, fade_in_sec=0.0):
        n = min(len(arr), int(round(dur_sec * SR)))
        out = arr[:n].copy()
        if fade_in_sec > 0:
            fi = min(n, int(round(fade_in_sec * SR)))
            out[:fi] *= np.linspace(0.0, 1.0, fi, dtype=np.float32)[:, None]
        if fade_out_sec > 0:
            fo = min(n, int(round(fade_out_sec * SR)))
            out[n-fo:] *= np.linspace(1.0, 0.0, fo, dtype=np.float32)[:, None]
        return out

    intro = load_wav_f32(os.path.join(AUDIO_SRC, "Music0_Intro.wav"))
    main_trk = load_wav_f32(os.path.join(AUDIO_SRC, "Music1_Main.wav"))
    end_trk = load_wav_f32(os.path.join(AUDIO_SRC, "Music0_End.wav"))

    # Act 1 = 109.00s (Music0 finishes decaying at 108.5s right after BegLogo white-fade reveal!),
    # Act 2 = 382.00s (109.0..491.0s; M1 starts over BegLogo, chessboard slams bottom at M1 7.615s = 116.615s!),
    # Act 3 = 252.00s (491.0..743.0s) -> Total 743.00s!
    seg1 = trim_fade(intro,    109.0, 0.8, 0.02)
    seg2 = trim_fade(main_trk, 382.0, 2.0, 0.02)
    seg3 = trim_fade(end_trk,  252.0, 3.5, 0.02)

    master = np.concatenate([seg1, seg2, seg3], axis=0)
    peak = float(np.max(np.abs(master)))
    if peak > 0:
        master = master * (0.90 / peak)
    pcm16 = np.clip(master * 32767.0, -32768, 32767).astype(np.int16)

    ost_path = os.path.join(AUDIO_OUT, "SecondReality_OST.wav")
    with wave.open(ost_path, "wb") as wf:
        wf.setnchannels(2)
        wf.setsampwidth(2)
        wf.setframerate(SR)
        wf.writeframes(pcm16.tobytes())
    print(f"  Saved {ost_path}: {len(pcm16)/SR:.2f}s (Act1=0..109.0s, Act2=109.0..491.0s, Act3=491.0..743.0s)")


if __name__ == "__main__":
    enhance_hero_artworks()
    restitch_ost()
    print("\nALL 4K NEURAL SUPER-RESOLUTION BITMAPS & EXACT OST COMPLETE!")
