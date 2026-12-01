#ifndef BADGE_RADIO_SDK_H
#define BADGE_RADIO_SDK_H
#include "card_transfer.h"
/* 课堂只用三种配对状态。SDK 类型和回调指针止于 radio_sdk.c。 */
typedef struct { uint8_t type, addr[6]; } badge_address_t;
enum badge_pair_state { BADGE_UNPAIRED, BADGE_PAIRING, BADGE_PAIRED };
enum radio_event_kind { R_ENABLED, R_SERVICE, R_ADVERT, R_ADVERT_OFF, R_SCAN_ON, R_SCAN_OFF, R_FOUND,
    R_CONNECTED, R_LOST, R_PAIRED, R_MTU, R_SERVICE_RANGE, R_SERVICES_DONE, R_PROPERTY, R_DISCOVERED, R_READ, R_WRITTEN,
    R_SERVER_READ, R_SERVER_WRITE };
typedef struct {
    enum radio_event_kind kind;
    uint32_t status;
    badge_address_t addr;
    uint16_t conn, handle, argument;
    card_frame_t frame;
} radio_event_t;

void radio_enqueue(const radio_event_t *e);
bool radio_sdk_enable(void);
bool radio_sdk_service(void);
bool radio_sdk_advertise(void);
bool radio_sdk_scan(void);
bool radio_sdk_discover(uint16_t conn);
bool radio_sdk_find_property(uint16_t conn, uint16_t start, uint16_t end);
bool radio_sdk_mtu(uint16_t conn);
bool radio_sdk_read(uint16_t conn, uint16_t handle);
bool radio_sdk_write(uint16_t conn, uint16_t handle, card_frame_t *frame);
bool radio_sdk_reply(const radio_event_t *e, bool ok, card_frame_t *frame);
bool radio_sdk_connect(const badge_address_t *addr);
bool radio_sdk_pair(const badge_address_t *addr);
void radio_sdk_disconnect(const badge_address_t *addr);
void radio_sdk_stop_advertising(void);
bool radio_sdk_stop_scan(void);
extern badge_address_t radio_address;
#endif
