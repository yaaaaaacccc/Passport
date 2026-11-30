#!/usr/bin/env bash
# 只交叉编译。任何 flash / erase 参数都直接拒绝。
set -euo pipefail

for arg in "$@"; do
    case "$arg" in
        *flash*|*erase*|*monitor*)
            echo "拒绝：$arg。本工程不烧录、不擦除、不打开串口监视。" >&2
            exit 2
            ;;
    esac
done

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
IDF="${IDF_PATH:-$HOME/esp/esp-idf-v5.5.3}"
if [[ ! -f "$IDF/export.sh" ]]; then
    echo "找不到 ESP-IDF 5.5.3：$IDF" >&2
    exit 1
fi

# export.sh 需要被 source，且会引用未定义变量。
set +u
# shellcheck disable=SC1091
source "$IDF/export.sh"
set -u

cd "$ROOT/firmware"
idf.py set-target esp32c3
idf.py build
idf.py size
echo "构建完成。产物在 firmware/build/，不要烧录。"
