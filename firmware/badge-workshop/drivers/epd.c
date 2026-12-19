#include "epd.h"
#include "epd_waveform.h"
#include "board_io.h"
#include "card.h"
#include <stdbool.h>
#include <string.h>

enum phase { OFF, POWER_WAIT, RESET_LOW, RESET_HIGH, SOFT_RESET, LOAD_OTP,
             WRITE_PLANE, PARTIAL_LUT, PARTIAL_POWER, WRITE_WINDOW, REFRESH, SLEEP_WAIT };
enum { SIDE = 200, STRIDE = SIDE / 8, FRAME_BYTES = SIDE * STRIDE, BURST = 100,
       BUSY_LIMIT_MS = 10000, FULL_INTERVAL_MS = 180000, PARTIAL_INTERVAL_MS = 2000,
       PARTIAL_LIMIT = 5 };
static enum phase phase;
static bool pending, has_last, saw_busy, peer_saved, have_page, force_full, diagnostic;
static uint64_t deadline, next_full, next_refresh, retry_at;
/* 待显示页和星闪名片保持逻辑方向。正在发送的快照与上次成功画面按 SPI 顺序保存。 */
static uint8_t peer_pixels[FRAME_BYTES], wanted[FRAME_BYTES];
static uint8_t shown[FRAME_BYTES], frame[FRAME_BYTES];
static unsigned offset, plane, partial_count;
static epd_refresh_t info;

epd_refresh_t epd_refresh_info(void) { return info; }

/* PH3 旋转 180°，反转整帧字节顺序与字节内位序。 */
static void snapshot(void)
{
    for (unsigned i = 0; i < FRAME_BYTES; ++i) {
        unsigned v = wanted[FRAME_BYTES - 1 - i];
        v = ((v & 0x55U) << 1) | ((v & 0xAAU) >> 1);
        v = ((v & 0x33U) << 2) | ((v & 0xCCU) >> 2);
        frame[i] = (uint8_t)((v << 4) | (v >> 4));
    }
}

/* 返回逻辑坐标下按字节对齐的最小变化矩形。 */
static bool difference(void)
{
    unsigned left = STRIDE, right = 0, top = SIDE, bottom = 0;
    for (unsigned i = 0; i < FRAME_BYTES; ++i) {
        if (frame[i] == shown[i]) continue;
        unsigned x = STRIDE - 1 - i % STRIDE, y = SIDE - 1 - i / STRIDE;
        if (x < left) left = x;
        if (x > right) right = x;
        if (y < top) top = y;
        if (y > bottom) bottom = y;
    }
    if (left == STRIDE) return false;
    info = (epd_refresh_t){true, left * 8, top, (right - left + 1) * 8,
                           bottom - top + 1, partial_count};
    return true;
}

static bool prepare(uint64_t now)
{
    if (!pending || now < next_refresh || now < retry_at) return false;
    snapshot();
    bool clean = force_full || !has_last || partial_count >= PARTIAL_LIMIT;
    if (!clean && !difference()) { pending = false; return false; }
    if (clean || diagnostic || info.width * info.height > SIDE * SIDE * 3 / 4) {
        if (now < next_full) { retry_at = next_full; return false; }
        info = (epd_refresh_t){false, 0, 0, SIDE, SIDE, partial_count};
    }
    force_full = pending = false;
    return true;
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

/* X 递增、Y 递减。逻辑左上角的字节在 RAM 的右下扫描端。 */
static void select_window(void)
{
    uint8_t first = (SIDE - info.x - info.width) / 8;
    uint8_t last = (SIDE - info.x) / 8 - 1;
    uint8_t row = info.y + info.height - 1;
    command(0x44, (const uint8_t[]){first, last}, 2);
    command(0x45, (const uint8_t[]){row, 0, info.y, 0}, 4);
    command(0x4E, &first, 1);
    command(0x4F, (const uint8_t[]){row, 0}, 2);
    command(0x24, NULL, 0);
    offset = 0;
}

static void start_refresh(uint64_t now)
{
    update(info.partial ? 0xCF : 0xC7);
    saw_busy = board_epd_busy();
    phase = REFRESH;
    deadline = now + BUSY_LIMIT_MS;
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
    next_refresh = next_full = now + FULL_INTERVAL_MS;
    partial_count = 0;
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
        case EPD_TIMEOUT_PARTIAL_LUT:     return "stage=PARTIAL_LUT busy=1 wait=low";
        case EPD_TIMEOUT_PARTIAL_POWER:   return "stage=PARTIAL_POWER busy=1 wait=low";
        default: return NULL;
    }
}

void epd_save_peer(const uint8_t pixels[5000])
{
    memcpy(peer_pixels, pixels, sizeof(peer_pixels));
    peer_saved = true;
    epd_request(PAGE_PEER);
}

static void queue_page(void)
{
    have_page = pending = true;
    retry_at = 0; /* 后来的小范围修改可以替换正在等整刷间隔的页面。 */
}

