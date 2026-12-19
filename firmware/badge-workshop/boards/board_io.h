/**
 * @file
 * @brief 板级 GPIO、硬件 SPI 与 I²C 接口。
 * @ingroup board
 * @note 板型在 hispark_badge/io.c 实现，主机测试按需替换。
 */
#ifndef WORKSHOP_BOARD_IO_H
#define WORKSHOP_BOARD_IO_H
#include <stdbool.h>
#include <stdint.h>
/** @brief 按键掩码位号，按下对应 1U 左移该位号。 */
enum badge_key { KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_CENTER, KEY_A, KEY_B, KEY_COUNT };
/** @brief 驱动直接控制的电子纸信号线，片选和复位低有效。 */
enum epd_line { EPD_POWER, EPD_RESET, EPD_SELECT, EPD_DC };
/**
 * @brief 初始化 GPIO，将屏幕和附件置于断电状态并尝试初始化 I²C1。
 * @return 必需 GPIO 配置是否成功。电量计总线可用性单独由读写结果判断。
 */
bool board_init(void);
/**
 * @brief 读取七键原始状态。
 * @return 按下的位为 1，应用通过 keys_pressed() 去抖。
 */
uint8_t board_raw_keys(void);
/**
 * @brief 驱动 D601 共阳灯，自动转换为低有效输出。
 * @param[in] rgb 红、绿、蓝分别占位 2、1、0，传 0 熄灭。
 */
void board_rgb(unsigned rgb);
/**
 * @brief 控制选装附件电源。关闭时释放 SAO 引脚。
 * @param[in] on 请求上电为 true。
 * @return 请求的状态是否实现。故障时拒绝开启。
 */
bool board_accessory(bool on);
/**
 * @brief 检查附件开关的故障信号。
 * @return 仅附件开启且故障脚为低时为 true。
 */
bool board_accessory_fault(void);
/**
 * @brief 采样电量计 ALRT 引脚。
 * @return 低电平告警时为 true。
 */
bool board_battery_alert(void);
/**
 * @brief 读取已上电附件的数字引脚。
 * @param[in] line 引脚索引 0 或 1。
 * @param[out] high 成功时写入电平。
 * @return 参数有效且附件已开启时为 true。
 */
bool board_sao(unsigned line, bool *high);
/**
 * @brief 切换附件引脚方向。
 * @param[in] line 引脚索引 0 或 1。
 * @param[in] output 为 true 时配置输出，否则切为输入。
 * @param[in] high 输出初始电平，输入时忽略。
 * @return 附件已打开且配置成功时为 true。
 */
bool board_sao_drive(unsigned line, bool output, bool high);
/**
 * @brief 向附件发起一次写、读或先写后读。
 * @param[in] address 七位地址，范围 0x08 到 0x77，排除电量计 0x62。
 * @param[in] send 发送缓冲区，无发送时可为 NULL。
 * @param[in] nsend 发送字节数，最多 32。
 * @param[out] receive 接收缓冲区，无接收时可为 NULL。
 * @param[in] nreceive 接收字节数，最多 32。
 * @return 至少一个方向非空，参数有效且总线事务成功时为 true。
 */
bool board_ext_transfer(uint8_t address, uint8_t *send, unsigned nsend, uint8_t *receive, unsigned nreceive);
/**
 * @brief 直接设置面板控制线。
 * @param[in] line 目标控制线。
 * @param[in] high 物理高电平为 true。
 */
void board_epd_line(enum epd_line line, bool high);
/**
 * @brief 读取 SSD1681 的 BUSY 信号。
 * @return 高电平表示忙。
 */
bool board_epd_busy(void);
/**
 * @brief 读取板级单调时钟，与 epd_tick 的时间戳同源。
 * @return 当前微秒数，用于排队和 SPI 计时。
 */
uint64_t board_epd_us(void);
/**
 * @brief 同步发送 SPI 模式 0 数据，最高位先发。
 * @param[in] data 只读字节序列。
 * @param[in] count 字节数。
 * @pre 调用方已设置 DC 并拉低片选。
 * @return 全部发送成功为 true，失败后必须结束本轮刷新。
 */
bool board_epd_bytes(const uint8_t *data, unsigned count);
/**
 * @brief 从固定地址 0x62 的电量计读取连续寄存器。
 * @param[in] reg 起始寄存器。
 * @param[out] dst 容量至少为 count 字节。
 * @param[in] count 读取字节数。
 * @return 总线就绪且读取成功时为 true。
 */
bool board_i2c_read(uint8_t reg, uint8_t *dst, unsigned count);
/**
 * @brief 写入电量计的单个寄存器。
 * @param[in] reg 寄存器地址。
 * @param[in] value 要写入的字节。
 * @return 总线就绪且写入成功时为 true。
 */
bool board_i2c_write(uint8_t reg, uint8_t value);
#endif
