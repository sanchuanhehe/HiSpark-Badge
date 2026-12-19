/* 模拟 SSD1681 的 X 递增、Y 递减寻址。每次掉电污染两个 RAM，检查能否重建底图。 */
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include "board_io.h"
#include "epd.h"
#include "card.h"

static uint8_t ram[2][200][25], previous[5000], target[5000];
static bool lines[4], busy, lut, powered, triggered;
static unsigned cmd, control, x0, x1, y0, y1, x, y, patch_bytes, base[2];
static uint64_t now;

void board_epd_line(enum epd_line line, bool value)
{
    lines[line] = value;
    if (line == EPD_POWER && !value) memset(ram, 0x96, sizeof(ram));
}

uint64_t board_epd_us(void) { return now * 1000; }
bool board_epd_busy(void) { return busy; }

static void check_plane(unsigned plane, const uint8_t *image)
{
    for (unsigned row = 0; row < 200; ++row) {
        for (unsigned col = 0; col < 200; ++col) {
            unsigned bit = (image[row * 25 + col / 8] >> (7 - col % 8)) & 1;
            assert(((ram[plane][row][col / 8] >> (7 - col % 8)) & 1) == bit);
        }
    }
}

bool board_epd_bytes(const uint8_t *s, unsigned len)
{
    assert(lines[EPD_POWER] && !lines[EPD_SELECT] && len);
    if (!lines[EPD_DC]) {
        assert(len == 1);
        cmd = s[0];
        if (cmd == 0x20) {
            if (control == 0xC0) { assert(lut); powered = true; }
            else if (control == 0xCF || control == 0xC7) triggered = true;
            else assert(control == 0xB1);
        }
        return true;
    }
    switch (cmd) {
        case 0x11: assert(s[0] == 1); break;
        case 0x22: control = s[0]; break;
        case 0x44: assert(len == 2); x0 = s[0]; x1 = s[1]; break;
        case 0x45: assert(len == 4 && !s[1] && !s[3]); y0 = s[0]; y1 = s[2]; break;
        case 0x4E: x = s[0]; assert(x == x0); break;
        case 0x4F: y = s[0]; assert(y == y0); break;
        case 0x32:
            assert(len == 153 && s[1] == 0x40 && s[144] == 0x22);
            check_plane(0, previous);
            check_plane(1, previous);
            lut = true;
            break;
        case 0x37: assert(len == 10 && s[5] == 0x40); break;
        case 0x24: case 0x26: {
            unsigned p = cmd == 0x26;
            if (powered) { assert(!p); patch_bytes += len; }
            else base[p] += len;
            for (unsigned i = 0; i < len; ++i) {
                assert(x0 <= x && x <= x1 && x1 < 25 && y1 <= y && y <= y0 && y0 < 200);
                ram[p][y][x] = s[i];
                if (++x > x1) { x = x0; y = y == y1 ? y0 : y - 1; }
            }
            break;
        }
    }
    return true;
}

static enum epd_result step(void) { now += 10; return epd_tick(now); }

static void begin(unsigned delay)
{
    now += delay;
    triggered = lut = powered = busy = false;
    base[0] = base[1] = patch_bytes = control = 0;
    assert(step() == EPD_RUNNING && lines[EPD_POWER]);
}

static void finish(unsigned count, unsigned left, unsigned top, unsigned width, unsigned height)
{
    for (unsigned i = 0; !triggered && i < 300; ++i) assert(step() == EPD_RUNNING);
    assert(triggered && base[0] == 5000 && base[1] == 5000);
    assert(control == (count ? 0xCFU : 0xC7U) && powered == (count != 0));
    if (count) {
        assert(patch_bytes == width / 8 * height);
        assert(x0 == left / 8 && x1 == (left + width) / 8 - 1);
        assert(y0 == top + height - 1 && y1 == top);
        check_plane(1, previous);
    }
    check_plane(0, target);
    busy = true; assert(step() == EPD_RUNNING);
    busy = false;
    enum epd_result r = EPD_RUNNING;
    for (unsigned i = 0; i < 15 && r == EPD_RUNNING; ++i) r = step();
    assert(r == EPD_SHOWN && !lines[EPD_POWER]);
    epd_refresh_t info = epd_refresh_info();
    assert(info.partial == (count != 0) && info.count == count);
    assert(info.x == left && info.y == top && info.width == width && info.height == height);
    memcpy(previous, target, sizeof(previous));
}

