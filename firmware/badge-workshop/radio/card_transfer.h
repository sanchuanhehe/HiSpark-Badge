/**
 * @file
 * @brief 名片交换 v1 帧和双方的传输状态。
 * @ingroup protocol
 * @note 所有位图均为预览方向，传输不依赖显示驱动或厂商 SDK。
 */
#ifndef BADGE_CARD_TRANSFER_H
#define BADGE_CARD_TRANSFER_H
#include <stdbool.h>
#include <stdint.h>

/** @brief 位图、单块载荷、帧头、最大帧长，单位均为字节。 */
enum { CARD_BYTES = 5000, CARD_BLOCK = 128, CARD_HEADER = 8, CARD_FRAME = CARD_HEADER + CARD_BLOCK };
/** @brief 线上操作码。取值属于协议，不能随意重排。 */
enum card_opcode { CARD_INVITE = 1, CARD_WAIT, CARD_ACCEPT, CARD_DECLINE, CARD_DATA, CARD_COMMIT };
/** @brief 单次邀请的协议阶段，独立于 SLE 连接状态。 */
enum transfer_phase { TRANSFER_EMPTY, TRANSFER_WAIT, TRANSFER_ACTIVE, TRANSFER_DECLINED, TRANSFER_COMPLETE };

/** @brief 一轮传输的上下文，含完整位图，建议静态分配。 */
typedef struct {
    enum transfer_phase phase; /**< 协议阶段。 */
    uint32_t invitation; /**< 本轮非零邀请号。 */
    uint16_t offset; /**< 已接收的对端位图字节数。 */
    uint8_t incoming[CARD_BYTES]; /**< 接收缓冲区，仅在提交成功后交给显示层。 */
} card_transfer_t;

/** @brief 单个 SSAP 值，按 size 字节传输。 */
typedef struct {
    uint8_t bytes[CARD_FRAME]; /**< 帧头和载荷的连续存储区。 */
    uint16_t size; /**< 实际帧长，含帧头，单位为字节。 */
} card_frame_t;

/**
 * @brief 清空会话元数据，不擦除接收缓冲区。
 * @param[out] t 待复用的上下文，必须非空。
 */
void transfer_reset(card_transfer_t *t);
/**
 * @brief 发起方重置上下文并构造邀请。
 * @param[out] t 新会话。
 * @param[in] id 非零邀请号。
 * @param[out] out 发给对端的邀请帧。
 */
void transfer_invite(card_transfer_t *t, uint32_t id, card_frame_t *out);
/**
 * @brief 接收方记录本人选择。
 * @param[in,out] t 当前会话。
 * @param[in] accept 接受为 true，婉拒为 false。
 * @return 仅处于 TRANSFER_WAIT 时接受决定。
 */
bool transfer_decide(card_transfer_t *t, bool accept);
/**
 * @brief 接收邀请、顺序数据块或最终校验帧。
 * @param[in,out] t 接收方上下文。
 * @param[in] own 本机完整名片，用于最终校验。
 * @param[in] in 客户端写入帧。
 * @return 本帧是否合法。仅 TRANSFER_COMPLETE 表示整图已核对。
 */
bool transfer_server_write(card_transfer_t *t, const uint8_t own[CARD_BYTES], const card_frame_t *in);
/**
 * @brief 构造服务端读响应，不推进接收偏移。
 * @param[in] t 接收方上下文。
 * @param[in] own 本机完整名片。
 * @param[out] out 等待、决定或与最近收到的块对应的本机数据。
 * @return 当前阶段存在有效响应时为 true。
 */
bool transfer_server_read(const card_transfer_t *t, const uint8_t own[CARD_BYTES], card_frame_t *out);
/**
 * @brief 处理读响应并构造下一次写请求。
 * @param[in,out] t 发起方上下文。
 * @param[in] own 本机完整名片。
 * @param[in] in 对端读响应。
 * @param[out] next 下一帧。等待或婉拒时长度为 0。
 * @return 响应与会话匹配时为 true，仍需检查阶段与输出长度。
 */
bool transfer_client_read(card_transfer_t *t, const uint8_t own[CARD_BYTES],
                          const card_frame_t *in, card_frame_t *next);
/**
 * @brief 在最终 CARD_COMMIT 写确认成功后结束发起方会话。
 * @param[in,out] t 已收齐对端位图的上下文。
 * @return 仅活动状态且偏移达到 CARD_BYTES 时为 true。
 */
bool transfer_commit_ack(card_transfer_t *t);
#endif
