/**
 * @file
 * @brief PH3 模组引脚映射与 WS53 外设实现。
 * @ingroup board
 */
#include "board_io.h"
#include "pinctrl.h"
#include "gpio.h"
#include "i2c.h"
#include "spi.h"
#include "tcxo.h"

/* U301 引脚按模组名选 SDK 枚举。MGPIO11 通过 AGPIO7 的别名访问。 */
static const pin_t buttons[KEY_COUNT] = {
    S_MGPIO0, S_MGPIO1, S_MGPIO2, S_MGPIO5, S_MGPIO6, S_AGPIO3, S_AGPIO4
};
static const pin_t epd_lines[] = { S_AGPIO5, S_MGPIO13, S_MGPIO10, S_MGPIO12 };
static const pin_t leds[] = { S_MGPIO17, S_MGPIO18, S_MGPIO19 };
static bool accessory_on, gauge_bus_ready;

static void level(pin_t pin, bool high)
{
    (void)uapi_gpio_set_val(pin, high ? GPIO_LEVEL_HIGH : GPIO_LEVEL_LOW);
}

static bool output(pin_t pin, bool high)
{
    return uapi_pin_set_mode(pin, PIN_MODE_0) == 0 &&
           uapi_gpio_set_val(pin, high ? GPIO_LEVEL_HIGH : GPIO_LEVEL_LOW) == 0 &&
           uapi_gpio_set_dir(pin, GPIO_DIRECTION_OUTPUT) == 0;
}

static bool input(pin_t pin, pin_pull_t pull)
{
    return uapi_pin_set_mode(pin, PIN_MODE_0) == 0 &&
           uapi_pin_set_pull(pin, pull) == 0 &&
           uapi_gpio_set_dir(pin, GPIO_DIRECTION_INPUT) == 0;
}

bool board_init(void)
{
    uapi_gpio_init();
    /* 启动先关两个负载开关，全部驱动线默认低。 */
    bool ok = output(epd_lines[EPD_POWER], false);
    ok &= output(S_MGPIO20, false);
    ok &= output(S_MGPIO3, false);
    ok &= output(S_MGPIO4, false);
    for (unsigned i = EPD_RESET; i <= EPD_DC; ++i) ok &= output(epd_lines[i], false);
    for (unsigned i = 0; i < 3; ++i) ok &= output(leds[i], true);
    for (unsigned i = 0; i < KEY_COUNT; ++i) ok &= input(buttons[i], PIN_PULL_UP);
    ok &= input(S_MGPIO11, PIN_PULL_NONE);
    ok &= input(S_MGPIO16, PIN_PULL_NONE);
    /* 附件区域在 20 板版本留空，避免悬空 FAULT 输入。 */
    ok &= input(S_MGPIO7, PIN_PULL_UP);
    ok &= input(S_MGPIO21, PIN_PULL_NONE);
    ok &= input(S_MGPIO22, PIN_PULL_NONE);
    gauge_bus_ready = uapi_pin_set_mode(S_MGPIO8, PIN_MODE_3) == 0 &&
                      uapi_pin_set_mode(S_MGPIO9, PIN_MODE_3) == 0 &&
                      uapi_i2c_master_init(I2C_BUS_1, 100000, 0) == 0;
    return ok;
}

uint8_t board_raw_keys(void)
{
    uint8_t bits = 0;
    for (unsigned i = 0; i < KEY_COUNT; ++i) {
        if (uapi_gpio_get_val(buttons[i]) == GPIO_LEVEL_LOW) bits |= (uint8_t)(1U << i);
    }
    return bits;
}

void board_rgb(unsigned rgb)
{
    for (unsigned i = 0; i < 3; ++i) level(leds[i], !(rgb & (4U >> i)));
}

bool board_accessory_fault(void) { return uapi_gpio_get_val(S_MGPIO7) == GPIO_LEVEL_LOW; }
bool board_battery_alert(void) { return uapi_gpio_get_val(S_MGPIO16) == GPIO_LEVEL_LOW; }
bool board_accessory(bool on)
{
    if (!on || board_accessory_fault()) {
        if (accessory_on) {
            (void)input(S_MGPIO21, PIN_PULL_NONE);
            (void)input(S_MGPIO22, PIN_PULL_NONE);
        }
        accessory_on = false;
    } else {
        accessory_on = true;
    }
    level(S_MGPIO20, accessory_on);
    return accessory_on;
}

