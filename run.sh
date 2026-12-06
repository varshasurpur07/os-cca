#!/usr/bin/env bash
set -euo pipefail

TARGET_DIR="${1:-.}"
PORT="${PORT:-8080}"
JSON_OUT="scan_data.json"

echo "Building disk_analyzer..."
make

echo "Scanning '$TARGET_DIR' and exporting to $JSON_OUT..."
./disk_analyzer --cli -e "$JSON_OUT" "$TARGET_DIR"

URL="http://localhost:${PORT}/web/dashboard.html"
echo "Serving dashboard at $URL (Press Ctrl+C to stop)"

python3 -m http.server "$PORT" >/dev/null 2>&1 &
SERVER_PID=$!

cleanup() {
    kill "$SERVER_PID" 2>/dev/null || true
}
trap cleanup EXIT INT TERM

sleep 1
if command -v xdg-open >/dev/null 2>&1; then
    xdg-open "$URL" >/dev/null 2>&1 || true
fi

wait "$SERVER_PID"
