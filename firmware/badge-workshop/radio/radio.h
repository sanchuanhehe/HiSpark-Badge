#ifndef BADGE_RADIO_H
#define BADGE_RADIO_H
#include <stdint.h>
enum radio_command { RADIO_A, RADIO_B, RADIO_RIGHT, RADIO_INVITE, RADIO_LISTEN, RADIO_ACCEPT,
                     RADIO_NEXT, RADIO_STATUS, RADIO_PEER };
void radio_tick(uint64_t now);
void radio_command(enum radio_command command, uint64_t now);
unsigned radio_led(uint64_t now);
#endif
