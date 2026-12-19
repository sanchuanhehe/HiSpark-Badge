/** @file
 * @brief T/XS 20001-2025 §6.5 的固定 TLV 子集，末两字节为胸牌约定。
 * @ingroup wireless
 */
#include "presence.h"
#include <string.h>

const uint8_t badge_service_id[16] = {
    0x83,0x5b,0x8d,0x04,0xaf,0x52,0x4b,0x1a,0xa9,0xdc,0x68,0x69,0x62,0x61,0x64,0x02
};
/* 一般可发现、仅 SLE、自定义服务数据。长度只计内容，不含 T、L。 */
static const uint8_t prefix[] = {0x01,1,1, 0x02,1,2, 0x04,18};
enum { VERSION = 1 };
bool presence_encode(uint8_t out[PRESENCE_SIZE], unsigned state)
{
    if (!out || state >= PRESENCE_OFF) return false;
    memcpy(out, prefix, sizeof(prefix));
    memcpy(out + sizeof(prefix), badge_service_id, sizeof(badge_service_id));
    out[24] = VERSION;
    out[25] = (uint8_t)state;
    return true;
}

bool presence_decode(const uint8_t *in, size_t size, uint8_t *state)
{
    if (!in || !state || size != PRESENCE_SIZE ||
        memcmp(in, prefix, sizeof(prefix)) ||
        memcmp(in + sizeof(prefix), badge_service_id, sizeof(badge_service_id)) ||
        in[24] != VERSION || in[25] >= PRESENCE_OFF) return false;
    *state = in[25];
    return true;
}

static const uint8_t card_name[] = "\x01\x01\x01\x02\x01\x02\x0b\x0e" "HiSpark-Card/1";
static const uint8_t legacy[] = "\x02\x01\x01\x02\x02\x00\x0f\x0b" "HiSpark-Card/1";

void card_ad_encode(uint8_t out[CARD_AD_SIZE])
{
    memcpy(out, card_name, CARD_AD_SIZE);
}

bool card_ad_matches(const uint8_t *in, size_t size)
{
    return in && size == CARD_AD_SIZE &&
           (!memcmp(in, card_name, size) || !memcmp(in, legacy, size));
}
