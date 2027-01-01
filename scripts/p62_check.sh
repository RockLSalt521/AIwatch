#!/usr/bin/env bash
# 两个版本复用回归项目，构建目录隔离。
set -euo pipefail
exec bash "$(dirname -- "${BASH_SOURCE[0]}")/p61_check.sh" --p62
