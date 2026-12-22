#!/usr/bin/env bash
# 手工执行只读取版本和服务状态。upgrade.sh 复用相同的进程校验逻辑。
set -euo pipefail

ROOT=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd -P)
BUILD_DIR="$ROOT/build/cmake-debug"
BUILD="$BUILD_DIR/aiwatch_ui"
INSTALLED=/usr/local/bin/aiwatch_ui
UNIT=aiwatch-ui.service

error() {
    printf '[FAIL] %s\n' "$*" >&2
    return 1
}

revision() {
    local head changes
    head=$(git -C "$ROOT" rev-parse --short=7 HEAD) || return 1
    changes=$(git -C "$ROOT" --no-optional-locks status --porcelain --untracked-files=normal) || return 1
    if [[ -n $changes ]]; then
        head+="-dirty"
    fi
    printf '%s\n' "$head"
}

# 老版本会忽略 --version 并直接打开 LCD，因此检查时只读取嵌入的字符串。
binary_version() {
    LC_ALL=C grep -aom1 -E 'AIWatch Git: [a-z0-9-]+  Build: [0-9-]{10} [0-9:]{8}' -- "$1"
}

digest() {
    local result
    result=$(sha256sum -- "$1") || return 1
    printf '%s\n' "${result%% *}"
}

property() {
    systemctl show "$UNIT" --property="$1" --value
}

# expected 为本次构建或回滚备份的 SHA-256，不能仅凭进程名判断版本。
verify_live() {
    local expected=$1 pid path disk live
    pid=$(property MainPID) || return 1
    printf 'Service: %s  MainPID: %s\n' "$UNIT" "$pid"
    if ! systemctl is-active --quiet "$UNIT" || [[ ! $pid =~ ^[1-9][0-9]*$ ]]; then
        error "服务未正常运行"
        return 1
    fi
    path=$(sudo -n readlink -- "/proc/$pid/exe") || return 1
    disk=$(digest "$INSTALLED") || return 1
    live=$(sudo -n sha256sum -- "/proc/$pid/exe") || return 1
    live=${live%% *}
    printf 'Running path:   %s\nInstall SHA256: %s\nRunning SHA256: %s\n' "$path" "$disk" "$live"
    if [[ $path != "$INSTALLED" || $disk != "$expected" || $live != "$expected" ]]; then
        error "运行路径或 SHA-256 不一致"
        return 1
    fi
    [[ $(property MainPID) == "$pid" && $(property SubState) == running ]] ||
        error "校验期间主进程发生变化"
}

check_version() {
    local git_id built installed expected boot
    git_id=$(revision)
    printf 'Git HEAD:       %s\n' "$git_id"
    [[ -x $BUILD && -x $INSTALLED ]] || error "缺少构建文件或安装文件"
    built=$(binary_version "$BUILD" || true)
    installed=$(binary_version "$INSTALLED" || true)
    boot=$(property UnitFileState)
    expected=$(digest "$BUILD")
    printf 'Build:          %s\nInstall:        %s\n' "${built:-无版本信息}" "${installed:-无版本信息}"
    printf 'Auto Start:     %s\nBuild SHA256:   %s\n' "$boot" "$expected"
    # 服务以 root 运行，读取 /proc/<PID>/exe 需要相应权限。
    sudo -v
    verify_live "$expected"
    [[ $boot == enabled ]] || error "服务未设置为开机自启"
    [[ -n $built && $installed == "$built" ]] || error "程序未嵌入版本或版本不一致"
    [[ $built == "AIWatch Git: $git_id  Build: "* ]] || error "构建版本和当前 Git 状态不同"
    printf '[PASS] 构建、安装和运行程序一致，服务已启用。\n'
}

if [[ ${BASH_SOURCE[0]} == "$0" ]]; then
    check_version
fi
