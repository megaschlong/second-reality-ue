#!/usr/bin/env python3
"""
Extract all prominent 1993 Second Reality bitmaps at their authentic native
pixel-art resolution (zero AI/Real-ESRGAN upscaling!) so the crisp 1993 hand-drawn
pixel artwork contrasts dramatically with the 4K Unreal Engine 5 effects.

Preserves high-res 4K environment/effect maps (water_bg.png, water_uv.png,
forest_uv.png, forest_text.png, coman_sky.png) untouched.
"""
import os
import struct
import numpy as np
from PIL import Image

REPO = "/home/saxon/ChatGPT/Misc/second-reality-ue/reference/SecondReality"
TEX_OUT = "/home/saxon/ChatGPT/Misc/second-reality-ue/SecondRealityUE/Content/SecondRealityData/Textures"
CRED_OUT = os.path.join(TEX_OUT, "credits")

os.makedirs(TEX_OUT, exist_ok=True)
os.makedirs(CRED_OUT, exist_ok=True)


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


def main():
    print("=== Extracting Authentic Native 1993 Pixel-Art Bitmaps ===")

    # 1. BEG/SRTITLE.LBM: "SECOND REALITY" title screen after explosion (native 320x400 Mode-X)
    im = decode_lbm(os.path.join(REPO, "BEG/SRTITLE.LBM"))
    im.convert("RGBA").save(os.path.join(TEX_OUT, "beg_title.png"), optimize=True)
    print(f"  beg_title.png      -> {im.size} (native BEG/SRTITLE.LBM)")

    # 2. JPLOGO/ICEKNGDM.LBM: Ice Kingdom Valkyrie & polar bear (exact symmetrical 2px white frame 70..255 -> 185x400 Mode-X)
    im = decode_lbm(os.path.join(REPO, "JPLOGO/ICEKNGDM.LBM")).crop((70, 0, 255, 400))
    im.convert("RGBA").save(os.path.join(TEX_OUT, "jplogo_ice.png"), optimize=True)
    print(f"  jplogo_ice.png     -> {im.size} (native JPLOGO/ICEKNGDM.LBM cropped cleanly to white frame)")

    # 3. LENS/LENSPIC.LBM: Marvel's demon face for Lens & Infinite Tiling Rotozoomer (native 320x200)
    im = decode_lbm(os.path.join(REPO, "LENS/LENSPIC.LBM"))
    im.convert("RGBA").save(os.path.join(TEX_OUT, "lens_face.png"), optimize=True)
    print(f"  lens_face.png      -> {im.size} (native LENS/LENSPIC.LBM)")

    # 4. END/PIC.LBM: Iconic Future Crew metallic hex nuts finale (native 320x400 Mode-X)
    im = decode_lbm(os.path.join(REPO, "END/PIC.LBM"))
    im.convert("RGBA").save(os.path.join(TEX_OUT, "end_nuts.png"), optimize=True)
    print(f"  end_nuts.png       -> {im.size} (native END/PIC.LBM)")

    # 5. ALKU/HOI.LBM: Marvel's panoramic moonlit mountain horizon for Alku, U2A & PAM (native 640x152)
    im = decode_lbm(os.path.join(REPO, "ALKU/HOI.LBM")).crop((0, 0, 640, 152))
    im.convert("RGBA").save(os.path.join(TEX_OUT, "alku_horizon.png"), optimize=True)
    im.crop((320, 0, 640, 152)).convert("RGBA").save(os.path.join(TEX_OUT, "u2a_bg.png"), optimize=True)
    print(f"  alku_horizon.png   -> {im.size} (native ALKU/HOI.LBM) & u2a_bg.png -> (320, 152)")

    # 6. All 21 Credits thumbnails (native 160x100 from CREDITS/PICS/*.LBM)
    cred_src_dir = os.path.join(REPO, "CREDITS/PICS")
    cnt = 0
    for fn in sorted(os.listdir(cred_src_dir)):
        if fn.upper().endswith(".LBM"):
            cim = decode_lbm(os.path.join(cred_src_dir, fn))
            out_fn = os.path.splitext(fn)[0].lower() + ".png"
            cim.convert("RGBA").save(os.path.join(CRED_OUT, out_fn), optimize=True)
            cnt += 1
    print(f"  credits/*.png      -> {cnt} native 160x100 thumbnails")


if __name__ == "__main__":
    main()
