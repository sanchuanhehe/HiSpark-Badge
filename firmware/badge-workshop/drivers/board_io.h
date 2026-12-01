#ifndef WORKSHOP_BOARD_IO_H
#define WORKSHOP_BOARD_IO_H
#include <stdbool.h>
#include <stdint.h>
enum badge_key { KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_CENTER, KEY_A, KEY_B, KEY_COUNT };
enum epd_line { EPD_POWER, EPD_RESET, EPD_SELECT, EPD_DC };
bool board_init(void);
uint8_t board_raw_keys(void);
uint8_t keys_pressed(uint8_t raw);
void board_rgb(unsigned rgb);
bool board_accessory(bool on);
bool board_accessory_fault(void);
bool board_battery_alert(void);
bool board_sao(unsigned line, bool *high);
bool board_sao_drive(unsigned line, bool output, bool high);
bool board_ext_transfer(uint8_t address, uint8_t *send, unsigned nsend, uint8_t *receive, unsigned nreceive);
void board_epd_line(enum epd_line line, bool high);
bool board_epd_busy(void);
void board_epd_bytes(const uint8_t *data, unsigned count);
bool board_i2c_read(uint8_t reg, uint8_t *dst, unsigned count);
bool board_i2c_write(uint8_t reg, uint8_t value);
#endif
