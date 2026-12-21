/**
 * @file
 * @brief CW2015 电压、电量和告警采样。
 * @ingroup peripherals
 */
#ifndef WORKSHOP_GAUGE_H
#define WORKSHOP_GAUGE_H
#include <stdbool.h>
#include <stdint.h>

/** @brief 一次成功读取的电量计快照。 */
typedef struct {
    uint16_t millivolts; /**< 电池电压，单位 mV。 */
    uint16_t soc_256;    /**< 电量百分数乘以 256，整数百分比取该值除以 256。 */
    bool alert;          /**< 寄存器告警或板上低有效 ALRT 信号。 */
    bool profile_loaded; /**< CONFIG 中的配置标志，不能据此确认电芯参数匹配。 */
} gauge_sample_t;

/**
 * @brief 退出睡眠并保留其余模式位。
 * @return 已唤醒或本来就在工作时返回 true，I²C 失败返回 false。
 */
bool gauge_wake(void);

/**
 * @brief 读取电量并转换单位，失败时保留原有输出。
 * @param[out] sample 调用方提供的非空结果缓冲区。
 * @return 读取成功且 SOC 整数部分不超过 100 时返回 true。
 */
bool gauge_read(gauge_sample_t *sample);

/** @brief 返回单节电池的估算百分数。无读数或电压不可信时返回 -1。 */
int gauge_percent(const gauge_sample_t *sample);

/**
 * @brief 读改写告警锁存位，保留剩余时间的高位。
 * @return 两次 I²C 操作均成功时返回 true。
 */
bool gauge_clear_alert(void);
#endif
