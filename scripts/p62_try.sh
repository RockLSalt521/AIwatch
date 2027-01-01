#!/usr/bin/env bash
# 手工试跑。闹钟和倒计时无法跨进程保留，务必先确认没有重要任务。
set -euo pipefail
cd "$(dirname -- "${BASH_SOURCE[0]}")/.."
phase=p62
count=7
if [[ ${1:-} == --p63 ]]; then
    phase=p63
    count=${2:-7}
    case "$count" in
        7|15|30) ;;
        *) echo "Usage: bash scripts/p63_try.sh [7|15|30]" >&2; exit 2 ;;
    esac
elif [[ ${1:-} == --p641 ]]; then
    phase=p641
elif [[ ${1:-} == --p642 ]]; then
    phase=p642
elif [[ ${1:-} == --p643 ]]; then
    phase=p643
fi
build=build/$phase/cmake
unit=aiwatch-ui.service
if [[ ! -x "$build/aiwatch_ui" || ! -x "$build/p62_demo" ]]; then
    echo "请先运行 bash scripts/${phase}_check.sh" >&2
    exit 1
fi
require_service() {
    if ! systemctl is-active --quiet "$unit" ||
       [[ "$(pgrep -x aiwatch_ui || true)" != "$(systemctl show "$unit" -p MainPID --value)" ]]; then
        echo "请先确认只有开机服务运行且状态为 active。" >&2
        exit 1
    fi
}
require_service
if [[ $phase == p63 ]]; then
    echo "菜单共 $count 项。前 7 项为真实应用，额外 Demo 仅用于测试导航。"
    echo "右上角轻点一次切换布局，星轨左右翻页，蜂窝和列表上下滚动。"
elif [[ $phase == p641 ]]; then
    echo "进入运动，检查步数进度、活动时间、本次步数和运动详情。清零本次步数后，今日累计应保留。"
elif [[ $phase == p642 ]]; then
    echo "进入健康，观察未放手指、测量中和获得读数时的提示。移开手指后，检查上次读数标记和等待状态。"
    echo "点「查看记录」核对本次试跑的测量结果。临时库不预填健康读数。"
elif [[ $phase == p643 ]]; then
    echo "临时库预置七天运动数据和 5 条虚构健康记录，仅供演示。"
    echo "进入统计，编辑今日步数目标，左右滑动切页。点按趋势柱查看当天数据，再到历史记录翻页。"
fi
echo "试跑会暂时停止开机服务，中断当前计时和闹钟。Ctrl+C 退出并恢复服务。"
echo "示例库为 6420 / 8000 步、32 分钟，抬腕 ON，屏幕轴 -Z，15 秒熄屏。"
sudo -v
if [[ $phase == p643 ]]; then
    db=$(sudo "$build/p62_demo" --stats)
else
    db=$(sudo "$build/p62_demo" --sample)
fi
[[ $db =~ ^/run/aiwatch-p62-[[:alnum:]]{6}/test\.db$ ]] || exit 1
echo "临时数据库 $db"
require_service
restore() {
    echo "正在恢复开机服务"
    if ! sudo systemctl start "$unit" || ! systemctl is-active "$unit"; then
        echo "恢复失败，请执行 sudo systemctl start $unit 并检查状态。" >&2
        exit 1
    fi
}
trap restore EXIT
trap 'exit 130' INT
trap 'exit 143' TERM
trap 'exit 129' HUP
sudo systemctl stop "$unit"
if pgrep -x aiwatch_ui >/dev/null; then
    echo "仍有 UI 实例，取消试跑。" >&2
    exit 1
fi
sudo env AIWATCH_DB_PATH="$db" AIWATCH_TRUST_CLOCK=1 AIWATCH_MENU_PREVIEW_COUNT="$count" \
    AIWATCH_ASR_MODEL_DIR=/opt/aiwatch/models/vosk-model-small-cn-0.22 \
    "$build/aiwatch_ui"
