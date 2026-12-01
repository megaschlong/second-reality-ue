#!/usr/bin/env python3
"""Extract all original Second Reality .LBM artwork and inspect VISU 3D scenes."""
import os
import struct
import glob
import numpy as np
from PIL import Image, ImageFilter

REPO = "/home/saxon/ChatGPT/Misc/second-reality-ue/reference/SecondReality"
OUT_IMG = "/home/saxon/ChatGPT/Misc/second-reality-ue/extracted/images"
os.makedirs(OUT_IMG, exist_ok=True)


def decode_lbm(path):
    """Decode Deluxe Paint IFF ILBM or PBM (.LBM / .BBM) to PIL RGB Image."""
    data = open(path, "rb").read()
    if data[:4] != b"FORM":
        raise ValueError(f"Not FORM: {path}")
    form_type = data[8:12]
    if form_type not in (b"ILBM", b"PBM "):
        raise ValueError(f"Unknown form {form_type}: {path}")

    pos = 12
    bmhd = None
    cmap = None
    body = None
    while pos + 8 <= len(data):
        cid = data[pos:pos+4]
        clen = struct.unpack_from(">I", data, pos+4)[0]
        cdata = data[pos+8:pos+8+clen]
        pos += 8 + clen + (clen & 1)
        if cid == b"BMHD":
            w, h, x, y, nplanes, masking, comp, pad, trans, xa, ya, pw, ph = struct.unpack_from(">HHhhBBBBHBBhh", cdata, 0)
            bmhd = (w, h, nplanes, masking, comp)
        elif cid == b"CMAP":
            cmap = np.frombuffer(cdata, dtype=np.uint8).reshape(-1, 3)
        elif cid == b"BODY":
            body = cdata

    if bmhd is None or body is None:
        raise ValueError(f"Missing BMHD/BODY in {path}")
    w, h, nplanes, masking, comp = bmhd

    # Decompress ByteRun1 if comp == 1
    if comp == 1:
        raw = bytearray()
        i = 0
        blen = len(body)
        while i < blen:
            n = body[i]
            i += 1
            if n < 128:
                cnt = n + 1
                raw.extend(body[i:i+cnt])
                i += cnt
            elif n > 128:
                cnt = 257 - n
                if i < blen:
                    raw.extend(bytes([body[i]]) * cnt)
                    i += 1
            # n == 128 is NOP
        pixels_raw = bytes(raw)
    else:
        pixels_raw = body

    if form_type == b"PBM ":
        row_bytes = (w + 1) & ~1
        arr = np.frombuffer(pixels_raw[:row_bytes * h], dtype=np.uint8).reshape(h, row_bytes)[:, :w]
    else:
        # ILBM planar
        plane_bytes = ((w + 15) // 16) * 2
        total_planes = nplanes + (1 if masking == 1 else 0)
        row_stride = plane_bytes * total_planes
        arr = np.zeros((h, w), dtype=np.uint8)
        for y in range(h):
            row_off = y * row_stride
            for p in range(nplanes):
                poff = row_off + p * plane_bytes
                pbytes = np.frombuffer(pixels_raw[poff:poff+plane_bytes], dtype=np.uint8)
                bits = np.unpackbits(pbytes)[:w]
                arr[y] |= (bits << p)

    if cmap is None:
        cmap = np.stack([np.arange(256, dtype=np.uint8)] * 3, axis=-1)
    elif len(cmap) < 256:
        pad_c = np.zeros((256, 3), dtype=np.uint8)
        pad_c[:len(cmap)] = cmap
        cmap = pad_c

    rgb = cmap[arr]
    return Image.fromarray(rgb, mode="RGB")


TARGETS = {
    "alku_horizon": "ALKU/HOI.LBM",
    "alku_horizon2": "ALKU/HOIKKA.LBM",
    "beg_title": "BEG/SRTITLE.LBM",
    "glenz_fc": "GLENZ/FC.LBM",
    "forest_hills": "FOREST/HILLBACK.LBM",
    "forest_final": "FOREST/FINAL.LBM",
    "lens_pic": "LENS/LENSPIC.LBM",
    "lens_orig": "LENS/LENS.LBM",
    "lens_monster": "LENS/MONSTER.LBM",
    "water_sword": "WATER/SWORD.LBM",
    "water_bg": "WATER/TAUSTA.LBM",
    "water_final": "WATER/FINAL.LBM",
    "coman_bg": "COMAN/COMBG.LBM",
    "jplogo_pic": "JPLOGO/PIC.LBM",
    "jplogo_ice": "JPLOGO/ICEKNGDM.LBM",
    "end_pic": "END/PIC.LBM",
    "end_future8": "END/FUTURE_8.LBM",
    "endpic_pic": "ENDPIC/PIC.LBM",
    "u2a_bg": "VISU/C/U2ABG.LBM",
}

for name, rel in TARGETS.items():
    p = os.path.join(REPO, rel)
    if not os.path.exists(p):
        print(f"MISSING: {rel}")
        continue
    try:
        im = decode_lbm(p)
        outp = os.path.join(OUT_IMG, f"{name}.png")
        im.save(outp)
        print(f"OK  {name:18s} <- {rel:24s}  size={im.size}")
    except Exception as e:
        print(f"ERR {name:18s} <- {rel:24s}: {e}")

# Also decode all credit portraits
cred_dir = os.path.join(OUT_IMG, "credits")
os.makedirs(cred_dir, exist_ok=True)
for fn in sorted(os.listdir(os.path.join(REPO, "CREDITS/PICS"))):
    if fn.upper().endswith(".LBM"):
        p = os.path.join(REPO, "CREDITS/PICS", fn)
        try:
            im = decode_lbm(p)
            outp = os.path.join(cred_dir, os.path.splitext(fn)[0].lower() + ".png")
            im.save(outp)
        except Exception as e:
            print(f"ERR cred {fn}: {e}")
print("Decoded credit pics:", len(os.listdir(cred_dir)))
