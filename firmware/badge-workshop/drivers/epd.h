#ifndef WORKSHOP_EPD_H
#define WORKSHOP_EPD_H
#include <stdint.h>
enum epd_page { PAGE_CARD, PAGE_WHITE, PAGE_BLACK, PAGE_PEER };
enum epd_result {
    EPD_IDLE, EPD_RUNNING, EPD_SHOWN,
    EPD_TIMEOUT_RESET_HIGH, EPD_TIMEOUT_SOFT_RESET, EPD_TIMEOUT_LOAD_OTP,
    EPD_TIMEOUT_REFRESH_ASSERT, EPD_TIMEOUT_REFRESH_RELEASE
};
/* 超时返回断电前的采样诊断，正常状态返回 NULL。 */
const char *epd_timeout_detail(enum epd_result result);
void epd_save_peer(const uint8_t pixels[5000]);
void epd_request(enum epd_page page);
enum epd_result epd_tick(uint64_t now_ms);
#endif
