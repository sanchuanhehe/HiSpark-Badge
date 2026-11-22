# 设计资源工具

从工程根目录通过 uv run --project tools python tools/脚本名.py 运行。

- build_screens.py：生成原生像素图、screens.json 和 screen-atlas.png；需要中文字体。
- build_design_book.py：使用已有资源生成自包含设计书及功能示意 SVG。
- build_prototype.py：将模板、实际正面印层 SVG 和屏幕数据打包成可直接打开的交互演示。

Pillow / reportlab 版本来自前期实际渲染环境；尚未在本工程新建 uv 虚拟环境或生成 uv.lock。软件依赖不包含 WS53 SDK。
