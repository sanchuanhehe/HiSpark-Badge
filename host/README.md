# 整机交互原型

打开 [prototype/index.html](prototype/index.html) 可演练 CORE 的按键、名牌编辑、模拟连接、双向交换确认和集章去重。页面在浏览器本地运行，刷新后恢复默认。小游戏与部分高级设置只有设计规格。

编辑 [template.html](prototype/template.html) 后，在仓库根目录执行 `uv run --project tools python tools/build_prototype.py`。屏幕数据来自 [screens.json](../docs/design/screens.json)。

开发实板应用或运行课堂名片预览，请打开 [WS53 固件工程](../firmware/README.md)。本目录的原型不与胸牌通信。
