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
    EPD_SHOWN,                   /**< 已确认 BUSY 拉高并释放，短时连刷可暂缓断电。 */
    EPD_SPI_ERROR,               /**< SPI 初始化或写入失败，已断电并丢弃底图。 */
    EPD_TIMEOUT_RESET_HIGH,      /**< 硬复位释放后仍忙。 */
    EPD_TIMEOUT_SOFT_RESET,      /**< 软件复位未结束。 */
    EPD_TIMEOUT_LOAD_OTP,        /**< 默认波形加载未结束。 */
    EPD_TIMEOUT_REFRESH_ASSERT,  /**< 触发刷新后未采到高电平。 */
    EPD_TIMEOUT_REFRESH_RELEASE, /**< 已采到高电平，未等到释放。 */
    EPD_TIMEOUT_PARTIAL_LUT,     /**< 局刷波形写入后仍忙。 */
    EPD_TIMEOUT_PARTIAL_POWER,   /**< 局刷电源启动后仍忙。 */
    EPD_TIMEOUT_DISCHARGE        /**< 模拟电源关闭命令未完成。 */
};

/** @brief 单次连刷的波形来源。整刷和日常局刷始终使用默认策略。 */
enum epd_wave {
    EPD_STANDARD, /**< 微雪 V2 参考表。 */
    EPD_OTP2,     /**< 控制器内置模式 2，仅加载，不编程。 */
    EPD_PULSE9    /**< 实验短脉冲，每次启动最多一次会话。 */
};

/** @brief 按用途选择的调度策略，独立于波形来源和窗口大小。 */
enum epd_profile {
    EPD_QUALITY,    /**< 标准整刷，唯一可清零累计计数的模式。 */
    EPD_CLEAN_FAST, /**< 仅限实验的整页清理候选，完成后仍需标准整刷。 */
    EPD_FAST,       /**< 单次差分，范围按实际窗口代价决定。 */
    EPD_TURBO       /**< 短时连续交互，默认仅复用标准局刷初始化。 */
};

/**
 * @brief 串口诊断用的策略名称。
 * @param[in] profile 调度策略枚举。
 * @return 静态名称，无法识别的值返回 unknown。
 */
const char *epd_profile_name(enum epd_profile profile);

/**
 * @brief 标记实际界面操作时间，后台列表更新不作为按键。
 * @param[in] now 操作发生时的单调时钟毫秒值，在界面提交后调用。
 */
void epd_input(uint64_t now);

/**
 * @brief 仅在实验构建中申请下一次软清理使用候选表。默认拒绝。
 * @param[in] now 当前单调时钟毫秒值。
 * @return 仅申请被接受时为 true，实际执行前可因新输入而取消。
 */
bool epd_clean_trial(uint64_t now);

/** @brief 当前刷新窗口，使用预览方向，横向扩展到整字节。 */
typedef struct {
    enum epd_profile profile; /**< 本次调度的实际策略。 */
    bool partial;    /**< true 表示局刷。 */
    unsigned x;      /**< 左边界，单位为像素。 */
    unsigned y;      /**< 上边界，单位为像素。 */
    unsigned width;  /**< 宽度，单位为像素。 */
    unsigned height; /**< 高度，单位为像素。 */
    unsigned count;  /**< 连续成功局刷次数，整刷成功后归零。 */
    unsigned setup_ms; /**< 从开电到首次选择底图 RAM。 */
    unsigned base_ms;  /**< 双 RAM 恢复到最后一个底图块，含任务调度。 */
    unsigned start_ms; /**< 底图后至刷新触发，含波形、升压和局刷窗口。 */
    unsigned busy_ms;  /**< 刷新触发至检测到 BUSY 释放，含轮询误差。 */
    unsigned ready_ms; /**< 上电到检测到刷新 BUSY 释放，未计后续休眠。 */
    unsigned total_ms; /**< 开始至提交，不含排队。连刷在 BUSY 释放时提交。 */
    unsigned queue_ms; /**< 最新画面从进入驱动到上电的时间。 */
    unsigned spi_us;   /**< 所有同步写调用的累计耗时，含驱动开销。 */
    unsigned bytes;    /**< 总线发送字节数，含命令和数据。 */
    unsigned compare_bytes; /**< 按脏位与已显示图比较的候选字节数。 */
    unsigned copy_bytes; /**< 同步发送快照的实际图像字节数，不含 SPI。 */
    unsigned windows;  /**< 局刷窗口数量。 */
    unsigned pixels;   /**< 本次局刷窗口面积之和，单位像素。 */
    bool warm;         /**< 沿用本轮局刷初始化，双 RAM 全幅写入。 */
    enum epd_wave wave; /**< 本次实际使用的波形。 */
    bool fast;         /**< 自动或显式使用局刷波形更新全幅。 */
} epd_refresh_t;

