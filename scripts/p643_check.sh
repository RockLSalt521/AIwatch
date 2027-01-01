#!/usr/bin/env bash
# 独立构建并检查统计、健康、运动及既有离屏回归。
set -euo pipefail
exec bash "$(dirname -- "${BASH_SOURCE[0]}")/p61_check.sh" --p643
