#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p work out
node dance.js movie 1080 0 810 | ffmpeg -y -hide_banner -loglevel error -f rawvideo -pixel_format rgba -video_size 1080x1440 -framerate 30 -i - -i aria.m4a -map 0:v:0 -map 1:a:0 -vf 'scale=out_color_matrix=bt709,format=yuv420p,setsar=1' -c:v libx264 -threads 3 -preset veryfast -crf 15 -pix_fmt yuv420p -color_primaries bt709 -color_trc bt709 -colorspace bt709 -movflags faststart -c:a copy -t 27 out/AsterTide.mp4
ffmpeg -y -loglevel error -i out/AsterTide.mp4 -vf "scale=810:1080:flags=lanczos,setsar=1" -c:v libx264 -threads 3 -crf 18 -preset veryfast -profile:v main -level 3.1 -movflags faststart -c:a copy out/Mobile.mp4
