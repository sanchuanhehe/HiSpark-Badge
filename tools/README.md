# 设计资源工具

从工程根目录通过 uv run --project tools python tools/脚本名.py 运行。

- build_screens.py：生成原生像素图、screens.json 和 screen-atlas.png；需要中文字体。
- build_design_book.py：使用已有资源生成自包含设计书及功能示意 SVG。
- build_prototype.py：将模板、实际正面印层 SVG 和屏幕数据打包成可直接打开的交互演示。

设计资源工具的依赖见 [pyproject.toml](pyproject.toml)。[工作坊固件](../firmware/README.md)使用独立构建环境。

[export_jlc_positions.py](export_jlc_positions.py) 用于导出嘉立创贴装坐标，需使用 KiCad 10 自带的 Python 和 pcbnew。

[PH3 局域网安装站](ph3-lan/README.md) 用于在 macOS 上整理 Windows x64 课堂资源、生成离线包并提供一键安装入口。安装包由讲师按清单准备。
