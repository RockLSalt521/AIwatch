#!/usr/bin/env bash
# 在板端以普通用户运行。只在安装、服务管理和读取 root 进程时使用 sudo。
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/check_version.sh"

stage=
backup=
rollback_pending=0

# 临时文件与目标在同一目录，校验通过后才原子替换。
stage_binary() {
    stage=$(sudo -n mktemp "$INSTALLED.new.XXXXXX") || return 1
    sudo -n install -o root -g root -m 0755 -- "$1" "$stage" || return 1
    [[ $(digest "$stage") == "$2" ]] || error "临时文件校验失败"
}

restart_and_verify() {
    local expected=$1 pid i
    sudo -n systemctl restart "$UNIT" || return 1
    pid=$(property MainPID) || return 1
    [[ $pid =~ ^[1-9][0-9]*$ ]] || return 1

    # 服务配置了失败自动重启，不能只检查刚启动时的 active 状态。
    printf '观察服务启动情况（8 秒）...\n'
    for ((i = 0; i < 8; i++)); do
        sleep 1 || return 1
        if [[ $(property MainPID) != "$pid" || $(property NRestarts) != 0 ]]; then
            error "服务退出或发生自动重启"
            return 1
        fi
    done
    verify_live "$expected" || return 1
    [[ $(property MainPID) == "$pid" ]] || error "校验完成前主进程已改变"
}

restore_backup() {
    [[ $(digest "$backup") == "$previous" ]] || return 1
    stage_binary "$backup" "$previous" || return 1
    sudo -n mv -fT -- "$stage" "$INSTALLED" || return 1
    stage=
    sudo -n systemctl reset-failed "$UNIT" || return 1
    restart_and_verify "$previous"
}

finish() {
    local status=$?
    trap - EXIT
    trap '' HUP INT TERM
    set +e
    if ((rollback_pending)); then
        printf '[FAIL] 升级未完成，正在恢复 %s\n' "$backup" >&2
        if restore_backup; then
            printf '[ROLLBACK] 已恢复原程序并复核运行文件。\n' >&2
            status=1
        else
            printf '[FAIL] 自动恢复未通过，请检查 %s。备份保留在 %s\n' "$UNIT" "$backup" >&2
            status=2
        fi
    fi
    if [[ -n $stage ]]; then
        sudo -n rm -f -- "$stage"
    fi
    exit "$status"
}

[[ $# == 0 && $EUID != 0 ]] || error "请使用普通用户执行 ./scripts/upgrade.sh"
for tool in cmake git flock pgrep systemctl sudo sha256sum; do
    command -v "$tool" >/dev/null || error "缺少命令 $tool"
done
exec 9<"$ROOT"
flock -n 9 || error "另一个升级任务正在运行"
[[ -f $INSTALLED && -x $INSTALLED && ! -L $INSTALLED ]] || error "原安装文件不可用，无法备份"
[[ $(property UnitFileState) == enabled ]] || error "服务未设置为开机自启"
[[ $(property ExecStart) == *"path=$INSTALLED "* ]] || error "服务启动路径与安装路径不符"

printf '[1/4] 构建 aiwatch_ui\n'
if [[ ! -f $BUILD_DIR/CMakeCache.txt ]]; then
    cmake -S "$ROOT" -B "$BUILD_DIR" -DCMAKE_BUILD_TYPE=Debug
fi
cmake --build "$BUILD_DIR" --target aiwatch_ui --parallel 2
git_id=$(revision)
version=$(binary_version "$BUILD") || error "构建文件没有版本信息"
[[ $version == "AIWatch Git: $git_id  Build: "* ]] || error "源码版本已改变，请重新构建"
[[ $("$BUILD" --version) == "$version" ]] || error "版本查询失败"
expected=$(digest "$BUILD")
printf '%s\nBuild SHA256: %s\n' "$version" "$expected"

# 避免前台测试程序与服务同时访问 LCD。
service_pid=$(property MainPID)
for pid in $(pgrep -x aiwatch_ui || true); do
    [[ $pid == "$service_pid" ]] || error "请先退出前台 aiwatch_ui（PID $pid）"
done

printf '[2/4] 备份并校验当前安装文件\n'
sudo -v
trap finish EXIT
trap 'exit 130' INT
trap 'exit 143' TERM
trap 'exit 129' HUP
previous=$(digest "$INSTALLED")
backup=$(sudo -n mktemp "$INSTALLED.bak.$(date +%Y%m%d-%H%M%S).XXXXXX")
sudo -n cp -p -- "$INSTALLED" "$backup"
[[ $(digest "$backup") == "$previous" ]] || error "备份校验失败，未替换程序"
printf 'Backup: %s\n' "$backup"

printf '[3/4] 安装新版本\n'
stage_binary "$BUILD" "$expected"
[[ $(digest "$INSTALLED") == "$previous" ]] || error "安装文件已被其他任务修改"
rollback_pending=1
sudo -n mv -fT -- "$stage" "$INSTALLED"
stage=

printf '[4/4] 重启并核对实际运行文件\n'
restart_and_verify "$expected"
[[ $(digest "$BUILD") == "$expected" ]] || error "升级期间构建文件已改变"
rollback_pending=0
printf '[PASS] 升级成功，%s\n' "$version"
