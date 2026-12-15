#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
ffmpeg -y -i out/WhiteDragon.mp4 -vf "scale=864:1080:flags=lanczos,setsar=1" -c:v libx264 -profile:v main -level:v 3.1 -crf 15 -preset fast -pix_fmt yuv420p -maxrate 8M -bufsize 12M -movflags +faststart -tag:v avc1 -an out/WhiteDragon-Mobile.mp4
