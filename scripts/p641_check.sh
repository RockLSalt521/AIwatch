#!/usr/bin/env bash
# 独立构建和离屏检查，不操作开机服务。
set -euo pipefail
exec bash "$(dirname -- "${BASH_SOURCE[0]}")/p61_check.sh" --p641
