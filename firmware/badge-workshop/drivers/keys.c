/**
 * @file
 * @brief 按位跟踪连续三个样本，过滤抖动和持续按下。
 * @ingroup peripherals
 */
#include "keys.h"

/* 每 10ms 采样；连续三个一致的样本触发一次，长按不连发。 */
uint8_t keys_pressed(uint8_t raw)
{
    static uint8_t previous, older, stable;
    uint8_t pressed = raw & previous & older;
    uint8_t released = (uint8_t)~(raw | previous | older);
    uint8_t edges = pressed & (uint8_t)~stable;
    stable = (stable | pressed) & (uint8_t)~released;
    older = previous;
    previous = raw;
    return edges;
}
