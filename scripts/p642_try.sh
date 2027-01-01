#!/usr/bin/env bash
# 复用独立样例库和开机服务恢复流程，健康读数来自本次测量。
set -euo pipefail
if (( $# != 0 )); then
    echo "Usage: bash scripts/p642_try.sh" >&2
    exit 2
fi
exec bash "$(dirname -- "${BASH_SOURCE[0]}")/p62_try.sh" --p642
