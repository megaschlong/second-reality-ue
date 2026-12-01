#!/usr/bin/env bash
set -euo pipefail
DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
exec "$DIR/Build/Linux/SecondRealityUE.sh" -ResX=3840 -ResY=2160 -WindowedFullscreen "$@"
