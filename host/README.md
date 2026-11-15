# 配套工具

prototype/index.html 是本地交互模拟，可直接在浏览器打开；无真实设备连接，无网络请求。输入和状态仅在本次打开期间有效，刷新恢复默认。支持 CORE 的按键、名牌编辑、模拟连接、双向交换确认和集章去重。

prototype/template.html 是维护源，屏幕位图来自 ../docs/design/screens.json。运行 `uv run --project tools python tools/build_prototype.py` 生成 index.html。原型画面为操作演示放大比例，不是结构图；小游戏与部分高级设置只有设计规格。

未来真实工具的通信协议与固件同步设计；本项目尚未实现 BLE、SLE、UART 传输或 App。
