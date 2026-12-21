/**
 * @file
 * @brief 读取 CW2015 寄存器并转换电压、电量和告警位。
 * @ingroup peripherals
 */
#include "gauge.h"
#include "board_io.h"

bool gauge_wake(void)
{
    uint8_t mode;
    if (!board_i2c_read(0x0A, &mode, 1)) return false;
    return (mode & 0xC0) != 0xC0 || board_i2c_write(0x0A, mode & 0x3F);
}

bool gauge_read(gauge_sample_t *sample)
{
    uint8_t bytes[6], config;
    if (!sample || !board_i2c_read(0x02, bytes, sizeof(bytes)) ||
        !board_i2c_read(0x08, &config, 1)) return false;
    uint32_t raw = ((bytes[0] & 0x3FU) << 8) | bytes[1];
    uint16_t soc = (uint16_t)((bytes[2] << 8) | bytes[3]);
    if (soc > 100U * 256U + 255U) return false;
    *sample = (gauge_sample_t){ .millivolts = (uint16_t)((raw * 305U + 500U) / 1000U),
        .soc_256 = soc, .alert = (bytes[4] & 0x80) != 0 || board_battery_alert(),
        .profile_loaded = (config & 2) != 0 };
    return true;
}

int gauge_percent(const gauge_sample_t *sample)
{
    /* 排除上电全零和单节电池量程外的读数。电压不能证明电池在位。 */
    if (!sample || sample->millivolts < 2500 || sample->millivolts > 4500 ||
        sample->soc_256 / 256U > 100U) return -1;
    return (int)(sample->soc_256 / 256U);
}

bool gauge_clear_alert(void)
{
    uint8_t high;
    return board_i2c_read(0x06, &high, 1) && board_i2c_write(0x06, high & 0x7F);
}
