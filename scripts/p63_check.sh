#!/usr/bin/env bash
# 独立构建，验证 7 个真实应用及 15、30 项的滚动和翻页。
set -euo pipefail
exec bash "$(dirname -- "${BASH_SOURCE[0]}")/p61_check.sh" --p63
