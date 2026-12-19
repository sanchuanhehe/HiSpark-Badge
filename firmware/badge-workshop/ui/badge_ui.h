/**
 * @file
 * @brief 面板任务独占的 LVGL 黑白名片和交流状态选择器。
 * @ingroup display
 */
#ifndef BADGE_UI_H
#define BADGE_UI_H
#include <stdbool.h>
#include <stdint.h>

/** @brief 菜单命令，按键和串口共用。 */
enum ui_action { UI_CARD, UI_MENU, UI_NEXT, UI_PREV, UI_OK, UI_BACK, UI_CLEAR };

/**
 * @brief 初始化 LVGL 并绘制第一张名片。
 * @param[in] now 当前单调毫秒数。
 * @return 成功生成完整的首帧时为 true。
 */
bool badge_ui_init(uint64_t now);

/**
 * @brief 处理操作并同步完成内存绘制，电子纸异步刷新。
 * @param[in] action 菜单操作。
 * @param[in] now 当前单调毫秒数。
 */
void badge_ui_action(enum ui_action action, uint64_t now);

/**
 * @brief 查询菜单是否占用方向键。
 * @return 正在选择状态时为 true。
 */
bool badge_ui_active(void);

/**
 * @brief 读取当前焦点或已选状态。
 * @return 常量中文字符串。
 */
const char *badge_ui_selection(void);

/**
 * @brief 获取本次开机后合并提交的 UI 帧数。
 * @return 已提交帧数。
 */
unsigned badge_ui_frames(void);
/**
 * @brief 返回 LVGL 内存池已用峰值。
 * @return 峰值字节数。
 */
unsigned badge_ui_heap_peak(void);
#endif
