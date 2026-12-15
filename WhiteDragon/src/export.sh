#!/usr/bin/env bash
set -euo pipefail
mkdir -p build out
g++ -std=c++17 -O3 -march=native -ffast-math src/render.cpp -o build/dance
# 27 s at 30 fps: frames 0-809. Frame 810 would be frame 0 again, so the film loops without a held frame.
# Optional music: MUSIC=path/to/clip.m4a bash src/export.sh (the 27 s clip starting at 0:52 of the song).
audio=()
if [ -n "${MUSIC:-}" ]; then
  case "${MUSIC,,}" in *.m4a|*.aac|*.mp4) codec=(-c:a copy);; *) codec=(-c:a aac -b:a 256k);; esac
  audio=(-i "$MUSIC" -map 0:v -map 1:a "${codec[@]}")   # both are exactly 27 s; -shortest would drop the last video frames
fi
build/dance 2244 2804 30 0 810 src/strength.txt | ffmpeg -hide_banner -loglevel error -y -f rawvideo -pix_fmt rgba -s 2244x2804 -framerate 30 -i - ${audio[@]+"${audio[@]}"} -vf "scale=1600:2000:flags=lanczos:out_color_matrix=bt709,format=yuv420p,setsar=1" -c:v libx264 -threads 3 -preset veryfast -crf 12 -color_primaries bt709 -color_trc bt709 -colorspace bt709 -movflags +faststart out/WhiteDragon.mp4
