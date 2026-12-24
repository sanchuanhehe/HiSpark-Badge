#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
label=com.sanchuan.ph3-lan
if launchctl print "gui/$(id -u)/$label" >/dev/null 2>&1; then
  echo '服务已启动，当前地址如下'
  cat "$(cat logs/runtime)/url.txt" || echo '请检查 Wi-Fi 和日志'
  exit
fi
mkdir -p logs stage
test -f public/SHA256SUMS.txt || { echo "请先按 README.md 准备资源并运行 build.py"; exit 1; }
(cd public && shasum -a 256 -c SHA256SUMS.txt)
runtime=$(mktemp -d /private/tmp/ph3-windows.XXXXXXXX)
cp -cR public "$runtime/" || cp -R public "$runtime/"
cp server.py allowed.txt "$runtime/"
echo "$runtime" > logs/runtime
export UV_CACHE_DIR="$PWD/stage/cache"
export PATH="$HOME/.local/bin:/opt/homebrew/bin:/usr/local/bin:$PATH"
python=$(uv python find 3.12)
launchctl submit -l "$label" -o "$runtime/log" -e "$runtime/error" -- "$python" -I -B "$runtime/server.py"
for n in {1..20}; do
  if test -s "$runtime/url.txt"; then
    url=$(cat "$runtime/url.txt")
    curl -fsS --noproxy '*' "$url/" -o /dev/null && echo "Windows 安装页 $url/" && exit 0
  fi
  sleep .5
done
echo "暂未监听，请检查 Wi-Fi 与 $runtime 下的 log 和 error。"
tail -5 "$runtime/log" "$runtime/error" || true
exit 1
