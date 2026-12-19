/**
 * @file
 * @brief 七键按下沿检测，独立于 GPIO 的有效电平。
 * @ingroup peripherals
 */
#ifndef WORKSHOP_KEYS_H
#define WORKSHOP_KEYS_H
#include <stdint.h>

/**
 * @brief 对每个键独立去抖，长按只报告一次。
 * @param[in] raw 板级采样掩码，置位表示按下。
 * @return 本轮新按下的键掩码，可同时有多个键。
 * @note 由同一任务每轮采样一次。按下和释放均需要连续三个相同样本。
 */
uint8_t keys_pressed(uint8_t raw);
#endif
