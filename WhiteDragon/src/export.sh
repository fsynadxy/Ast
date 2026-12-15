#!/usr/bin/env bash
set -euo pipefail
mkdir -p build out
g++ -std=c++17 -O3 -march=native -ffast-math src/render.cpp -o build/dance
build/dance 2244 2804 30 0 180 src/strength.txt | ffmpeg -hide_banner -loglevel error -y -f rawvideo -pix_fmt rgba -s 2244x2804 -framerate 30 -i - -vf "scale=1600:2000:flags=lanczos:out_color_matrix=bt709,format=yuv420p,setsar=1" -c:v libx264 -threads 3 -preset veryfast -crf 12 -color_primaries bt709 -color_trc bt709 -colorspace bt709 -movflags +faststart -an out/WhiteDragon.mp4
ffmpeg -loglevel error -y -i out/WhiteDragon.mp4 -vf "fps=50/3,scale=432:540:flags=lanczos,split[s0][s1];[s0]palettegen=max_colors=136:reserve_transparent=0:stats_mode=full[p];[s1][p]paletteuse=dither=bayer:bayer_scale=4" -loop 0 out/WhiteDragon.gif
