#!/usr/bin/env bash
# 只在本进程选择开发环境。检查、还原和烧录不会触发安装。
set -euo pipefail
cd "$(dirname "$0")"
export PATH="$HOME/.local/bin:/opt/homebrew/bin:/usr/local/bin:$PATH"
export FBB_NO_UPDATE_CHECK=1

ph3_fbb_ready() {
    local version
    version=$(fbb --version 2>/dev/null) || return 1
    [[ $version =~ ([0-9]+)\.([0-9]+)\.([0-9]+) ]] || return 1
    (( BASH_REMATCH[1] > 1 || (BASH_REMATCH[1] == 1 && BASH_REMATCH[2] >= 3) ))
}

case ${1:-} in
    --install-flasher|--replace-fbb|"") ;;
    *) export UV_OFFLINE=1 ;;
esac
if [[ ${UV_OFFLINE:-0} != 1 ]] && {
    ! command -v uv >/dev/null || { [[ ${1:-} != --install-flasher ]] && ! ph3_fbb_ready; }
}; then
    if [[ ${1:-} == --install-flasher ]]; then
        echo "正在安装 uv，以便独立运行烧录工具安装器…"
        url=https://astral.sh/uv/install.sh
        export UV_INSTALL_DIR="$HOME/.local/bin" UV_NO_MODIFY_PATH=1
    else
        echo "正在从海思官方下载并安装 FBB、uv、Python 和构建依赖…"
        url=https://dl.hispark.hisilicon.com/bootstrap.sh
    fi
    script=$(mktemp)
    trap 'rm -f "$script"' EXIT
    if ! curl -fsSL --proto '=https' --proto-redir '=https' --retry 2 --connect-timeout 15 --max-time 90 \
        -o "$script" "$url" || ! (unset FBB_SDK_DIR; cd "$HOME" && sh "$script"); then
        echo "官方安装未完成，检查本地依赖。" >&2
    fi
    rm -f "$script"
    trap - EXIT
fi
if ! command -v uv >/dev/null; then
    echo "缺少 uv，请先运行安装入口或按指南第 2 节安装。" >&2
    exit 1
fi
exec uv run --no-project --python 3.12 tools/setup_ph3.py "$@"
