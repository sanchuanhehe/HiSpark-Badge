#include "epd.h"
#include "board_io.h"
#include "card.h"
#include <stdbool.h>
#include <string.h>

enum phase { OFF, POWER_WAIT, RESET_LOW, RESET_HIGH, SOFT_RESET, LOAD_OTP,
             WRITE_PLANE, REFRESH, SLEEP_WAIT };
static enum phase phase;
static enum epd_page wanted, active, last;
static bool pending, has_last, saw_busy;
static uint64_t deadline, next_full;
static uint8_t peer_pixels[5000], refresh_pixels[5000];
static bool peer_saved;
static unsigned peer_revision, active_revision, last_revision;
static unsigned offset, plane;
enum { FRAME_BYTES = 5000, BURST = 100, BUSY_LIMIT_MS = 10000, FULL_INTERVAL_MS = 180000 };

/* PH3 面板相对名片旋转 180°。每行正好 25 字节，倒序读整帧并反转
 * 字节内位序即可同时翻转 X、Y，保留预览和星闪交换用的原始图像。 */
static void panel_block(uint8_t *block, const uint8_t *pixels, unsigned start)
{
    for (unsigned i = 0; i < BURST; ++i) {
        unsigned v = pixels[FRAME_BYTES - 1 - start - i];
        v = ((v & 0x55U) << 1) | ((v & 0xAAU) >> 1);
        v = ((v & 0x33U) << 2) | ((v & 0xCCU) >> 2);
        block[i] = (uint8_t)((v << 4) | (v >> 4));
    }
}

static void transfer(bool data, const uint8_t *bytes, unsigned len)
{
    board_epd_line(EPD_DC, data);
    board_epd_line(EPD_SELECT, false);
    board_epd_bytes(bytes, len);
    board_epd_line(EPD_SELECT, true);
}

static void command(uint8_t code, const uint8_t *data, unsigned length)
{
    transfer(false, &code, 1);
    if (length) transfer(true, data, length);
}

static void update(uint8_t control)
{
    command(0x22, &control, 1);
    command(0x20, NULL, 0);
}

static void select_plane(void)
{
    command(0x4E, (const uint8_t[]){0}, 1);
    command(0x4F, (const uint8_t[]){199, 0}, 2);
    command(plane == 0 ? 0x24 : 0x26, NULL, 0);
    offset = 0;
}

static void power_off(void)
{
    board_epd_line(EPD_POWER, false);
    board_epd_line(EPD_RESET, false);
    board_epd_line(EPD_SELECT, false);
    board_epd_line(EPD_DC, false);
    phase = OFF;
}

static enum epd_result timeout(uint64_t now, enum epd_result reason)
{
    power_off();
    has_last = false;
    next_full = now + FULL_INTERVAL_MS;
    return reason;
}

const char *epd_timeout_detail(enum epd_result result)
{
    switch (result) {
        case EPD_TIMEOUT_RESET_HIGH:      return "stage=RESET_HIGH busy=1 wait=low";
        case EPD_TIMEOUT_SOFT_RESET:      return "stage=SOFT_RESET busy=1 wait=low";
        case EPD_TIMEOUT_LOAD_OTP:        return "stage=LOAD_OTP busy=1 wait=low";
        case EPD_TIMEOUT_REFRESH_ASSERT:  return "stage=REFRESH busy=0 wait=high";
        case EPD_TIMEOUT_REFRESH_RELEASE: return "stage=REFRESH busy=1 wait=low";
        default: return NULL;
    }
}

void epd_save_peer(const uint8_t pixels[5000])
{
    memcpy(peer_pixels, pixels, sizeof(peer_pixels));
    peer_saved = true;
    peer_revision++;
    epd_request(PAGE_PEER);
}

void epd_request(enum epd_page page)
{
    if (page == PAGE_PEER && !peer_saved) return;
    wanted = page;
    pending = true;
}

