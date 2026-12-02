#!/usr/bin/env bash
set -euo pipefail

REPO="/home/saxon/ChatGPT/Misc/second-reality-ue"
BUILD_DIR="$REPO/Build/Linux"
OUT_DIR="$REPO/dist"
OUT_BIN="$OUT_DIR/sr-bin"
TMP_DIR="$(mktemp -d /tmp/sr-pack-XXXXXX)"
trap 'rm -rf "$TMP_DIR"' EXIT

if [[ ! -x "$BUILD_DIR/SecondRealityUE/Binaries/Linux/SecondRealityUE-Linux-Shipping" ]]; then
    echo "ERROR: Packaged Linux Shipping build not found at $BUILD_DIR" >&2
    exit 1
fi

mkdir -p "$OUT_DIR"

echo "[1/4] Compiling statically-linked x86_64 ELF stub..."
gcc -O2 -static -s -Wall -Wextra -o "$TMP_DIR/stub" "$REPO/tools/sr_stub.c"

echo "[2/4] Staging runtime files (excluding 1.2 GB of .debug/.sym symbols)..."
STAGE="$TMP_DIR/stage"
mkdir -p "$STAGE"
cp -a "$BUILD_DIR/Engine" "$STAGE/"
mkdir -p "$STAGE/SecondRealityUE/Binaries/Linux"
cp -a "$BUILD_DIR/SecondRealityUE/Binaries/Linux/SecondRealityUE-Linux-Shipping" "$STAGE/SecondRealityUE/Binaries/Linux/"
cp -a "$BUILD_DIR/SecondRealityUE/Content" "$STAGE/SecondRealityUE/"

cat > "$STAGE/.launch" << 'EOF'
#!/bin/sh
set -e
DIR="$(cd "$(dirname "$0")" && pwd)"
BIN="$DIR/SecondRealityUE/Binaries/Linux/SecondRealityUE-Linux-Shipping"
chmod +x "$BIN"
HAS_MODE=0
HAS_USERDIR=0
for arg in "$@"; do
    case "$arg" in
        -Windowed|-Fullscreen|-WindowedFullscreen|-RenderOffScreen) HAS_MODE=1 ;;
        -userdir=*|-UserDir=*) HAS_USERDIR=1 ;;
    esac
done
EXTRA=""
if [ "$HAS_MODE" = "0" ]; then
    EXTRA="$EXTRA -WindowedFullscreen"
fi
if [ "$HAS_USERDIR" = "0" ]; then
    EXTRA="$EXTRA -userdir=$DIR/.user"
fi
if [ "${SR_DEBUG:-0}" = "1" ]; then
    exec "$BIN" SecondRealityUE $EXTRA "$@"
else
    exec "$BIN" SecondRealityUE $EXTRA "$@" >"$DIR/.run.log" 2>&1
fi
EOF
chmod 755 "$STAGE/.launch"

echo "[3/4] Compressing runtime payload (.tar.gz)..."
if command -v pigz >/dev/null 2>&1; then
    tar -cf - -C "$STAGE" . | pigz -6 > "$TMP_DIR/payload.tar.gz"
else
    tar -czf "$TMP_DIR/payload.tar.gz" -C "$STAGE" .
fi

echo "[4/4] Assembling single ELF binary -> $OUT_BIN"
python3 - "$TMP_DIR/stub" "$TMP_DIR/payload.tar.gz" "$OUT_BIN" << 'PY'
import hashlib, os, struct, sys

stub_path, payload_path, out_path = sys.argv[1], sys.argv[2], sys.argv[3]
stub_size = os.path.getsize(stub_path)
payload_size = os.path.getsize(payload_path)

h = hashlib.sha256()
with open(payload_path, "rb") as pf:
    while True:
        b = pf.read(1 << 20)
        if not b:
            break
        h.update(b)
build_id = h.hexdigest()[:16].encode("ascii")

tmp_out = out_path + ".new"
with open(tmp_out, "wb") as out:
    with open(stub_path, "rb") as sf:
        out.write(sf.read())
    with open(payload_path, "rb") as pf:
        while True:
            b = pf.read(1 << 20)
            if not b:
                break
            out.write(b)
    footer = struct.pack("<16sQQ16s", b"SRBIN_PAYLOAD_V1", stub_size, payload_size, build_id)
    assert len(footer) == 48
    out.write(footer)

os.chmod(tmp_out, 0o755)
os.replace(tmp_out, out_path)
print(f"Built {out_path}: {os.path.getsize(out_path)/(1024*1024):.1f} MiB (stub={stub_size//1024} KiB, payload={payload_size/(1024*1024):.1f} MiB, id={build_id.decode()})")
PY
