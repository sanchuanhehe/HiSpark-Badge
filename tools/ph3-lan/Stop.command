#!/bin/bash
cd "$(dirname "$0")"
launchctl remove com.sanchuan.ph3-lan && echo '已停止 PH3 局域网服务。' || echo '当前用户没有正在运行的 PH3 服务。'