enum epd_result epd_tick(uint64_t now)
{
    bool busy;
    switch (phase) {
        case OFF:
            if (!pending || now < next_full) return EPD_IDLE;
            pending = false;
            if (has_last && wanted == last && (wanted != PAGE_PEER || peer_revision == last_revision)) return EPD_IDLE;
            if (wanted == PAGE_PEER) {
                memcpy(refresh_pixels, peer_pixels, sizeof(refresh_pixels));
                active_revision = peer_revision;
            }
            active = wanted;
            board_epd_line(EPD_SELECT, true);
            board_epd_line(EPD_RESET, true);
            board_epd_line(EPD_POWER, true);
            phase = POWER_WAIT; deadline = now + 20;
            break;
        case POWER_WAIT:
            if (now < deadline) break;
            board_epd_line(EPD_RESET, false);
            phase = RESET_LOW; deadline = now + 10;
            break;
        case RESET_LOW:
            if (now < deadline) break;
            board_epd_line(EPD_RESET, true);
            phase = RESET_HIGH; deadline = now + 10;
            break;
        case RESET_HIGH:
            if (now < deadline) break;
            if (board_epd_busy()) {
                if (now < deadline + BUSY_LIMIT_MS) break;
                return timeout(now, EPD_TIMEOUT_RESET_HIGH);
            }
            command(0x12, NULL, 0);
            phase = SOFT_RESET; deadline = now + BUSY_LIMIT_MS;
            break;
        case SOFT_RESET:
            if (board_epd_busy()) {
                if (now >= deadline) return timeout(now, EPD_TIMEOUT_SOFT_RESET);
                break;
            }
            command(0x01, (const uint8_t[]){199,0,0}, 3);
            command(0x11, (const uint8_t[]){1}, 1);
            command(0x44, (const uint8_t[]){0,24}, 2);
            command(0x45, (const uint8_t[]){199,0,0,0}, 4);
            command(0x3C, (const uint8_t[]){0x05}, 1);
            command(0x18, (const uint8_t[]){0x80}, 1); /* 内部温度传感器 */
            update(0xB1);
            phase = LOAD_OTP; deadline = now + BUSY_LIMIT_MS;
            break;
        case LOAD_OTP:
            if (board_epd_busy()) {
                if (now >= deadline) return timeout(now, EPD_TIMEOUT_LOAD_OTP);
                break;
            }
            plane = 0; select_plane(); phase = WRITE_PLANE;
            break;
        case WRITE_PLANE: {
            uint8_t block[BURST];
            if (plane == 0 && active == PAGE_CARD) panel_block(block, badge_pixels, offset);
            else if (plane == 0 && active == PAGE_PEER) panel_block(block, refresh_pixels, offset);
            else memset(block, plane == 0 && active == PAGE_BLACK ? 0 : 0xFF, BURST);
            transfer(true, block, BURST);
            offset += BURST;
            if (offset == FRAME_BYTES) {
                if (plane == 0) { plane = 1; select_plane(); }
                else {
                    update(0xC7); saw_busy = board_epd_busy(); phase = REFRESH;
                    deadline = now + BUSY_LIMIT_MS;
                }
            }
            break;
        }
        case REFRESH:
            busy = board_epd_busy();
            if (busy) saw_busy = true;
            if (!busy && saw_busy) {
                command(0x10, (const uint8_t[]){1}, 1);
                phase = SLEEP_WAIT; deadline = now + 20;
            } else if (now >= deadline) {
                return timeout(now, saw_busy ? EPD_TIMEOUT_REFRESH_RELEASE : EPD_TIMEOUT_REFRESH_ASSERT);
            }
            break;
        case SLEEP_WAIT:
            if (now < deadline) break;
            power_off(); has_last = true; last = active; last_revision = active_revision; next_full = now + FULL_INTERVAL_MS;
            return EPD_SHOWN;
    }
    return EPD_RUNNING;
}
