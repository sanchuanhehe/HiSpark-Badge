/**
 * @file
 * @brief 单个模拟同桌的邀请与确认规则。
 * @ingroup preview
 */
#include "exchange.h"

void badge_exchange_init(badge_exchange_t *exchange)
{
    *exchange = (badge_exchange_t){ .state = NEARBY };
}

void badge_apply(badge_exchange_t *exchange, badge_event_t event, uint32_t invitation)
{
    if (event == INVITE) {
        /* 对方的迟到回复，以及迟到的“邀请”点击，都不能操作一轮新的邀请。 */
        if (exchange->state != WAIT_PEER && invitation == exchange->invitation &&
            exchange->invitation < UINT32_MAX) {
            exchange->invitation++;
            exchange->state = WAIT_PEER;
        }
        return;
    }
    if (exchange->state != WAIT_PEER || exchange->invitation != invitation) {
        return;
    }
    switch (event) {
        case ACCEPT:
            exchange->has_peer_card = true;
            exchange->state = EXCHANGED;
            break;
        case DECLINE:
        case CANCEL:
        case TIMEOUT:
            exchange->state = NEARBY;
            break;
        case WRITE_OK: /* 收到写入回执后，仍等对方亲自确认。 */
        default:
            break;
    }
}

const char *badge_state_name(badge_state_t state)
{
    switch (state) {
        case NEARBY: return "nearby";
        case WAIT_PEER: return "wait_peer";
        case EXCHANGED: return "exchanged";
        default: return "unknown";
    }
}
