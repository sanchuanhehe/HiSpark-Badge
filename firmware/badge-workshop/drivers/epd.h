#ifndef WORKSHOP_EPD_H
#define WORKSHOP_EPD_H
#include <stdint.h>
enum epd_page { PAGE_CARD, PAGE_WHITE, PAGE_BLACK };
enum epd_result { EPD_IDLE, EPD_RUNNING, EPD_SHOWN, EPD_TIMEOUT };
void epd_request(enum epd_page page);
enum epd_result epd_tick(uint64_t now_ms);
#endif