static void partial_timeout(bool at_power)
{
    uint8_t black = 0;
    assert(epd_patch(0, 0, 1, 1, &black, 1));
    begin(2000);
    for (unsigned i = 0; !(at_power ? powered : lut) && i < 200; ++i) assert(step() == EPD_RUNNING);
    assert(at_power ? powered : lut);
    busy = true; now += 10000;
    enum epd_result r = step();
    assert(r == (at_power ? EPD_TIMEOUT_PARTIAL_POWER : EPD_TIMEOUT_PARTIAL_LUT));
    assert(strstr(epd_timeout_detail(r), at_power ? "PARTIAL_POWER" : "PARTIAL_LUT"));
    assert(!lines[EPD_POWER]);
    epd_request(PAGE_CARD);
    assert(step() == EPD_IDLE);
    begin(180000); finish(0, 0, 0, 200, 200);
}

int main(void)
{
    uint8_t black[32] = {0};
    assert(!epd_patch(0, 0, 1, 1, black, 1));
    epd_request(PAGE_CARD);
    memcpy(target, badge_pixels, 5000);
    begin(0); finish(0, 0, 0, 200, 200);
    assert(!epd_patch(200, 0, 1, 1, black, 1));
    assert(!epd_patch(199, 199, 2, 1, black, 1));
    assert(!epd_patch(0, 0, UINT_MAX, 1, black, 1));
    assert(!epd_patch(0, 0, 1, 0, black, 1));
    assert(!epd_patch(0, 0, 9, 1, black, 1));
    assert(!epd_patch(0, 0, 1, 1, NULL, 1));
    assert(epd_patch(168, 8, 16, 16, black, sizeof(black)));
    for (unsigned j = 8; j < 24; ++j) memset(&target[j * 25 + 21], 0, 2);
    now += 1980; assert(step() == EPD_IDLE);
    begin(0);
    epd_request(PAGE_CARD); /* 发送中撤销方块，不改变正在刷新的快照。 */
    finish(1, 168, 8, 16, 16);
    assert(x0 == 21 && x1 == 22 && y0 == 23 && y1 == 8); /* 右上角，避免镜像到列 2、3 */
    memcpy(target, badge_pixels, 5000);
    begin(2000); finish(2, 168, 8, 16, 16);
    epd_request(PAGE_CARD); now += 2000; assert(step() == EPD_IDLE && !lines[EPD_POWER]);

    /* 跨字节 3 像素，行末填充位不能污染相邻点。 */
    assert(epd_patch(7, 0, 3, 2, (uint8_t[]){0x40, 0xA0}, 2));
    target[0] &= 0xFE; target[1] &= 0xBF; target[26] &= 0x7F;
    begin(0); finish(3, 0, 0, 16, 2);
    target[4999] &= 0xFE;
    epd_save_peer(target);
    begin(2000); finish(4, 192, 199, 8, 1);
    epd_save_peer(target); now += 2000; assert(step() == EPD_IDLE);
    /* 取代等待整刷的大面积请求，窗口跨越 100 字节分块边界。 */
    epd_request(PAGE_BLACK); assert(step() == EPD_IDLE);
    epd_request(PAGE_PEER);
    uint8_t strip[103] = {0};
    assert(epd_patch(0, 2, 8, 103, strip, sizeof(strip)));
    for (unsigned j = 2; j < 105; ++j) target[j * 25] = 0;
    begin(0); finish(5, 0, 2, 8, 103);
    now += 2000; assert(step() == EPD_IDLE);
    begin(180000); finish(0, 0, 0, 200, 200); /* 自动清残影 */
    epd_force_full(); now += 2000; assert(step() == EPD_IDLE);
    begin(180000); finish(0, 0, 0, 200, 200);
    epd_request(PAGE_CARD); memcpy(target, badge_pixels, 5000);
    begin(180000); finish(0, 0, 0, 200, 200);
    partial_timeout(false);
    partial_timeout(true);
    puts("PASS  SSD1681 局刷窗口、掉电恢复、合并、字节边界、强制及周期整刷、超时恢复");
    return 0;
}
