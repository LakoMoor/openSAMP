#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")" && pwd)"
APP="$ROOT/sa_modern/build/macos/gtasa-pc.app/Contents/MacOS/gtasa-pc"
DATA="$ROOT/GTA_SA_Compact"
exec env GTASA_PORT_WINDOWED="${GTASA_PORT_WINDOWED:-1}" "$APP" --data "$DATA" "$@"
