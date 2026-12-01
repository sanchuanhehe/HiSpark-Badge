#ifndef WORKSHOP_GAUGE_H
#define WORKSHOP_GAUGE_H
#include <stdbool.h>
#include <stdint.h>
typedef struct { uint16_t millivolts, soc_256; bool alert, profile_loaded; } gauge_sample_t;
bool gauge_wake(void);
bool gauge_read(gauge_sample_t *sample);
bool gauge_clear_alert(void);
#endif
