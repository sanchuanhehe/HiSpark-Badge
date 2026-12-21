/**
 * @file
 * @brief 面板任务独占的 LVGL 黑白名片和交流状态选择器。
 * @ingroup display
 */
#ifndef BADGE_UI_H
#define BADGE_UI_H
#include <stdbool.h>
#include <stdint.h>
#include "presence.h"

/** @brief 菜单命令，按键和串口共用。 */
enum ui_action { UI_CARD, UI_MENU, UI_NEXT, UI_PREV, UI_OK, UI_BACK, UI_CLEAR, UI_NEARBY };

/**
 * @brief 初始化 LVGL 并绘制第一张名片。
 * @param[in] now 当前单调毫秒数。
 * @return 成功生成完整的首帧时为 true。
 */
bool badge_ui_init(uint64_t now);

/** @brief 更新本机电量。0～100 为估算百分数，其余值显示双横线。 */
void badge_ui_battery(int percent, uint64_t now);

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
/** @brief 判断当前是否是附近列表。
 * @return 列表可见时为 true。
 */
bool badge_ui_nearby(void);
/** @brief 已确认的状态索引，PRESENCE_OFF 表示停发。
 * @return 已确认的状态值。
 */
unsigned badge_ui_status(void);
/** @brief 合并列表变更、无线失败和分享过期提示。
 * @param people 长期有效的只读视图。
 * @param state 已确认状态。
 * @param now 当前毫秒。
 */
void badge_ui_sync(const people_t *people, unsigned state, uint64_t now);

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
