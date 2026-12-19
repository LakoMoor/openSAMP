#!/bin/bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")" && pwd)"
export PATH="/opt/homebrew/bin:$PATH"

PORT="${PORT:-8080}"
echo "Starting GTA: San Andreas Browser Streaming Server on http://localhost:${PORT}"
echo "Assets: ${ROOT}/GTA_SA_1.0"
echo "WASM:   ${ROOT}/sa_modern/build/web"
exec node "${ROOT}/web/server.mjs"
