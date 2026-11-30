#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"
PORT="${1:-}"
BAUD="${BAUD:-460800}"

usage() {
    echo "Usage: $0 /dev/cu.usbmodem101" >&2
    echo "Optional: BAUD=460800 IDF_PATH=/path/to/esp-idf IDF_TOOLS_PATH=/path/to/tools $0 PORT" >&2
}

if [[ -z "$PORT" ]]; then
    echo "Error: specify the ESP32-C3 serial port explicitly." >&2
    usage
    exit 2
fi
if [[ ! -e "$PORT" ]]; then
    echo "Error: serial port does not exist: $PORT" >&2
    usage
    exit 2
fi

if [[ -z "${IDF_PATH:-}" ]]; then
    IDF_PATH="$ROOT/.work/tools/esp-idf-v5.5.3"
fi
if [[ ! -f "$IDF_PATH/export.sh" ]]; then
    echo "Error: ESP-IDF export.sh not found at $IDF_PATH" >&2
    echo "Set IDF_PATH to the project's ESP-IDF 5.5.3 installation." >&2
    exit 2
fi
export IDF_PATH
if [[ -z "${IDF_TOOLS_PATH:-}" && -d "$ROOT/.work/tools/esp-idf-tools" ]]; then
    export IDF_TOOLS_PATH="$ROOT/.work/tools/esp-idf-tools"
fi
# shellcheck disable=SC1091
source "$IDF_PATH/export.sh"

cd "$ROOT"
echo "== Run font and host-side logic tests, then build/export the firmware =="
bash "$ROOT/tools/build.sh"

APP="$ROOT/dist/ontime-commute-app.bin"
INFO="$ROOT/dist/flash-info.txt"
READBACK="$ROOT/.work/flash-readback-app.bin"
mkdir -p "$ROOT/.work"

APP_SIZE="$(python3 - "$APP" "$INFO" <<'PY'
import hashlib
import pathlib
import re
import sys

app = pathlib.Path(sys.argv[1])
info = pathlib.Path(sys.argv[2]).read_text(encoding="utf-8")
match = re.search(
    r"^ontime-commute-app\.bin\n[ \t]+offset:[ \t]*(0x[0-9a-fA-F]+)\n"
    r"[ \t]+size:[ \t]*(\d+)\n[ \t]+sha256:[ \t]*([0-9a-fA-F]{64})$",
    info,
    re.MULTILINE,
)
if not match:
    raise SystemExit("flash-info.txt is missing valid APP metadata")
offset, expected_size, expected_sha = match.groups()
size = app.stat().st_size
actual_sha = hashlib.sha256(app.read_bytes()).hexdigest()
if int(offset, 16) != 0x10000:
    raise SystemExit(f"refusing unexpected APP offset: {offset}")
if size != int(expected_size):
    raise SystemExit(f"APP size mismatch: file={size}, metadata={expected_size}")
if actual_sha.lower() != expected_sha.lower():
    raise SystemExit("APP SHA-256 does not match flash-info.txt")
if size > 0x300000:
    raise SystemExit(f"APP exceeds the 3 MiB factory partition: {size} bytes")
print(size)
print(f"APP SHA-256 verified: {actual_sha}", file=sys.stderr)
PY
)"

printf '\nAbout to write only the APP partition:\n'
printf '  chip:       ESP32-C3\n'
printf '  port:       %s\n' "$PORT"
printf '  offset:     0x10000\n'
printf '  image:      %s\n' "$APP"
printf '  size:       %s bytes\n' "$APP_SIZE"
printf '  read-back:  %s\n' "$READBACK"
printf 'No bootloader, partition table, NVS, Wi-Fi settings, or cardid partition will be written.\n'
read -r -p "Type FLASH to continue (anything else cancels): " CONFIRM
if [[ "$CONFIRM" != "FLASH" ]]; then
    echo "Cancelled; no flash write was performed."
    exit 0
fi

python -m esptool --chip esp32c3 -p "$PORT" -b "$BAUD" \
    --before default_reset --after hard_reset write_flash \
    --flash_mode dio --flash_size 8MB --flash_freq 80m \
    0x10000 "$APP"

python -m esptool --chip esp32c3 -p "$PORT" -b "$BAUD" \
    --before default_reset --after hard_reset read_flash \
    0x10000 "$APP_SIZE" "$READBACK"

python3 - "$APP" "$READBACK" <<'PY'
import hashlib
import pathlib
import sys

written = pathlib.Path(sys.argv[1]).read_bytes()
readback = pathlib.Path(sys.argv[2]).read_bytes()
expected = hashlib.sha256(written).hexdigest()
actual = hashlib.sha256(readback).hexdigest()
if len(written) != len(readback) or expected != actual:
    raise SystemExit(f"flash read-back mismatch: expected={expected}, got={actual}")
print(f"Flash read-back verified: {actual}")
PY

echo "Done. Only the application partition at 0x10000 was updated."
