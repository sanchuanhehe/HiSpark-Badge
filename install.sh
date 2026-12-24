#!/bin/sh
# HiSpark Badge PH3 在线安装。函数完整读入后才执行，兼容 curl | sh。
ph3_install() (
    set -eu
    version=ph3-setup-1.0.0
    base=${PH3_HOME:-"$HOME/HiSpark-PH3"}
    host=$(uname -s)-$(uname -m)
    case "$host" in
        Darwin-arm64|Linux-x86_64) default_mode=build ;;
        Darwin-x86_64|Linux-aarch64|Linux-arm64) default_mode=flasher ;;
        *) echo "暂不支持 $host" >&2; exit 1 ;;
    esac
    mode=${PH3_MODE:-$default_mode}
    case "$mode" in
        build|flasher|replace-fbb|download) ;;
        *) echo 'PH3_MODE 可选 build、flasher、replace-fbb 或 download。' >&2; exit 1 ;;
    esac
    case "$base" in
        /*) ;;
        *) base="$PWD/$base" ;;
    esac
    project="$base/badge-workshop"
    hcc=ws63-hcc-7.3.0-macos-arm64
    umask 022
    mkdir -p "$base"
    stage=$(mktemp -d "$base/.ph3.XXXXXXXX")
    trap 'rm -rf "$stage"' EXIT
    trap 'exit 1' HUP INT TERM

    ph3_digest() {
        if command -v sha256sum >/dev/null 2>&1; then
            sha256sum < "$1" | awk '{print $1}'
        else
            shasum -a 256 < "$1" | awk '{print $1}'
        fi
    }

    ph3_fetch() {
        for site in gitcode.com github.com; do
            echo "正在从 $site 下载 $1"
            if curl -fsSL --proto '=https' --proto-redir '=https' --connect-timeout 15 \
                --max-time 600 --retry 2 -o "$stage/$1.part" \
                "https://$site/sanchuanhehe/HiSpark-Badge/releases/download/$version/$1" &&
                [ "$(ph3_digest "$stage/$1.part")" = "$2" ]; then
                mv "$stage/$1.part" "$stage/$1"
                return 0
            fi
            echo "$site 下载或 SHA-256 校验失败。" >&2
        done
        echo "未取得有效的 $1，已停止安装。" >&2
        return 1
    }

    if [ -e "$project" ] || [ -L "$project" ]; then
        if [ -L "$project" ] || [ ! -f "$project/setup.command" ] ||
            [ "$(cat "$project/.ph3-version" 2>/dev/null || true)" != "$version" ]; then
            echo "$project 已存在且不属于本版，未覆盖。请用 PH3_HOME 指定其他目录。" >&2
            exit 1
        fi
        echo "复用 ${project}，保留已有文件。"
    else
        ph3_fetch badge-workshop.tar.gz 84ca5e16636a937263cf88c73add1055ebe46947dc0a708d65132a036120f9b3
        tar -xzf "$stage/badge-workshop.tar.gz" -C "$stage"
        test -f "$stage/badge-workshop/setup.command"
        printf '%s\n' "$version" > "$stage/badge-workshop/.ph3-version"
        mv "$stage/badge-workshop" "$project"
    fi
    echo "工程目录  $project"
    case "$mode" in
        download) exit 0 ;;
        flasher) bash "$project/setup.command" --install-flasher; exit 0 ;;
        replace-fbb) bash "$project/setup.command" --replace-fbb; exit 0 ;;
    esac
    if [ "$host" = Darwin-arm64 ] && [ -z "${WS53_HCC_ROOT:-}" ] &&
        [ ! -d "$base/$hcc" ] && [ ! -e "$base/$hcc.tar.gz" ]; then
        ph3_fetch "$hcc.tar.gz" 13bc7be12af316a5a92a76f39d17a416bf7ef190df7b4156823b2b4a79db52f8
        mv "$stage/$hcc.tar.gz" "$base/$hcc.tar.gz"
    fi
    bash "$project/setup.command"
    echo "修改 $project/main/card.json 后，运行 bash \"$project/setup.command\" 重新编译。"
)
ph3_install
