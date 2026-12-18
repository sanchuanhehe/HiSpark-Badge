#ifndef WORKSHOP_EXCHANGE_H
#define WORKSHOP_EXCHANGE_H
#include <stdbool.h>
#include <stdint.h>

typedef enum { NEARBY, WAIT_PEER, EXCHANGED } badge_state_t;
typedef enum { INVITE, WRITE_OK, ACCEPT, DECLINE, CANCEL, TIMEOUT } badge_event_t;
typedef struct {
    badge_state_t state;
    uint32_t invitation;
    bool has_peer_card; /* 课堂只有一位同桌；重复邀请不重复收藏。 */
} badge_exchange_t;

void badge_exchange_init(badge_exchange_t *exchange);
void badge_apply(badge_exchange_t *exchange, badge_event_t event, uint32_t invitation);
const char *badge_state_name(badge_state_t state);
#endif
