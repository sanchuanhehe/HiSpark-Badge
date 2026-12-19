/**
 * @file
 * @brief SSD1681 整刷、局刷与 BUSY 超时诊断。
 * @ingroup display
 * @note 接口共享待显示页和传输快照。仅由面板任务串行调用。
 *       AT 回调通过 panel_post() 投递命令。
 */
#ifndef WORKSHOP_EPD_H
#define WORKSHOP_EPD_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @brief 可替换整个待显示页的图像来源。 */
enum epd_page {
    PAGE_CARD,  /**< 编译进固件的个人名片。 */
    PAGE_WHITE, /**< 整刷诊断白页。 */
    PAGE_BLACK, /**< 整刷诊断黑页。 */
    PAGE_PEER   /**< 最近一张完成交换的名片，断电丢失。 */
};

/** @brief 单次轮询结果。所有超时分支都会切断屏幕电源并使底图失效。 */
enum epd_result {
    EPD_IDLE,                    /**< 无变化、无请求或尚在限频期。 */
    EPD_RUNNING,                 /**< 继续定期调用 epd_tick()。 */
    EPD_SHOWN,                   /**< 已观察到 BUSY 高低沿并完成休眠断电。 */
    EPD_TIMEOUT_RESET_HIGH,      /**< 硬复位释放后仍忙。 */
    EPD_TIMEOUT_SOFT_RESET,      /**< 软件复位未结束。 */
    EPD_TIMEOUT_LOAD_OTP,        /**< 默认波形加载未结束。 */
    EPD_TIMEOUT_REFRESH_ASSERT,  /**< 触发刷新后未采到高电平。 */
    EPD_TIMEOUT_REFRESH_RELEASE, /**< 已采到高电平，未等到释放。 */
    EPD_TIMEOUT_PARTIAL_LUT,     /**< 局刷波形写入后仍忙。 */
    EPD_TIMEOUT_PARTIAL_POWER    /**< 局刷电源启动后仍忙。 */
};

/** @brief 当前刷新窗口，使用预览方向，横向扩展到整字节。 */
typedef struct {
    bool partial;    /**< true 表示局刷。 */
    unsigned x;      /**< 左边界，单位为像素。 */
    unsigned y;      /**< 上边界，单位为像素。 */
    unsigned width;  /**< 宽度，单位为像素。 */
    unsigned height; /**< 高度，单位为像素。 */
    unsigned count;  /**< 连续成功局刷次数，整刷成功后归零。 */
} epd_refresh_t;

/**
 * @brief 将矩形合成到待显示页，正在发送的快照保持不变。
 * @pre 先用 epd_request() 或 epd_save_peer() 选页。
 * @param[in] x 预览左上角起算的横坐标，向右增加。
 * @param[in] y 预览左上角起算的纵坐标，向下增加。
 * @param[in] width 非零像素宽度。
 * @param[in] height 非零像素高度。
 * @param[in] pixels 逐行、最高位在前，白为 1。每行末尾补齐到整字节。
 * @param[in] length 必须等于 ((width + 7) / 8) * height 字节。
 * @retval true 已复制像素，可复用源缓冲区。等待 EPD_SHOWN 确认刷新结束。
 * @retval false 尚未选页、空指针、尺寸或长度非法、矩形超出 200×200。
 * @note 新的整页请求会覆盖未显示的修改。调用者无需旋转位图。
 */
bool epd_patch(unsigned x, unsigned y, unsigned width, unsigned height,
               const uint8_t *pixels, size_t length);

/** @brief 排队整刷当前页，保留补丁和最小整刷间隔。未选页时忽略。 */
void epd_force_full(void);

/**
 * @brief 在刷新完成或超时后读取诊断信息。
 * @return 当前窗口与计数的副本。
 */
epd_refresh_t epd_refresh_info(void);

/**
 * @brief 解释断电前的 BUSY 采样。
 * @param[in] result epd_tick() 返回值。
 * @return 静态诊断字符串。非超时结果返回 NULL。
 */
const char *epd_timeout_detail(enum epd_result result);

/**
 * @brief 保存并排队显示已确认的对端名片。
 * @param[in] pixels 5000 字节原始位图，调用期间复制完成。
 */
void epd_save_peer(const uint8_t pixels[5000]);

/**
 * @brief 用完整页面替换待显示内容，忙时保留最新请求。
 * @param[in] page 页面来源。尚未收到对端名片时忽略 PAGE_PEER。
 */
void epd_request(enum epd_page page);

/**
 * @brief 推进上电、写入、触发、等待和断电状态机。
 * @param[in] now 单调毫秒时间戳，由面板任务提供。
 * @return 本轮状态。超时后应按需重新请求，下一次显示使用整刷。
 */
enum epd_result epd_tick(uint64_t now);
#endif
