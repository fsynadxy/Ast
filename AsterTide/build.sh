#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p work out
if [ ! -d node_modules ]; then npm ci --no-audit --no-fund; fi
# Rebuild the preview cache from the editable SVG, including after a local edit.
rm -f work/ready
node dance.js vector
node dance.js lite
node viewer.js
if [[ "${1:-}" != "--svg-only" ]]; then bash movie.sh; fi
