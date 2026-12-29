#!/usr/bin/env bash
set -euo pipefail

echo "============================================================"
echo "  ATK-DNESP32S3 Audio DSP Studio - One-Click Build & Flash"
echo "============================================================"

if ! command -v idf.py >/dev/null 2>&1; then
  if [ -n "${IDF_PATH:-}" ] && [ -f "${IDF_PATH}/export.sh" ]; then
    # shellcheck disable=SC1091
    source "${IDF_PATH}/export.sh"
  elif [ -f "$HOME/esp/esp-idf/export.sh" ]; then
    # shellcheck disable=SC1091
    source "$HOME/esp/esp-idf/export.sh"
  else
    echo "[ERROR] 未检测到 idf.py，请先执行: source <esp-idf路径>/export.sh"
    exit 1
  fi
fi

echo "[1/3] 设置芯片目标为 esp32s3 ..."
idf.py set-target esp32s3

echo "[2/3] 编译固件 ..."
idf.py build

echo "[3/3] 烧录并启动串口监视器 (按 Ctrl+] 退出) ..."
if [ $# -ge 1 ]; then
  idf.py -p "$1" flash monitor
else
  idf.py flash monitor
fi
