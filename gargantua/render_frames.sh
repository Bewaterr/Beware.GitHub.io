#!/usr/bin/env bash
# Render the 30s 4K sequence. Frames land in /tmp/gargantua/frames.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")" && pwd)"
BIN="${RENDER_BIN:-/tmp/gargantua/render_bh}"
OUT="${FRAME_DIR:-/tmp/gargantua/frames}"
W="${WIDTH:-3840}"
H="${HEIGHT:-2160}"
FPS=24
FRAMES=$((30 * FPS))
mkdir -p "$OUT" /tmp/gargantua
g++ -O3 -fopenmp -std=c++17 -o "$BIN" "$ROOT/render_bh.cpp"
for ((i=0; i<FRAMES; i++)); do
  ppm=$(printf "%s/f%04d.ppm" "$OUT" "$i")
  jpg=$(printf "%s/f%04d.jpg" "$OUT" "$i")
  if [[ -f "$jpg" ]]; then
    continue
  fi
  "$BIN" -w "$W" -h "$H" -f "$i" -o "$ppm"
  ffmpeg -y -loglevel error -i "$ppm" -q:v 2 "$jpg"
  rm -f "$ppm"
  echo "frame $i / $((FRAMES-1))"
done
echo "frames done"
