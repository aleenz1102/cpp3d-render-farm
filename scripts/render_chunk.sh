#!/usr/bin/env bash
# Compile the lamp renderer and render one chunk of consecutive frames.
# Usage: render_chunk.sh <start_frame> <count> <width> <chunk_id>
set -euo pipefail

START=${1:?start frame}
COUNT=${2:?frame count}
WIDTH=${3:?width}
CHUNK=${4:-0}

mkdir -p frames work
now_ms() { echo $(( $(date +%s%N) / 1000000 )); }

t0=$(now_ms)
g++ -std=c++20 -O3 -pthread src/main.cpp -o work/lamp
compile_ms=$(( $(now_ms) - t0 ))

render_ms=0
for ((i = 0; i < COUNT; i++)); do
  f=$((START + i))
  t0=$(now_ms)
  ./work/lamp "$f" "$WIDTH" > work/frame.ppm
  render_ms=$(( render_ms + $(now_ms) - t0 ))
  name=$(printf 'f%03d.png' "$f")
  ffmpeg -hide_banner -loglevel error -y -i work/frame.ppm "frames/$name"
done

per_frame_ms=$(( COUNT > 0 ? render_ms / COUNT : 0 ))
{
  echo "chunk=$CHUNK start=$START count=$COUNT width=$WIDTH"
  echo "compile_ms=$compile_ms render_ms=$render_ms per_frame_ms=$per_frame_ms"
  echo "cpus=$(nproc) machine=$(uname -m)"
} | tee "timing-${CHUNK}.txt"
echo "BENCH chunk=$CHUNK compile_ms=$compile_ms render_ms=$render_ms per_frame_ms=$per_frame_ms"
ls -lh frames/
