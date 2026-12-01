#!/usr/bin/env bash
set -euo pipefail

for arg in "$@"; do
  case "$arg" in
    *flash*|*erase*|*monitor*)
      echo "Refusing '$arg': this script only compiles firmware and never flashes the device." >&2
      exit 1
      ;;
  esac
done

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
IDF_DIR="${IDF_PATH:-$HOME/esp/esp-idf}"

if [ ! -f "$IDF_DIR/export.sh" ]; then
  echo "ESP-IDF export.sh not found at $IDF_DIR/export.sh" >&2
  exit 1
fi

echo "==> 1/3 Running host unit tests..."
make -C "$ROOT" test

echo "==> 2/3 Sourcing ESP-IDF from $IDF_DIR..."
# shellcheck disable=SC1090
source "$IDF_DIR/export.sh" >/dev/null

echo "==> 3/3 Building ESP32-C3 firmware..."
cd "$ROOT/firmware"
if [ ! -f "$ROOT/firmware/sdkconfig" ]; then
  idf.py set-target esp32c3 >/dev/null
fi
idf.py build

BIN="$ROOT/firmware/build/meiwei_shijian.bin"
SIZE=$(stat -f%z "$BIN" 2>/dev/null || stat -c%s "$BIN")
MAX=$((0x300000))
REMAIN=$((MAX - SIZE))
SHA=$(shasum -a 256 "$BIN" | awk '{print $1}')

mkdir -p "$ROOT/dist"
cp "$BIN" "$ROOT/dist/meiwei-shijian-app.bin"
cat > "$ROOT/dist/flash-info.txt" <<EOF
File:    dist/meiwei-shijian-app.bin
Offset:  0x10000 (factory partition, size 0x300000 / 3145728 bytes)
Bytes:   $SIZE
Free:    $REMAIN bytes remaining in factory partition
SHA-256: $SHA
EOF

echo ""
echo "Build complete!"
cat "$ROOT/dist/flash-info.txt"
