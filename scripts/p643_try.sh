#!/usr/bin/env bash
# 用独立的七天样例库试跑统计页，退出时恢复开机服务。
set -euo pipefail
if (( $# != 0 )); then
    echo "Usage: bash scripts/p643_try.sh" >&2
    exit 2
fi
exec bash "$(dirname -- "${BASH_SOURCE[0]}")/p62_try.sh" --p643
