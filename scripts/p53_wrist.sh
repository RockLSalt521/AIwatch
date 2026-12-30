#!/usr/bin/env bash
# 手动执行。检查通过后才暂时停止已安装的 UI，使用空库观察抬腕全过程。
set -euo pipefail
cd "$(dirname -- "${BASH_SOURCE[0]}")/.."
unit=aiwatch-ui.service
require_service() {
    if ! systemctl is-active --quiet "$unit" ||
       [[ "$(pgrep -x aiwatch_ui || true)" != "$(systemctl show "$unit" -p MainPID --value)" ]]; then
        echo "请先在原试跑终端按 Ctrl+C，确认只有开机服务运行且状态为 active。" >&2
        exit 1
    fi
}

require_service
bash scripts/p53_check.sh
require_service
echo "试跑将停止当前 UI，清空运行中的计时和本次闹钟。按 Ctrl+C 结束并恢复服务。"
echo "空库请重新选 Raise to wake = ON、正确的 Screen axis 和 15 s。"
echo "返回表盘，等 screen=OFF。侧立静止到 phase=ARMED，再翻到屏幕朝上并停稳。"
sudo -v
tmp=$(sudo mktemp -d /run/aiwatch-p53-XXXXXXXX)
log=$(mktemp build/p53/wrist-XXXXXXXX.log)
restore() {
    echo
    echo "恢复开机服务，抬腕日志保存在 $log"
    if ! sudo systemctl start "$unit" || ! systemctl is-active "$unit"; then
        echo "恢复失败，请执行 sudo systemctl start $unit 并检查状态。" >&2
        exit 1
    fi
    echo "最近的抬腕阶段变化（完整采样见上面的日志文件）"
    awk '
        /screen=|event=|sample=INVALID/ { print; last = ""; next }
        /phase=/ {
            key = $3 " " $4
            if (key != last) print
            last = key
        }
    ' "$log" | tail -n 32
}
trap restore EXIT
trap 'exit 130' INT
trap 'exit 143' TERM
trap 'exit 129' HUP
sudo systemctl stop "$unit"
if pgrep -x aiwatch_ui >/dev/null; then
    echo "存在其他 UI 实例，取消试跑。" >&2
    exit 1
fi
sudo env AIWATCH_DB_PATH="$tmp/test.db" AIWATCH_WRIST_DEBUG=1 \
    AIWATCH_ASR_MODEL_DIR=/opt/aiwatch/models/vosk-model-small-cn-0.22 \
    ./build/p53/cmake/aiwatch_ui 2>&1 | tee >(grep --line-buffered '^\[WRIST\]' > "$log")