bool board_sao(unsigned line, bool *high)
{
    if (!accessory_on || line > 1 || !high) return false;
    *high = uapi_gpio_get_val(line == 0 ? S_MGPIO21 : S_MGPIO22) == GPIO_LEVEL_HIGH;
    return true;
}

bool board_sao_drive(unsigned line, bool drive, bool high)
{
    if (!accessory_on || board_accessory_fault() || line > 1) return false;
    pin_t pin = line == 0 ? S_MGPIO21 : S_MGPIO22;
    return drive ? output(pin, high) : input(pin, PIN_PULL_NONE);
}

bool board_ext_transfer(uint8_t address, uint8_t *send, unsigned nsend,
                        uint8_t *receive, unsigned nreceive)
{
    if (!gauge_bus_ready || !accessory_on || board_accessory_fault() || address < 8 ||
        address > 0x77 || address == 0x62 || (!nsend && !nreceive) ||
        (nsend && !send) || (nreceive && !receive)) return false;
    i2c_data_t op = {.send_buf = send, .send_len = nsend, .receive_buf = receive, .receive_len = nreceive};
    if (!nsend) return uapi_i2c_master_read(I2C_BUS_1, address, &op) == 0;
    if (!nreceive) return uapi_i2c_master_write(I2C_BUS_1, address, &op) == 0;
    return uapi_i2c_master_writeread(I2C_BUS_1, address, &op) == 0;
}

/* MGPIO3/4 复用 SPI0 时钟和 TX。保留片选 GPIO，避免占用按键所在的 CS/RX。 */
static bool spi_ready;

static bool epd_spi_start(void)
{
    spi_attr_t attr = {
        .slave_num = 1, .bus_clk = SPI_CLK_FREQ, .freq_mhz = 8,
        .frame_format = SPI_CFG_FRAME_FORMAT_MOTOROLA_SPI,
        .spi_frame_format = HAL_SPI_FRAME_FORMAT_STANDARD,
        .frame_size = HAL_SPI_FRAME_SIZE_8, .tmod = HAL_SPI_TRANS_MODE_TX
    };
    spi_extra_attr_t extra = {0};
    return uapi_spi_init(SPI_BUS_0, &attr, &extra) == 0 &&
           uapi_pin_set_mode(S_MGPIO3, PIN_MODE_2) == 0 &&
           uapi_pin_set_mode(S_MGPIO4, PIN_MODE_2) == 0;
}

void board_epd_line(enum epd_line line, bool high)
{
    if (line == EPD_POWER && high) spi_ready = epd_spi_start();
    level(epd_lines[line], high);
    if (line == EPD_POWER && !high) {
        /* 切回初始化时的低电平，休眠期间关 SPI0 时钟。 */
        (void)output(S_MGPIO3, false);
        (void)output(S_MGPIO4, false);
        (void)uapi_spi_deinit(SPI_BUS_0);
        spi_ready = false;
    }
}

bool board_epd_busy(void) { return uapi_gpio_get_val(S_MGPIO11) == GPIO_LEVEL_HIGH; }

uint64_t board_epd_us(void) { return uapi_tcxo_get_us(); }

bool board_epd_bytes(const uint8_t *data, unsigned count)
{
    if (!spi_ready) return false;
    /* SDK 轮询写会锁中断。每段最多 32 字节，段间保持 CS 有效。 */
    enum { SEGMENT = 32, POLL_LIMIT = 10000 };
    while (count) {
        unsigned n = count < SEGMENT ? count : SEGMENT;
        spi_xfer_data_t tx = {.tx_buff = (uint8_t *)data, .tx_bytes = n};
        if (uapi_spi_master_write(SPI_BUS_0, &tx, POLL_LIMIT) != 0) return false;
        data += n;
        count -= n;
    }
    return true;
}

bool board_i2c_read(uint8_t reg, uint8_t *dst, unsigned count)
{
    i2c_data_t op = { .send_buf = &reg, .send_len = 1, .receive_buf = dst, .receive_len = count };
    return gauge_bus_ready && uapi_i2c_master_writeread(I2C_BUS_1, 0x62, &op) == 0;
}

bool board_i2c_write(uint8_t reg, uint8_t value)
{
    uint8_t bytes[] = {reg, value};
    i2c_data_t op = { .send_buf = bytes, .send_len = sizeof(bytes) };
    return gauge_bus_ready && uapi_i2c_master_write(I2C_BUS_1, 0x62, &op) == 0;
}
