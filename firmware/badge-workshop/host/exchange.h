/**
 * @file
 * @brief 浏览器练习使用的纯本地邀请状态机。
 * @ingroup preview
 * @note 不建立无线连接，不写入真实设备。
 */
#ifndef WORKSHOP_EXCHANGE_H
#define WORKSHOP_EXCHANGE_H
#include <stdbool.h>
#include <stdint.h>

/** @brief 模拟界面状态。 */
typedef enum { NEARBY, WAIT_PEER, EXCHANGED } badge_state_t;
/** @brief 练习事件。WRITE_OK 不代表同桌接受。 */
typedef enum { INVITE, WRITE_OK, ACCEPT, DECLINE, CANCEL, TIMEOUT } badge_event_t;
/** @brief 单个预览会话，调用方持有。 */
typedef struct {
    badge_state_t state; /**< 预览界面的当前状态。 */
    uint32_t invitation; /**< 当前邀请序号，防止迟到回复串轮。 */
    bool has_peer_card; /**< 单个同桌的收藏标志。 */
} badge_exchange_t;

/**
 * @brief 重置到附近列表并清空模拟收藏。
 * @param[out] exchange 会话对象。
 */
void badge_exchange_init(badge_exchange_t *exchange);
/**
 * @brief 应用与当前邀请匹配的事件。
 * @param[in,out] exchange 练习会话。
 * @param[in] event 界面动作或定时事件。
 * @param[in] invitation 界面最近读到的序号，过期则忽略。
 */
void badge_apply(badge_exchange_t *exchange, badge_event_t event, uint32_t invitation);
/**
 * @brief 获取主机预览用的状态名。
 * @param[in] state 当前界面状态。
 * @return 静态字符串，无效状态返回 unknown。
 */
const char *badge_state_name(badge_state_t state);
#endif
