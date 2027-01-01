#!/usr/bin/env bash
# P6 本地构建和离屏回归。无需 sudo，不运行硬件界面，不改变开机服务。
set -euo pipefail
cd "$(dirname -- "${BASH_SOURCE[0]}")/.."
screen_tests=()
case "${1:-}" in
    "")    build=build/p61/cmake; version=P6.1 ;;
    --p62) build=build/p62/cmake; version=P6.2 ;;
    --p63) build=build/p63/cmake; version=P6.3 ;;
    --p641) build=build/p641/cmake; version=P6.4.1; screen_tests=(motion_screen_test) ;;
    --p642) build=build/p642/cmake; version=P6.4.2; screen_tests=(motion_screen_test heart_rate_screen_test) ;;
    --p643) build=build/p643/cmake; version=P6.4.3; screen_tests=(motion_screen_test heart_rate_screen_test stats_screen_test) ;;
    *) echo "Usage: bash scripts/p61_check.sh [--p62|--p63|--p641|--p642|--p643]" >&2; exit 2 ;;
esac
lvgl="$PWD/build/cmake-debug/_deps/lvgl-src"
config=(-DCMAKE_BUILD_TYPE=Debug -DAIWATCH_PROFILE=OFF -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
        "-DAIWATCH_VOSK_DIR:PATH=${AIWATCH_VOSK_DIR:-/opt/aiwatch/vosk-0.3.45}")
if [[ $version == P6.3 ]]; then
    config+=(-DAIWATCH_MENU_PREVIEW=ON)
elif [[ $version == P6.4.* ]]; then
    # 仅离屏菜单测试内置额外图标，试跑程序只保留七个真实应用。
    config+=(-DAIWATCH_MENU_PREVIEW=OFF)
fi
if [[ -f "$lvgl/CMakeLists.txt" ]]; then
    config+=("-DFETCHCONTENT_SOURCE_DIR_LVGL:PATH=$lvgl")
fi

echo "[1/3] 配置并构建独立的 $version 调试目录"
cmake -S . -B "$build" "${config[@]}"
cmake --build "$build" --parallel 2 --target aiwatch_ui screen_idle_test \
    display_swipe_test storage_test system_test
if [[ $version != P6.1 ]]; then
    cmake --build "$build" --parallel 2 --target p62_demo
    "$build/p62_demo"
fi
if (( ${#screen_tests[@]} )); then
    cmake --build "$build" --parallel 2 --target "${screen_tests[@]}"
fi

echo "[2/3] 检查追光表盘、星轨菜单、熄屏、唤醒、Stats 翻页、存储、系统监控与运动"
"$build/screen_idle_test"
"$build/display_swipe_test"
if [[ $version == P6.3 || $version == P6.4.* ]]; then
    "$build/display_swipe_test" 15
    "$build/display_swipe_test" 30
fi
"$build/storage_test"
"$build/system_test"
cc -std=c17 -Wall -Wextra -Isrc tests/motion_service_test.c \
    src/services/motion/motion_service.c -lm -o "$build/motion_service_test"
"$build/motion_service_test"
for test_name in "${screen_tests[@]}"; do
    echo "检查 $test_name"
    "$build/$test_name"
done

echo "[3/3] 检查采样脚本"
python3 -B tests/p52_report_test.py
python3 -B tests/p53_threads_test.py
echo "[PASS] $version build and offline checks"
