#!/bin/bash
# Build the app, merge a full image, and write dist/flash-info.txt.
ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
IDF=${IDF_PATH:-/home/ubuntu/esp/esp-idf}
# shellcheck disable=SC1091
set +u
. "$IDF/export.sh"
set -eu
cd "$ROOT"
# Run host-side checks first. Any failure stops before firmware generation.
python3 tools/check_ui_text.py
cc -std=c11 -Wall -Wextra -Werror -Imain tests/test_game_logic.c main/game_logic.c -o /tmp/test_game
/tmp/test_game
cc -std=c11 -Wall -Wextra -Werror -Imain tests/test_ride_logic.c main/ride_logic.c main/game_logic.c -o /tmp/test_ride
/tmp/test_ride

if [ ! -f sdkconfig ]; then
    idf.py set-target esp32c3
fi
idf.py build
idf.py merge-bin
python3 tools/export_flash.py
