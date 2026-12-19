/**
 * @file
 * @brief 双板星闪会话和状态灯。
 * @ingroup wireless
 * @note 仅在面板任务内调用，时间参数来自同一单调时钟。
 */
#ifndef BADGE_RADIO_H
#define BADGE_RADIO_H
#include <stdint.h>
#include <stdbool.h>
/**
 * @brief 判断按键是否由星闪会话占用。
 * @return 发现、等待、交换或断开期间为 true。
 */
bool radio_engaged(void);
/** @brief 按键或 AT 请求。A、B、右拨的含义随会话阶段改变。 */
enum radio_command { RADIO_A, RADIO_B, RADIO_RIGHT, RADIO_INVITE, RADIO_LISTEN, RADIO_ACCEPT,
                     RADIO_NEXT, RADIO_STATUS, RADIO_PEER };
/**
 * @brief 消费回调事件，推进服务发现、传输与超时处理。
 * @param[in] now 自启动起的毫秒数。首次启用星闪至少等待 5000 毫秒。
 */
void radio_tick(uint64_t now);
/**
 * @brief 在当前会话阶段处理用户请求。
 * @param[in] cmd 按键或显式命令。连接、配对和写回复都不能代替接受操作。
 * @param[in] now 当前单调毫秒数。
 */
void radio_command(enum radio_command cmd, uint64_t now);
/**
 * @brief 根据会话和邀请号计算当前灯色。
 * @param[in] now 当前单调毫秒数。
 * @return 传给 board_rgb() 的三位颜色掩码，0 表示熄灭。
 */
unsigned radio_led(uint64_t now);
#endif
