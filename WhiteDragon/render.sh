#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p build out
if [ ! -d src/node_modules ]; then npm ci --prefix src --no-fund --no-audit; fi
node src/proof.js
node src/eyes.js
node src/join.js
node src/fill.js
bash src/export.sh
node src/player.js
