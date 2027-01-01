#!/usr/bin/env bash
# 在独立目录构建，检查健康、运动及既有离屏回归。
set -euo pipefail
exec bash "$(dirname -- "${BASH_SOURCE[0]}")/p61_check.sh" --p642
