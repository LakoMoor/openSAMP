#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
APP_BIN="$SCRIPT_DIR/sa_modern/build/macos/gtasa-pc.app/Contents/MacOS/gtasa-pc"
DATA_DIR="${GTASA_DATA:-$SCRIPT_DIR/GTA_SA_1.0}"

if [[ ! -x "$APP_BIN" ]]; then
  echo "Error: $APP_BIN not found. Build sa_modern first." >&2
  exit 1
fi

HOST="${1:-127.0.0.1}"
PORT="${2:-7777}"
NAME="${3:-MacPlayer}"
PASSWORD="${4:-}"

ARGS=(
  --data "$DATA_DIR"
  --samp-host "$HOST"
  --samp-port "$PORT"
  --samp-name "$NAME"
)

if [[ -n "$PASSWORD" ]]; then
  ARGS+=(--samp-password "$PASSWORD")
fi

exec "$APP_BIN" "${ARGS[@]}"
