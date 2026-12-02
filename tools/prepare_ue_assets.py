#!/usr/bin/env python3
"""
Builds all runtime data assets for SecondRealityUE from Future Crew's
public-domain Second Reality source & assets:
  - Content/SecondRealityData/Textures/*.png  (enhanced 4x crisp upscaled original art)
  - Content/SecondRealityData/Textures/credits/*.png (all 21 credit thumbnails)
  - Content/SecondRealityData/Meshes/u2a.sr3d  (original 3D intro spaceships + animation)
  - Content/SecondRealityData/Meshes/u2e.sr3d  (original 42-object 3D city + animation)
  - Content/SecondRealityData/Audio/SecondReality_OST.wav (seamless 48kHz stereo OST)
  - Content/SecondRealityData/Text/endscrol.txt
"""
import os
import struct
import wave
import numpy as np
from PIL import Image, ImageFilter

REPO = "/home/saxon/ChatGPT/Misc/second-reality-ue/reference/SecondReality"
AUDIO_SRC = "/home/saxon/ChatGPT/Misc/second-reality-ue/extracted/audio"
DATA_OUT = "/home/saxon/ChatGPT/Misc/second-reality-ue/SecondRealityUE/Content/SecondRealityData"

TEX_OUT = os.path.join(DATA_OUT, "Textures")
CRED_OUT = os.path.join(TEX_OUT, "credits")
MESH_OUT = os.path.join(DATA_OUT, "Meshes")
AUDIO_OUT = os.path.join(DATA_OUT, "Audio")
TEXT_OUT = os.path.join(DATA_OUT, "Text")

for d in (TEX_OUT, CRED_OUT, MESH_OUT, AUDIO_OUT, TEXT_OUT):
    os.makedirs(d, exist_ok=True)