/** @brief 屏幕调度状态及本次开机后的统计。 */
typedef struct {
    unsigned full; /**< 整刷成功次数。 */
    unsigned partial; /**< 局刷成功次数，含全幅差分。 */
    unsigned errors; /**< 失败次数。 */
    unsigned merged; /**< 替换已有待显示请求的次数。 */
    unsigned skipped; /**< 相同画面跳过次数。 */
    unsigned area; /**< 上次清屏以来的累计局刷像素面积。 */
    const char *wait_reason; /**< 调度阶段或阻塞原因，静态字符串。 */
    unsigned wait_ms; /**< 断电排队期间距最早可执行时间，单位毫秒。 */
    enum epd_wave wave; /**< 当前允许的连刷波形。 */
    bool burst; /**< 已允许短时连刷。 */
    bool rail; /**< 屏幕供电控制输出已打开。 */
    bool pending; /**< 有新页或空闲清理排队。 */
    bool blocked; /**< 温度保护中。 */
    bool retry; /**< 已安排一次重试或正在重试。 */
    bool stopped; /**< 重试耗尽，等待新请求。 */
    enum epd_result last_error; /**< 最近一次失败原因，未发生时为 EPD_IDLE。 */
} epd_stats_t;

/**
 * @brief 查询调度状态。等待期间不会打开屏幕电源。
 * @param[in] now 当前单调毫秒时间。
 * @return 状态及计数副本。
 */
epd_stats_t epd_stats(uint64_t now);

/**
 * @brief 输入外部测得的面板环境温度，只影响后续刷新。
 * @param[in] known 是否有有效读数。false 恢复默认室内策略。
 * @param[in] celsius 摄氏整度。超出 0 至 50 时禁止新上电。
 */
void epd_temperature(bool known, int celsius);

/**
 * @brief 显式开启一次短时连刷，超时或清屏到期自动结束。
 * @param[in] enable 关闭请求不打断已发起的波形。
 * @param[in] now 单调时钟毫秒值。
 * @return 请求是否接受，连刷仅在已有底图且限频已结束时允许开启。
 */
bool epd_burst(bool enable, uint64_t now);

/**
 * @brief 仅在刚完成普通整刷、无请求且冷却结束时启动一次对照测试。
 * @param[in] wave 屏内模式 2 或九周期脉冲。
 * @param[in] now 单调时钟毫秒值。
 * @return 成功允许一轮测试时为 true。
 */
bool epd_trial(enum epd_wave wave, uint64_t now);

/** @brief 申请一次全幅差分刷新。无底图、清屏到期或非室温时回退普通整刷。 */
void epd_fast_frame(void);

/**
 * @brief 判断下一步是否可立即写入一块屏幕数据。
 * @return 仅在写底图或窗口时为 true，等待 BUSY 和电源时序时为 false。
 */
bool epd_transfer_pending(void);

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
/**
 * @brief 判断下一次 LVGL 刷新能否只更新变化区域。
 * @return 待显示页完全由 LVGL 持有且未在绘制时为 true。
 */
bool epd_ui_current(void);

/** @brief 当前请求是否为对方名片，包含排队中或与本机像素相同的页面。 */
bool epd_peer_current(void);

/**
 * @brief 把 I1 分块直写待显示页。切页后按行连续覆盖一整页，再允许增量绘制。
 * @param[in] x 逻辑横坐标，8 的倍数。
 * @param[in] y 逻辑纵坐标，顶行为零。
 * @param[in] width 像素宽度，8 的倍数。
 * @param[in] height 行数。
 * @param[in] pixels 已跳过调色板的 MSB 优先字节，白为 1。
 * @param[in] stride 实际源行跨度，含填充。
 * @param[in] last 同一轮的最后一块。只有该块才提交刷新请求。
 * @return 分块已复制时返回 true。
 */
bool epd_ui_block(unsigned x, unsigned y, unsigned width, unsigned height,
                  const uint8_t *pixels, unsigned stride, bool last);
#endif
