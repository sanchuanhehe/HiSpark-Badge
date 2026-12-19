/**
 * @file
 * @brief 提供给 workshop.py 通过 ctypes 调用的主机动态库入口。
 * @ingroup preview
 */
#include "card.h"
#include "exchange.h"
#include "board.h"
#include <string.h>

static badge_exchange_t session;
/** @brief 预览页面动作到本地练习事件的映射。 */
typedef struct {
    const char *name;     /**< 页面中 data-event 的值。 */
    badge_event_t event;  /**< 传给 badge_apply() 的事件。 */
} binding_t;
static const binding_t bindings[] = {
    {"invite", INVITE}, {"write_ok", WRITE_OK}, {"accept", ACCEPT},
    {"decline", DECLINE}, {"cancel", CANCEL}, {"timeout", TIMEOUT}
};

/** @brief 清空当前练习会话。 */
void demo_reset(void) { badge_exchange_init(&session); }
/** @return 当前界面状态名。 */
const char *demo_state(void) { return badge_state_name(session.state); }
/** @return 本轮邀请编号。 */
uint32_t demo_id(void) { return session.invitation; }
/** @return 收藏数量，单人练习中只有 0 或 1。 */
int demo_cards(void) { return session.has_peer_card ? 1 : 0; }
/** @return 预览宽度，单位为像素。 */
int demo_width(void) { return BADGE_SCREEN_WIDTH; }
/** @return 预览高度，单位为像素。 */
int demo_height(void) { return BADGE_SCREEN_HEIGHT; }
/** @return 只读昵称。 */
const char *demo_name(void) { return badge_name; }
/** @return 只读代号。 */
const char *demo_tag(void) { return badge_tag; }
/** @return 只读话题。 */
const char *demo_topic(void) { return badge_topic; }
/**
 * @param[in] row 图标行号，范围 0 到 6。
 * @return 对应的只读点阵字符串，越界返回空串。
 */
const char *demo_icon(int row) { return row >= 0 && row < 7 ? badge_icon[row] : ""; }

/**
 * @brief 向课堂模拟器提交界面动作。
 * @param[in] name 事件名称，非空字符串指针。
 * @param[in] invitation 发起操作时页面显示的邀请号。
 * @return 名称存在时为 1，未知时为 0。状态机仍会拒绝过期事件。
 */
int demo_event(const char *name, uint32_t invitation)
{
    for (unsigned i = 0; i < sizeof(bindings) / sizeof(bindings[0]); ++i) {
        if (strcmp(name, bindings[i].name) == 0) {
            badge_apply(&session, bindings[i].event, invitation);
            return 1;
        }
    }
    return 0;
}
