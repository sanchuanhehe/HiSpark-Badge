#ifndef WORKSHOP_EPD_H
#define WORKSHOP_EPD_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
enum epd_page { PAGE_CARD, PAGE_WHITE, PAGE_BLACK, PAGE_PEER };
enum epd_result {
    EPD_IDLE, EPD_RUNNING, EPD_SHOWN,
    EPD_TIMEOUT_RESET_HIGH, EPD_TIMEOUT_SOFT_RESET, EPD_TIMEOUT_LOAD_OTP,
    EPD_TIMEOUT_REFRESH_ASSERT, EPD_TIMEOUT_REFRESH_RELEASE,
    EPD_TIMEOUT_PARTIAL_LUT, EPD_TIMEOUT_PARTIAL_POWER
};
/* 与 epd_tick 在同一面板任务调用。坐标从预览左上角起，按行 MSB 优先，
 * 每行末尾补齐到字节。成功仅表示已合成到待显示页。 */
bool epd_patch(unsigned x, unsigned y, unsigned width, unsigned height,
               const uint8_t *pixels, size_t length);
void epd_force_full(void);
typedef struct {
    bool partial;
    unsigned x, y, width, height, count;
} epd_refresh_t;
/* 在 EPD_SHOWN 或超时时读取本次刷新窗口。 */
epd_refresh_t epd_refresh_info(void);
/* 超时返回断电前的采样诊断，正常状态返回 NULL。 */
const char *epd_timeout_detail(enum epd_result result);
void epd_save_peer(const uint8_t pixels[5000]);
void epd_request(enum epd_page page);
enum epd_result epd_tick(uint64_t now_ms);
#endif