void epd_request(enum epd_page page)
{
    switch (page) {
        case PAGE_CARD: memcpy(wanted, badge_pixels, FRAME_BYTES); break;
        case PAGE_PEER:
            if (!peer_saved) return;
            memcpy(wanted, peer_pixels, FRAME_BYTES);
            break;
        case PAGE_WHITE: case PAGE_BLACK:
            memset(wanted, page == PAGE_WHITE ? 0xFF : 0, FRAME_BYTES);
            break;
        default: return;
    }
    diagnostic = page == PAGE_WHITE || page == PAGE_BLACK;
    queue_page();
}

bool epd_patch(unsigned x, unsigned y, unsigned width, unsigned height,
               const uint8_t *pixels, size_t length)
{
    if (!have_page || !pixels || x >= SIDE || y >= SIDE || !width || !height ||
        width > SIDE - x || height > SIDE - y) return false;
    unsigned pitch = (width + 7) / 8;
    if (length != pitch * height) return false;
    for (unsigned row = 0; row < height; ++row) {
        for (unsigned col = 0; col < width; ++col) {
            uint8_t *dst = wanted + (y + row) * STRIDE + (x + col) / 8;
            uint8_t mask = 0x80U >> ((x + col) % 8);
            if (pixels[row * pitch + col / 8] & (0x80U >> (col % 8))) *dst |= mask;
            else *dst &= (uint8_t)~mask;
        }
    }
    diagnostic = false;
    queue_page();
    return true;
}

void epd_force_full(void)
{
    if (!have_page) return;
    force_full = true;
    queue_page();
}

enum epd_result epd_tick(uint64_t now)
{
    bool busy;
    switch (phase) {
        case OFF:
            if (!prepare(now)) return EPD_IDLE;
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
            /* 屏幕每次断电。局刷先把旧图恢复到两个 RAM，窗口外新旧相同。 */
            if (info.partial) memcpy(block, shown + offset, BURST);
            else if (plane == 0) memcpy(block, frame + offset, BURST);
            else memset(block, 0xFF, BURST);
            transfer(true, block, BURST);
            offset += BURST;
            if (offset != FRAME_BYTES) break;
            if (plane == 0) { plane = 1; select_plane(); break; }
            if (!info.partial) { start_refresh(now); break; }
            command(0x32, partial_lut, 153);
            phase = PARTIAL_LUT; deadline = now + BUSY_LIMIT_MS;
            break;
        }
        case PARTIAL_LUT:
            if (board_epd_busy()) {
                if (now >= deadline) return timeout(now, EPD_TIMEOUT_PARTIAL_LUT);
                break;
            }
            command(0x3F, partial_lut + 153, 1);
            command(0x03, partial_lut + 154, 1);
            command(0x04, partial_lut + 155, 3);
            command(0x2C, partial_lut + 158, 1);
            command(0x37, (const uint8_t[10]){[5] = 0x40}, 10);
            command(0x3C, (const uint8_t[]){0x80}, 1);
            update(0xC0);
            phase = PARTIAL_POWER; deadline = now + BUSY_LIMIT_MS;
            break;
        case PARTIAL_POWER:
            if (board_epd_busy()) {
                if (now >= deadline) return timeout(now, EPD_TIMEOUT_PARTIAL_POWER);
                break;
            }
            select_window(); phase = WRITE_WINDOW;
            break;
        case WRITE_WINDOW: {
            uint8_t block[BURST];
            unsigned width = info.width / 8, size = width * info.height;
            unsigned origin = (SIDE - info.y - info.height) * STRIDE + (SIDE - info.x - info.width) / 8;
            unsigned n = 0;
            while (n < BURST && offset < size) {
                block[n++] = frame[origin + (offset / width) * STRIDE + offset % width];
                ++offset;
            }
            transfer(true, block, n);
            if (offset == size) start_refresh(now);
            break;
        }
        case REFRESH:
            busy = board_epd_busy();
            if (busy) saw_busy = true;
            if (!busy && saw_busy) {
                command(0x10, (const uint8_t[]){1}, 1);
                phase = SLEEP_WAIT; deadline = now + (info.partial ? 100 : 20);
            } else if (now >= deadline) {
                return timeout(now, saw_busy ? EPD_TIMEOUT_REFRESH_RELEASE : EPD_TIMEOUT_REFRESH_ASSERT);
            }
            break;
        case SLEEP_WAIT:
            if (now < deadline) break;
            power_off();
            memcpy(shown, frame, FRAME_BYTES);
            has_last = true;
            next_refresh = now + PARTIAL_INTERVAL_MS;
            if (info.partial) {
                if (++partial_count >= PARTIAL_LIMIT) epd_force_full();
            } else {
                partial_count = 0;
                next_full = now + FULL_INTERVAL_MS;
            }
            info.count = partial_count;
            return EPD_SHOWN;
    }
    return EPD_RUNNING;
}
