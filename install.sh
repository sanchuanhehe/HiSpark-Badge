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

    commit=442e6bc93465eefb7b917ae58051a6cc864ae865
    tree=b91449af74216679ac43af874db2d2ed7b1cb8fe
    revision="ph3-$commit"
    command -v git >/dev/null 2>&1 || { echo "请先安装 Git。" >&2; exit 1; }
    unset GIT_DIR GIT_WORK_TREE GIT_INDEX_FILE GIT_COMMON_DIR GIT_OBJECT_DIRECTORY GIT_ALTERNATE_OBJECT_DIRECTORIES
    old=
    if [ -e "$project" ] || [ -L "$project" ]; then
        marker=$(cat "$project/.ph3-version" 2>/dev/null || true)
        if [ -L "$project" ] || [ ! -f "$project/setup.command" ] ||
            { [ "$marker" != "$version" ] && [ "$marker" != "$revision" ] && [ "$marker" != "ph3-2113848dcb7720f5404bc6404d9af03069d61162" ]; }; then
            echo "$project 已存在且不属于本版，未覆盖。请用 PH3_HOME 指定其他目录。" >&2
            exit 1
        fi
        old="$base/old-$(basename "$stage" | cut -d. -f3)"
    fi
    if [ -n "$old" ] && [ "$marker" = "$revision" ] && [ -d "$project/.git" ]; then
        echo "复用已初始化的工程 $project"
    else
        # 临时库只负责下载。仅将锁定的离树源码导出到学员仓库。
        repo="$stage/upstream"
        src="$stage/badge-workshop"
        git init -q --template= "$repo"
        git -C "$repo" config core.autocrlf false
        for site in github.com gitcode.com; do
            git -C "$repo" config remote.origin.url "https://$site/sanchuanhehe/HiSpark-Badge.git"
            if GIT_TERMINAL_PROMPT=0 git -C "$repo" fetch -q --depth=1 --no-tags --filter=blob:none origin "$commit" &&
                [ "$(git -C "$repo" rev-parse FETCH_HEAD)" = "$commit" ] &&
                GIT_TERMINAL_PROMPT=0 git -C "$repo" read-tree -m -u "$commit:firmware/badge-workshop" &&
                GIT_TERMINAL_PROMPT=0 git -C "$repo" checkout-index --all --force --prefix=../badge-workshop/; then
                break
            fi
        done
        test -f "$src/setup.command" || { echo "下载工作坊失败" >&2; exit 1; }
        git init -q --template= "$src"
        git -C "$src" symbolic-ref HEAD refs/heads/main
        git -C "$src" config core.autocrlf false
        git -C "$src" add -f -- .
        [ "$(git -C "$src" write-tree)" = "$tree" ] || { echo "源码校验失败" >&2; exit 1; }
        git -C "$src" -c user.name='PH3 Workshop' -c user.email=workshop@ph3.invalid \
            -c core.hooksPath=.git/hooks commit -q --no-gpg-sign -m "Initial PH3 workshop (442e6bc)"
        mkdir -p "$src/.git/info"
        printf '/.ph3-version\n' > "$src/.git/info/exclude"
        printf '%s\n' "$revision" > "$src/.ph3-version"
        if [ -n "$old" ]; then
            test ! -e "$old" && test ! -L "$old" || exit 1
            mv "$project" "$old"
            echo "旧工程已备份至 $old"
        fi
        if ! mv "$src" "$project"; then
            if [ -n "$old" ] && [ ! -e "$project" ]; then mv "$old" "$project"; fi
            exit 1
        fi
        echo "已创建独立 Git 仓库，分支 main，源码 442e6bc"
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
