#!/usr/bin/env bash
# 仅试跑真实应用，沿用 P6.2 的临时数据库与服务恢复流程。
set -euo pipefail
if (( $# != 0 )); then
    echo "Usage: bash scripts/p641_try.sh" >&2
    exit 2
fi
exec bash "$(dirname -- "${BASH_SOURCE[0]}")/p62_try.sh" --p641
