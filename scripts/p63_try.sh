#!/usr/bin/env bash
# 复用 P6.2 临时数据库和开机服务恢复流程。
set -euo pipefail
if (( $# > 1 )); then
    echo "Usage: bash scripts/p63_try.sh [7|15|30]" >&2
    exit 2
fi
exec bash "$(dirname -- "${BASH_SOURCE[0]}")/p62_try.sh" --p63 "${1:-7}"