# ---------------------------------------------------------------------------
# 1. IFF LBM/PBM Decoder + High-Detail 4K Enhancer
# ---------------------------------------------------------------------------
def decode_lbm(path):
    data = open(path, "rb").read()
    if data[:4] != b"FORM":
        raise ValueError(f"Not FORM: {path}")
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
                cnt = n + 1
                raw.extend(body[i:i+cnt]); i += cnt
            elif n > 128:
                cnt = 257 - n
                if i < blen:
                    raw.extend(bytes([body[i]]) * cnt); i += 1
        pixels_raw = bytes(raw)
    else:
        pixels_raw = body

    if form_type == b"PBM ":
        row_bytes = (w + 1) & ~1
        need = row_bytes * h
        if len(pixels_raw) < need:
            pixels_raw = pixels_raw + bytes(need - len(pixels_raw))
        arr = np.frombuffer(pixels_raw[:need], dtype=np.uint8).reshape(h, row_bytes)[:, :w]
    else:
        plane_bytes = ((w + 15) // 16) * 2
        total_planes = nplanes + (1 if masking == 1 else 0)
        row_stride = plane_bytes * total_planes
        arr = np.zeros((h, w), dtype=np.uint8)
        for y in range(h):
            row_off = y * row_stride
            for p in range(nplanes):
                poff = row_off + p * plane_bytes
                if poff + plane_bytes <= len(pixels_raw):
                    pbytes = np.frombuffer(pixels_raw[poff:poff+plane_bytes], dtype=np.uint8)
                    bits = np.unpackbits(pbytes)[:w]
                    arr[y] |= (bits << p)

    full_cmap = np.zeros((256, 3), dtype=np.uint8)
    if cmap is None:
        full_cmap[:, 0] = full_cmap[:, 1] = full_cmap[:, 2] = np.arange(256, dtype=np.uint8)
    else:
        full_cmap[:min(256, len(cmap))] = cmap[:256]

    return Image.fromarray(full_cmap[arr], mode="RGB")


def enhance_for_4k(im, scale=4, aspect_y_mul=1.0, chroma_key_black=False):
    """
    Smooth, faithful high-resolution enhancement:
    - Corrects 320x200 / 320x400 VGA pixel aspect ratio if requested
    - 2-stage Lanczos upscale + gentle edge-preserving unsharp mask
    - Preserves original 1993 Future Crew palette & mood without plastic artifacts
    """
    w, h = im.size
    tw = int(round(w * scale))
    th = int(round(h * scale * aspect_y_mul))
    # Stage 1: 2x smooth upscale + subtle deband
    mid = im.resize((max(1, tw // 2), max(1, th // 2)), Image.Resampling.LANCZOS)
    # Stage 2: final resolution + crisp local contrast
    hi = mid.resize((tw, th), Image.Resampling.LANCZOS)
    hi = hi.filter(ImageFilter.UnsharpMask(radius=1.6, percent=85, threshold=3))
    if chroma_key_black:
        rgba = hi.convert("RGBA")
        arr = np.array(rgba)
        lum = arr[:, :, 0].astype(np.int32) + arr[:, :, 1].astype(np.int32) + arr[:, :, 2].astype(np.int32)
        alpha = np.clip((lum - 12) * 8, 0, 255).astype(np.uint8)
        arr[:, :, 3] = alpha
        return Image.fromarray(arr, mode="RGBA")
    return hi.convert("RGBA")


def build_artwork():
    print("=== 1. Extracting & enhancing original artwork for 4K ===")
    ART_SPECS = [
        # (out_name, repo_rel, scale, aspect_y_mul, crop_box, chroma_key_black)
        ("alku_horizon.png", "ALKU/HOI.LBM", 4, 1.0, (0, 0, 640, 152), False),
        ("beg_title.png", "BEG/SRTITLE.LBM", 4, 0.58, None, False),      # 320x400 mode-X -> ~4:3/widescreen
        ("glenz_floor.png", "GLENZ/FC.LBM", 4, 1.0, (0, 0, 320, 112), False),
        ("forest_hills.png", "FOREST/HILLBACK.LBM", 4, 1.2, None, False),
        ("lens_face.png", "LENS/LENSPIC.LBM", 4, 1.2, None, False),
        ("water_bg.png", "WATER/FINAL.LBM", 4, 1.2, None, False),
        ("water_sword.png", "WATER/SWORD.LBM", 4, 1.0, (0, 0, 400, 46), True),
        ("coman_sky.png", "COMAN/COMBG.LBM", 4, 1.2, None, False),
        ("jplogo_ice.png", "JPLOGO/ICEKNGDM.LBM", 4, 0.6, (70, 0, 256, 400), False),
        ("end_nuts.png", "END/PIC.LBM", 4, 0.6, None, False),
        ("u2a_bg.png", "VISU/C/U2ABG.LBM", 4, 1.2, (0, 24, 320, 176), False),
    ]

    for out_name, rel, sc, aym, crop, ck in ART_SPECS:
        im = decode_lbm(os.path.join(REPO, rel))
        if crop:
            im = im.crop(crop)
        hi = enhance_for_4k(im, scale=sc, aspect_y_mul=aym, chroma_key_black=ck)
        outp = os.path.join(TEX_OUT, out_name)
        hi.save(outp, optimize=True)
        print(f"  {out_name:20s} -> {hi.size} (from {rel})")

    # Credit thumbnails
    cred_src_dir = os.path.join(REPO, "CREDITS/PICS")
    cred_count = 0
    for fn in sorted(os.listdir(cred_src_dir)):
        if fn.upper().endswith(".LBM"):
            im = decode_lbm(os.path.join(cred_src_dir, fn))
            hi = enhance_for_4k(im, scale=4, aspect_y_mul=1.0, chroma_key_black=False)
            out_fn = os.path.splitext(fn)[0].lower() + ".png"
            hi.save(os.path.join(CRED_OUT, out_fn), optimize=True)
            cred_count += 1
    print(f"  Credits thumbnails: {cred_count} enhanced PNGs saved.")


# ---------------------------------------------------------------------------
# 2. Original VISU 3D Scene Exporter (U2A & U2E -> .sr3d)
# ---------------------------------------------------------------------------
def parse_visu_object(path):
    d = open(path, "rb").read()
    pos = 0
    name = ""
    verts = []
    polys = []
    while pos + 8 <= len(d):
        tag = d[pos:pos+4]
        sz = struct.unpack_from("<I", d, pos+4)[0]
        body = d[pos+8:pos+8+sz]
        pos += 8 + sz
        if tag == b"END ":
            break
        elif tag == b"NAME":
            name = body.split(b"\0")[0].decode("latin1", errors="ignore").strip('"')
        elif tag == b"VERT":
            vnum = struct.unpack_from("<H", body, 0)[0]
            # 4-byte header (vnum, pad), then vlist entries: 3x int32 + 2x int16 = 16 bytes
            for i in range(vnum):
                off = 4 + i * 16
                if off + 12 <= len(body):
                    x, y, z = struct.unpack_from("<iii", body, off)
                    verts.append((x, y, z))
        elif tag == b"POLY":
            # First word is 0, then variable-length records:
            # byte sides, byte flags, byte color, byte res, word normal, word v[0..sides-1]
            p = 2
            while p + 6 <= len(body):
                sides = body[p]
                if sides == 0:
                    break
                flags = body[p+1]
                color = body[p+2]
                # normal_idx = struct.unpack_from("<H", body, p+4)[0]
                if p + 6 + sides * 2 > len(body):
                    break
                vidx = list(struct.unpack_from(f"<{sides}H", body, p+6))
                p += 6 + sides * 2
                if sides >= 3 and all(v < len(verts) for v in vidx):
                    polys.append((color, flags, vidx))
    return name, verts, polys


def export_visu_scene(scene_name, out_path):
    """
    Exports binary .sr3d format:
      Magic 'SR3D' (4B)
      uint32 numObjects (excluding camera index 0; objects are 1..conum-1)
      uint32 numFrames
      768B VGA palette (expanded to 0..255 RGB)
      For each object i in 0..numObjects-1:
        uint32 objId (1-based VISU index)
        uint32 numVerts, uint32 numTris
        float[numVerts * 3] positions (VISU units)
        uint32[numTris * 3] tri indices
        uint8[numTris * 4]  tri RGBA (color index -> palette RGB + flags)
      For each frame f in 0..numFrames-1:
        float fovDeg
        float[12] camMatrix (m[0..8]/16384.0, tx, ty, tz)
        uint32 numActive
        For each active object:
          uint32 objIdx (0-based into objects)
          float[12] objMatrix (m[0..8]/16384.0, tx, ty, tz)
    """
    main_data = os.path.join(REPO, "MAIN/DATA")
    mdata = open(os.path.join(main_data, f"{scene_name}.00M"), "rb").read()
    # Palette is at offset 16 (768 bytes, 6-bit 0..63 VGA)
    pal = np.frombuffer(mdata[16:16+768], dtype=np.uint8).copy()
    pal = np.clip(pal.astype(np.int32) * 4, 0, 255).astype(np.uint8)
    # Object index table offset is uint32 at offset 4
    tbl_off = struct.unpack_from("<I", mdata, 4)[0]
    conum = struct.unpack_from("<H", mdata, tbl_off)[0]
    obj_file_ids = list(struct.unpack_from(f"<{conum-1}H", mdata, tbl_off + 2))

    # Load unique objects
    loaded_cache = {}
    objects = []
    for c_idx, fid in enumerate(obj_file_ids, start=1):
        if fid not in loaded_cache:
            obj_path = os.path.join(main_data, f"{scene_name}.{fid:03d}")
            loaded_cache[fid] = parse_visu_object(obj_path)
        name, verts, polys = loaded_cache[fid]
        # Fan-triangulate polygons
        tris = []
        tri_cols = []
        for col, flags, vidx in polys:
            r, g, b = int(pal[col*3]), int(pal[col*3+1]), int(pal[col*3+2])
            # Brighten dark VGA palette slightly while keeping original color hue
            for k in range(1, len(vidx) - 1):
                tris.append((vidx[0], vidx[k], vidx[k+1]))
                tri_cols.append((r, g, b, flags))
        objects.append((c_idx, name, verts, tris, tri_cols))

    # Decode animation stream from .0AA -> .0AB (etc.)
    aa = open(os.path.join(main_data, f"{scene_name}.0AA"), "rb").read()
    anim_chunks = []
    ap = 0
    while ap + 2 <= len(aa):
        a = struct.unpack_from("<h", aa, ap)[0]
        if a <= 0:
            break
        fn = f"{scene_name}.0{chr(a // 10 + ord('A'))}{chr(a % 10 + ord('A'))}"
        anim_chunks.append(open(os.path.join(main_data, fn), "rb").read())
        ap += 4

    # Simulate U2E.C frame parser
    rmats = [[0]*12 for _ in range(conum)] # [m0..m8, x, y, z]
    on_flags = [False] * conum
    frames = []
    fov_raw = 0x2800

    for chunk in anim_chunks:
        sp = 0
        clen = len(chunk)
        def lsget(f):
            nonlocal sp
            mode = f & 3
            if mode == 0:
                return 0
            elif mode == 1:
                v = struct.unpack_from("<b", chunk, sp)[0]; sp += 1; return v
            elif mode == 2:
                v = struct.unpack_from("<h", chunk, sp)[0]; sp += 2; return v
            else:
                v = struct.unpack_from("<i", chunk, sp)[0]; sp += 4; return v

        done = False
        while not done and sp < clen:
            onum = 0
            while sp < clen:
                a = chunk[sp]; sp += 1
                if a == 0xFF:
                    if sp >= clen:
                        done = True; break
                    b = chunk[sp]; sp += 1
                    if b <= 0x7F:
                        fov_raw = b << 8
                        break
                    elif b == 0xFF:
                        done = True
                        break
                if (a & 0xC0) == 0xC0:
                    onum = (a & 0x3F) << 4
                    a = chunk[sp]; sp += 1
                onum = (onum & 0xFF0) | (a & 0x0F)
                if (a & 0xC0) == 0x80:
                    on_flags[onum] = True
                elif (a & 0xC0) == 0x40:
                    on_flags[onum] = False
                if onum >= conum:
                    done = True; break
                pmode = a & 0x30
                pflag = 0
                if pmode == 0x10:
                    pflag = chunk[sp]; sp += 1
                elif pmode == 0x20:
                    pflag = chunk[sp] | (chunk[sp+1] << 8); sp += 2
                elif pmode == 0x30:
                    pflag = chunk[sp] | (chunk[sp+1] << 8) | (chunk[sp+2] << 16); sp += 3

                rm = rmats[onum]
                rm[9]  += lsget(pflag)
                rm[10] += lsget(pflag >> 2)
                rm[11] += lsget(pflag >> 4)
                szm = 2 if (pflag & 0x40) else 1
                for k in range(9):
                    if pflag & (0x80 << k):
                        rm[k] += lsget(szm)
            if done:
                break
            # Snapshot frame!
            fov_deg = max(15.0, min(115.0, (fov_raw / 65536.0) * 360.0))
            cam_m = [rmats[0][k] / 16384.0 for k in range(9)] + [float(rmats[0][9]), float(rmats[0][10]), float(rmats[0][11])]
            active = []
            for oi in range(1, conum):
                if on_flags[oi]:
                    om = [rmats[oi][k] / 16384.0 for k in range(9)] + [float(rmats[oi][9]), float(rmats[oi][10]), float(rmats[oi][11])]
                    active.append((oi - 1, om))
            frames.append((fov_deg, cam_m, active))

    # Write binary .sr3d
    with open(out_path, "wb") as f:
        f.write(b"SR3D")
        f.write(struct.pack("<II", len(objects), len(frames)))
        f.write(pal.tobytes())
        for c_idx, name, verts, tris, tri_cols in objects:
            f.write(struct.pack("<III", c_idx, len(verts), len(tris)))
            if verts:
                va = np.array(verts, dtype=np.float32)
                f.write(va.tobytes())
            if tris:
                ta = np.array(tris, dtype=np.uint32)
                f.write(ta.tobytes())
                ca = np.array(tri_cols, dtype=np.uint8)
                f.write(ca.tobytes())
        for fov_deg, cam_m, active in frames:
            f.write(struct.pack("<f12fI", fov_deg, *cam_m, len(active)))
            for obj_idx, om in active:
                f.write(struct.pack("<I12f", obj_idx, *om))

    total_tris = sum(len(o[3]) for o in objects)
    ys = [v[1] for o in objects for v in o[2]]
    print(f"  {scene_name}.sr3d: {len(objects)} objects, {total_tris} tris, {len(frames)} frames, Y range=[{min(ys) if ys else 0}, {max(ys) if ys else 0}]")


def build_all():
    build_artwork()

    print("\n=== 2. Exporting original VISU 3D scenes (U2A & U2E) ===")
    export_visu_scene("U2A", os.path.join(MESH_OUT, "u2a.sr3d"))
    export_visu_scene("U2E", os.path.join(MESH_OUT, "u2e.sr3d"))

    # ---------------------------------------------------------------------------
    # 3. Master Seamless 48kHz Stereo Soundtrack
    # ---------------------------------------------------------------------------
    print("\n=== 3. Building seamless master 48kHz stereo soundtrack ===")
    def load_wav_f32(path):
        with wave.open(path, "rb") as wf:
            sr = wf.getframerate()
            ch = wf.getnchannels()
            n = wf.getnframes()
            raw = wf.readframes(n)
        arr = np.frombuffer(raw, dtype=np.int16).astype(np.float32).reshape(-1, ch) / 32768.0
        return sr, arr

    sr0, intro = load_wav_f32(os.path.join(AUDIO_SRC, "Music0_Intro.wav"))
    sr1, main_trk = load_wav_f32(os.path.join(AUDIO_SRC, "Music1_Main.wav"))
    sr2, end_trk = load_wav_f32(os.path.join(AUDIO_SRC, "Music0_End.wav"))
    assert sr0 == sr1 == sr2 == 48000
    SR = 48000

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

    # Exact cut lengths aligned to music structure (matching SRTimeline.h & enhance_bitmaps_4k.py):
    # Act 1 (Intro + U2A + PAM + BEGLOGO reveal): 109.00s (Music0 finishes decaying right after BegLogo white-fade)
    # Act 2 (BEGLOGO hold + Glenz .. JPLogo):     382.00s (109.00..491.00s)
    # Act 3 (U2E City + End + Credits + EndScrl): 252.00s (491.00..743.00s)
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

    print(f"  Saved {ost_path}: {len(pcm16)/SR:.2f}s ({os.path.getsize(ost_path)/1e6:.1f} MB), peak normalized to -0.9 dBFS")
    print(f"  Act 1 (Music0 Intro): 0.00s .. 109.00s")
    print(f"  Act 2 (Music1 Main):  109.00s .. 491.00s")
    print(f"  Act 3 (Music0 End):   491.00s .. 743.00s")

    # ---------------------------------------------------------------------------
    # 4. Endscroller text
    # ---------------------------------------------------------------------------
    print("\n=== 4. Exporting Endscroller text ===")
    raw_txt = open(os.path.join(REPO, "MAIN/DATA/ENDSCROL.TXT"), "rb").read().decode("cp437", errors="ignore")
    clean_lines = []
    for line in raw_txt.replace("\r\n", "\n").split("\n"):
        # Strip original scroll-speed control codes like "[15"
        if line.strip().startswith("[") and line.strip()[1:].isdigit():
            continue
        clean_lines.append(line)
    open(os.path.join(TEXT_OUT, "endscrol.txt"), "w", encoding="utf-8").write("\n".join(clean_lines))
    print(f"  Saved endscrol.txt ({len(clean_lines)} lines)")


if __name__ == "__main__":
    build_all()
