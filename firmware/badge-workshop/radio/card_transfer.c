/**
 * @file
 * @brief 按小端序编解码应用帧并校验双方位图。
 * @ingroup protocol
 */
#include "card_transfer.h"
#include <string.h>

/* 应用帧 v1：版本、操作、邀请号 LE32、位图字节偏移 LE16。位图沿用面板原生格式。 */
static void frame(card_frame_t *out, enum card_opcode op, uint32_t id, uint16_t offset,
                  const uint8_t *data, unsigned count)
{
    out->bytes[0] = 1;
    out->bytes[1] = (uint8_t)op;
    for (unsigned i = 0; i < 4; ++i) out->bytes[2 + i] = (uint8_t)(id >> (8 * i));
    out->bytes[6] = (uint8_t)offset;
    out->bytes[7] = (uint8_t)(offset >> 8);
    if (count) memcpy(out->bytes + CARD_HEADER, data, count);
    out->size = CARD_HEADER + count;
}

static uint32_t invitation(const card_frame_t *f)
{
    uint32_t id = 0;
    for (unsigned i = 0; i < 4; ++i) id |= (uint32_t)f->bytes[2 + i] << (8 * i);
    return id;
}

static unsigned position(const card_frame_t *f)
{
    return f->bytes[6] | ((unsigned)f->bytes[7] << 8);
}

static unsigned block_size(unsigned offset)
{
    unsigned remaining = CARD_BYTES - offset;
    return remaining < CARD_BLOCK ? remaining : CARD_BLOCK;
}

/* 最后一帧包含发起方、接收方各自位图的 CRC32。 */
static uint32_t card_crc(const uint8_t *pixels)
{
    uint32_t crc = UINT32_MAX;
    for (unsigned n = 0; n < CARD_BYTES; ++n) {
        crc ^= pixels[n];
        for (unsigned bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ ((crc & 1U) ? 0xedb88320U : 0);
    }
    return ~crc;
}

static void receipt(uint8_t bytes[8], const uint8_t *sender, const uint8_t *receiver)
{
    uint32_t a = card_crc(sender), b = card_crc(receiver);
    for (unsigned i = 0; i < 4; ++i) {
        bytes[i] = (uint8_t)(a >> (8 * i));
        bytes[4 + i] = (uint8_t)(b >> (8 * i));
    }
}

static bool valid(const card_frame_t *f)
{
    if (f->size < CARD_HEADER || f->size > CARD_FRAME || f->bytes[0] != 1 || !invitation(f)) return false;
    unsigned offset = position(f);
    if (f->bytes[1] == CARD_DATA)
        return offset < CARD_BYTES && offset % CARD_BLOCK == 0 && f->size == CARD_HEADER + block_size(offset);
    if (f->bytes[1] == CARD_COMMIT) return f->size == CARD_HEADER + 8 && offset == 0;
    return f->size == CARD_HEADER && offset == 0;
}

void transfer_reset(card_transfer_t *t)
{
    t->phase = TRANSFER_EMPTY;
    t->offset = 0;
    t->invitation = 0;
}

void transfer_invite(card_transfer_t *t, uint32_t id, card_frame_t *out)
{
    transfer_reset(t);
    t->phase = TRANSFER_WAIT;
    t->invitation = id;
    frame(out, CARD_INVITE, id, 0, NULL, 0);
}

bool transfer_decide(card_transfer_t *t, bool accept)
{
    if (t->phase != TRANSFER_WAIT) return false;
    t->phase = accept ? TRANSFER_ACTIVE : TRANSFER_DECLINED;
    return true;
}

bool transfer_server_write(card_transfer_t *t, const uint8_t own[CARD_BYTES], const card_frame_t *in)
{
    if (!valid(in)) return false;
    uint32_t id = invitation(in);
    if (in->bytes[1] == CARD_INVITE && t->phase == TRANSFER_EMPTY) {
        t->invitation = id;
        t->phase = TRANSFER_WAIT;
        return true;
    }
    if (id != t->invitation || t->phase != TRANSFER_ACTIVE) return false;
    if (in->bytes[1] == CARD_COMMIT && t->offset == CARD_BYTES) {
        uint8_t expected[8];
        receipt(expected, t->incoming, own);
        if (memcmp(expected, in->bytes + CARD_HEADER, 8)) return false;
        t->phase = TRANSFER_COMPLETE;
        return true;
    }
    if (in->bytes[1] != CARD_DATA || position(in) != t->offset) return false;
    unsigned count = block_size(t->offset);
    memcpy(t->incoming + t->offset, in->bytes + CARD_HEADER, count);
    t->offset += count;
    return true;
}

bool transfer_server_read(const card_transfer_t *t, const uint8_t own[CARD_BYTES], card_frame_t *out)
{
    enum card_opcode op;
    switch (t->phase) {
        case TRANSFER_WAIT: op = CARD_WAIT; break;
        case TRANSFER_DECLINED: op = CARD_DECLINE; break;
        case TRANSFER_ACTIVE:
            if (t->offset) {
                unsigned last = ((t->offset - 1U) / CARD_BLOCK) * CARD_BLOCK;
                frame(out, CARD_DATA, t->invitation, last, own + last, block_size(last));
                return true;
            }
            op = CARD_ACCEPT;
            break;
        default: return false;
    }
    frame(out, op, t->invitation, 0, NULL, 0);
    return true;
}

bool transfer_client_read(card_transfer_t *t, const uint8_t own[CARD_BYTES],
                          const card_frame_t *in, card_frame_t *next)
{
    next->size = 0;
    if (!valid(in) || invitation(in) != t->invitation) return false;
    if (t->phase == TRANSFER_WAIT) {
        switch (in->bytes[1]) {
            case CARD_WAIT: return true;
            case CARD_DECLINE: return transfer_decide(t, false);
            case CARD_ACCEPT: transfer_decide(t, true); break;
            default: return false;
        }
    } else {
        if (t->phase != TRANSFER_ACTIVE || in->bytes[1] != CARD_DATA || position(in) != t->offset) return false;
        unsigned count = block_size(t->offset);
        memcpy(t->incoming + t->offset, in->bytes + CARD_HEADER, count);
        t->offset += count;
    }
    if (t->offset == CARD_BYTES) {
        uint8_t sums[8];
        receipt(sums, own, t->incoming);
        frame(next, CARD_COMMIT, t->invitation, 0, sums, sizeof(sums));
    } else frame(next, CARD_DATA, t->invitation, t->offset, own + t->offset, block_size(t->offset));
    return true;
}

bool transfer_commit_ack(card_transfer_t *t)
{
    if (t->phase != TRANSFER_ACTIVE || t->offset != CARD_BYTES) return false;
    t->phase = TRANSFER_COMPLETE;
    return true;
}
