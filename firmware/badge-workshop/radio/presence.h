/** @file
 * @brief 胸牌设备公开信息和面板只读列表。状态索引与中文菜单一致。
 * @ingroup wireless
 */
#ifndef BADGE_PRESENCE_H
#define BADGE_PRESENCE_H
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

enum { PRESENCE_OFF = 4, PRESENCE_SIZE = 26, PEOPLE_MAX = 24, PEOPLE_ROWS = 5 };
/** @brief 复用 SSAP 名片服务的 128 位标识，按小端字节序存储。 */
extern const uint8_t badge_service_id[16];
/** @brief 生成服务数据。停止分享没有空口状态码。
 * @param[out] out 至少 26 字节的缓冲区。
 * @param[in] state 状态索引 0～3。
 * @return 成功写入时为 true。
 */
bool presence_encode(uint8_t out[PRESENCE_SIZE], unsigned state);
/** @brief 完整匹配本版公开信息，失败时不改写输出。
 * @param[in] in 扫描数据。
 * @param[in] size 实际字节数。
 * @param[out] state 通过校验的状态索引。
 * @return 识别本版广播时为 true。
 */
bool presence_decode(const uint8_t *in, size_t size, uint8_t *state);
/** @brief 名片接收广播的字节数。 */
enum { CARD_AD_SIZE = 22 };
/** @brief 写入公开的工作坊标记。
 * @param[out] out 供 SDK 使用的静态缓冲区。
 */
void card_ad_encode(uint8_t out[CARD_AD_SIZE]);
/** @brief 识别主动开放的名片接收端，兼容旧版工作坊标记。
 * @param in 广播数据。
 * @param size 数据长度。
 * @return 完整匹配时为 true。
 */
bool card_ad_matches(const uint8_t *in, size_t size);
/** @brief 仅供 UI 显示，短编号不用于连接或鉴权。 */
typedef struct {
    uint32_t id; /**< 地址派生的显示短号。 */
    uint8_t state; /**< 已验证的索引。 */
} person_t;
/** @brief 附近列表视图，忽略 count 以外的槽位。 */
typedef struct {
    person_t people[PEOPLE_MAX]; /**< 按发现顺序排列。 */
    uint32_t self; /**< 本机短号。 */
    uint32_t revision; /**< 可见内容版本。 */
    unsigned count; /**< 有效条数。 */
    bool full; /**< 已有溢出。 */
    bool unavailable; /**< 无线故障。 */
} people_t;
#endif
