/**
 * @file
 * @brief 隔离 WS53 SLE 和 SSAP 类型及回调生命周期。
 * @ingroup wireless
 * @note 异步请求返回 true 表示 SDK 已受理。最终状态由 radio_tick() 消费对应回调事件后决定。
 */
#ifndef BADGE_RADIO_SDK_H
#define BADGE_RADIO_SDK_H
#include "card_transfer.h"
/** @brief 同一设备的比较同时使用地址类型和六个地址字节。 */
typedef struct {
    uint8_t type;    /**< SDK 地址类型。 */
    uint8_t addr[6]; /**< 按 SDK 原始字节顺序保存的地址。 */
} badge_address_t;
/** @brief 本程序区分的配对状态。 */
enum badge_pair_state { BADGE_UNPAIRED, BADGE_PAIRING, BADGE_PAIRED };
/** @brief 由 SDK 回调投递给面板任务的事件类别。 */
enum radio_event_kind { R_ENABLED, R_SERVICE, R_ADVERT, R_ADVERT_OFF, R_SCAN_ON, R_SCAN_OFF, R_FOUND,
    R_CONNECTED, R_LOST, R_PAIRED, R_MTU, R_SERVICE_RANGE, R_SERVICES_DONE, R_PROPERTY, R_DISCOVERED, R_READ, R_WRITTEN,
    R_SERVER_READ, R_SERVER_WRITE, R_PRESENCE };
/** @brief 可按值复制的事件，不保留 SDK 回调中的临时指针。 */
typedef struct {
    enum radio_event_kind kind; /**< 事件种类。 */
    uint32_t status; /**< 回调状态，0 表示成功。 */
    badge_address_t addr; /**< 发现或连接事件中的对端地址。 */
    uint16_t conn;     /**< 本轮连接编号。 */
    uint16_t handle;   /**< 属性句柄或服务起始句柄。 */
    uint16_t argument; /**< 随事件表示 MTU、配对状态、结束句柄、属性句柄或请求号。 */
    card_frame_t frame; /**< 读完成或服务端写入的数据副本。 */
} radio_event_t;

/**
 * @brief WS53 3602c850a69e 的单客户端兼容规则。
 * @note 实板注册返回 1，MTU 和发现回调却返回 0。只用于 SSAP 客户端，
 *       仍由 radio.c 校验连接、阶段和句柄。若引入第二个客户端须重新区分归属。
 */
static inline bool radio_client_matches(uint8_t registered, uint8_t callback)
{
    return callback == registered || callback == 0;
}

/**
 * @brief 把 SDK 事件复制到有界队列。
 * @param[in] e 事件数据，只需在调用期间有效。
 * @note 队列满时标记扫描结果截断。其他事件丢失时由任务中止当前操作。
 */
void radio_enqueue(const radio_event_t *e);
/**
 * @brief 注册使能回调并启用 SLE。
 * @return 两个调用均成功时为 true。
 */
bool radio_sdk_enable(void);
/**
 * @brief 检查本机地址并注册客户端、服务端和名片读写属性。
 * @return 地址可用且服务启动请求被受理时为 true。
 */
bool radio_sdk_service(void);
/**
 * @brief 发布工作坊标识，允许对端发现并连接。
 * @return 广播参数、载荷和启动请求均成功时为 true。
 */
bool radio_sdk_advertise(void);
/**
 * @brief 附近扫描保留重复报告，邀请扫描开启去重。
 * @param nearby 为 true 时扫描附近状态。
 * @return 扫描请求是否受理。
 */
bool radio_sdk_scan(bool nearby);
/** @brief 从任务上下文报告本次启动以来的扫描回调计数。 */
void radio_sdk_scan_report(void);
/** @brief 不可连接、不可查询的状态广播，复用名片广播句柄。
 * @param state 交流状态。
 * @return 请求是否受理。
 */
bool radio_sdk_share(uint8_t state);
/**
 * @brief 按名片服务 UUID 查找主服务。
 * @param[in] conn 当前连接编号。
 * @return 查找请求是否受理。
 */
bool radio_sdk_discover(uint16_t conn);
/**
 * @brief 在已确认的服务内查找属性。
 * @param[in] conn 连接编号。
 * @param[in] start 起始句柄，含边界。
 * @param[in] end 结束句柄，含边界。
 * @return 查找请求是否受理。
 */
bool radio_sdk_find_property(uint16_t conn, uint16_t start, uint16_t end);
/**
 * @brief 发起 SSAP MTU 协商。
 * @param[in] conn 连接编号。
 * @return 协商请求是否受理。
 */
bool radio_sdk_mtu(uint16_t conn);
/**
 * @brief 请求读取对端名片属性值。
 * @param[in] conn 连接编号。
 * @param[in] handle 对端属性句柄。
 * @return 读请求是否受理。
 */
bool radio_sdk_read(uint16_t conn, uint16_t handle);
/**
 * @brief 提交带确认的属性写请求。
 * @param[in] conn 连接编号。
 * @param[in] handle 对端属性句柄。
 * @param[in] frame 待发送帧，会话在写确认前保留此对象。
 * @return 写请求是否受理。
 */
bool radio_sdk_write(uint16_t conn, uint16_t handle, card_frame_t *frame);
/**
 * @brief 回应服务端读写请求。
 * @param[in] e 原请求事件，提供连接编号和请求号。
 * @param[in] ok 协议层是否接受请求。
 * @param[in] frame 读响应内容，写确认时可为 NULL。
 * @return SDK 是否接受响应。
 */
bool radio_sdk_reply(const radio_event_t *e, bool ok, card_frame_t *frame);
/**
 * @brief 连接已选定的对端。
 * @param[in] addr 目标地址。
 * @return 连接请求是否受理。
 */
bool radio_sdk_connect(const badge_address_t *addr);
/**
 * @brief 请求链路配对，仍需单独确认名片邀请。
 * @param[in] addr 对端地址。
 * @return 配对请求是否受理。
 */
bool radio_sdk_pair(const badge_address_t *addr);
/**
 * @brief 请求断开连接，后续等待断链事件或超时。
 * @param[in] addr 对端地址。
 */
void radio_sdk_disconnect(const badge_address_t *addr);
/** @brief 请求停止工作坊广播。
 * @return 请求是否受理。
 */
bool radio_sdk_stop_advertising(void);
/**
 * @brief 停止收集候选设备。
 * @return 停止请求是否受理。
 */
bool radio_sdk_stop_scan(void);
/** @brief 服务初始化期间读取的本机地址。 */
extern badge_address_t radio_address;
#endif
