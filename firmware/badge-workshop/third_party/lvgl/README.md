# LVGL 9.3.0 离线源码

上游为 [LVGL v9.3.0](https://github.com/lvgl/lvgl/releases/tag/v9.3.0)，锁定提交 [c033a98](https://github.com/lvgl/lvgl/tree/c033a98afddd65aaafeebea625382a94020fe4a7)。保留 [MIT 许可](LICENCE.txt)、[TLSF](LICENSE_TLSF.txt) 和 [sprintf](LICENSE_SPRINTF.txt) 的许可。

主机测试和固件构建共用 [源码准备工具](../../tools/lvgl_source.py)，先核对本目录的 SHA256，再把头文件和所需 C 源码解压到工程的 build 目录。压缩包中不含预编译库，源码筛选见 selected()，界面裁剪见 [lv_conf.h](../../ui/lv_conf.h)。离线构建无需访问上游。

## 维护时重建

从 [GitHub 固定提交归档](https://codeload.github.com/lvgl/lvgl/tar.gz/c033a98afddd65aaafeebea625382a94020fe4a7) 获取源码，在工作坊根目录执行以下命令。工具先核验原厂归档，再重建源码子集。

```sh
uv run --no-project tools/lvgl_source.py --pack lvgl-c033a98afddd65aaafeebea625382a94020fe4a7.tar.gz
uv run workshop.py check
```

原厂及子集的 SHA-256 均记录在 [依赖锁文件](../../../../upstream.lock.json)。压缩器版本可能影响字节摘要。更新时核对文件清单、内容、许可和摘要，再验证 WS53 构建。
