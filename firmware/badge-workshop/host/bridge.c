#include "card.h"
#include "exchange.h"
#include "board.h"
#include <string.h>

static badge_exchange_t session;
typedef struct { const char *name; badge_event_t event; } binding_t;
static const binding_t bindings[] = {
    {"invite", INVITE}, {"write_ok", WRITE_OK}, {"accept", ACCEPT},
    {"decline", DECLINE}, {"cancel", CANCEL}, {"timeout", TIMEOUT}
};

void demo_reset(void) { badge_exchange_init(&session); }
const char *demo_state(void) { return badge_state_name(session.state); }
uint32_t demo_id(void) { return session.invitation; }
int demo_cards(void) { return session.has_peer_card ? 1 : 0; }
int demo_width(void) { return BADGE_SCREEN_WIDTH; }
int demo_height(void) { return BADGE_SCREEN_HEIGHT; }
const char *demo_name(void) { return badge_name; }
const char *demo_tag(void) { return badge_tag; }
const char *demo_topic(void) { return badge_topic; }
const char *demo_icon(int row) { return row >= 0 && row < 7 ? badge_icon[row] : ""; }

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
