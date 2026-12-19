#ifndef BADGE_CARD_TRANSFER_H
#define BADGE_CARD_TRANSFER_H
#include <stdbool.h>
#include <stdint.h>

enum { CARD_BYTES = 5000, CARD_BLOCK = 128, CARD_HEADER = 8, CARD_FRAME = CARD_HEADER + CARD_BLOCK };
enum card_opcode { CARD_INVITE = 1, CARD_WAIT, CARD_ACCEPT, CARD_DECLINE, CARD_DATA, CARD_COMMIT };
enum transfer_phase { TRANSFER_EMPTY, TRANSFER_WAIT, TRANSFER_ACTIVE, TRANSFER_DECLINED, TRANSFER_COMPLETE };

typedef struct {
    enum transfer_phase phase;
    uint32_t invitation;
    uint16_t offset;
    uint8_t incoming[CARD_BYTES];
} card_transfer_t;

typedef struct {
    uint8_t bytes[CARD_FRAME];
    uint16_t size;
} card_frame_t;

void transfer_reset(card_transfer_t *t);
void transfer_invite(card_transfer_t *t, uint32_t id, card_frame_t *out);
bool transfer_decide(card_transfer_t *t, bool accept);
bool transfer_server_write(card_transfer_t *t, const uint8_t own[CARD_BYTES], const card_frame_t *in);
bool transfer_server_read(const card_transfer_t *t, const uint8_t own[CARD_BYTES], card_frame_t *out);
bool transfer_client_read(card_transfer_t *t, const uint8_t own[CARD_BYTES],
                          const card_frame_t *in, card_frame_t *next);
bool transfer_commit_ack(card_transfer_t *t);
#endif
