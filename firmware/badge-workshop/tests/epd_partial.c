/* 模拟 SSD1681 的 X 递增、Y 递减寻址。每次掉电污染两个 RAM，检查能否重建底图。 */
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include "board_io.h"
#include "epd.h"
#include "epd_waveform.h"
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

static bool fail_write, analog;
static unsigned shutdowns;

bool board_epd_bytes(const uint8_t *s, unsigned len)
{
    assert(lines[EPD_POWER] && !lines[EPD_SELECT] && len);
    if (fail_write) return false;
    if (!lines[EPD_DC]) {
        assert(len == 1);
        cmd = s[0];
        if (cmd == 0x20) {
            if (control == 0xC0) { assert(lut); powered = true; }
            else if (control == 0xCF || control == 0xC7) triggered = true;
            else if (control == 0xFC) {
                assert(!analog && !lut);
                analog = triggered = true;
            } else if (control == 0x0C || control == 0x1C) {
                if (control == 0x0C && powered) analog = true;
                assert(analog);
                triggered = true;
            } else if (control == 0x83) {
                assert(analog);
                analog = false;
                ++shutdowns;
            } else assert(control == 0xB1);
        }
        return true;
    }
    const uint8_t *table = partial_lut;
#if BADGE_ENABLE_CLEAN_FAST
    if (epd_refresh_info().profile == EPD_CLEAN_FAST) table = full_reference_lut;
#endif
    switch (cmd) {
        case 0x10: assert(!analog); break;
        case 0x11: assert(s[0] == 1); break;
        case 0x3F: assert(len == 1 && s[0] == table[153]); break;
        case 0x03: assert(len == 1 && s[0] == table[154]); break;
        case 0x04: assert(len == 3 && !memcmp(s, table + 155, 3)); break;
        case 0x2C: assert(len == 1 && s[0] == table[158]); break;
        case 0x22: control = s[0]; break;
        case 0x44: assert(len == 2); x0 = s[0]; x1 = s[1]; break;
        case 0x45: assert(len == 4 && !s[1] && !s[3]); y0 = s[0]; y1 = s[2]; break;
        case 0x4E: x = s[0]; assert(x == x0); break;
        case 0x4F: y = s[0]; assert(y == y0); break;
        case 0x32:
#if BADGE_ENABLE_CLEAN_FAST
            if (table == full_reference_lut) {
                assert(len == 153 && full_reference_lut[73] == 2);
                for (unsigned i = 0; i < len; ++i)
                    assert(s[i] == (i == 73 ? 0 : full_reference_lut[i]));
                check_plane(0, target);
                for (unsigned i = 0; i < 5000; ++i) assert(ram[1][i/25][i%25] == 255);
                lut = true;
                break;
            }
#endif
            assert(len == 153 && partial_lut[60] == 15);
            for (unsigned i = 0; i < len; ++i)
                assert(s[i] == (i == 60 && epd_refresh_info().wave == EPD_PULSE9 ? 9 : partial_lut[i]));
            check_plane(0, epd_refresh_info().fast ? target : previous);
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

/* 模拟 SPI 数据连续发送，只有真正等待硬件时才推进一个轮询周期。 */
static enum epd_result step(void)
{
    if (!epd_transfer_pending()) now += 10;
    return epd_tick(now);
}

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
    assert(!epd_transfer_pending());
    assert(triggered && base[0] == 5000 && base[1] == 5000);
    bool fast = epd_refresh_info().fast;
    assert(control == (count ? 0xCFU : 0xC7U) && powered == (count != 0 && !fast));
    if (count) {
        epd_refresh_t r = epd_refresh_info();
        assert(patch_bytes == (fast ? 0 : r.pixels / 8));
        if (r.windows == 1) {
            assert((fast ? base[0] : patch_bytes) == width / 8 * height);
            assert(x0 == left / 8 && x1 == (left + width) / 8 - 1);
            assert(y0 == top + height - 1 && y1 == top);
        }
        check_plane(1, previous);
    }
    check_plane(0, target);
    busy = true; assert(step() == EPD_RUNNING);
    busy = false;
    enum epd_result r = EPD_RUNNING;
    for (unsigned i = 0; i < 15 && r == EPD_RUNNING; ++i) r = step();
    assert(r == EPD_SHOWN && !lines[EPD_POWER]);
    epd_refresh_t info = epd_refresh_info();
    assert(info.setup_ms == 60 && info.base_ms == 0 && info.busy_ms == 20);
    bool candidate = info.profile == EPD_CLEAN_FAST;
    assert(info.start_ms == (fast || candidate ? 10U : count ? 20U : 0U));
    assert(info.total_ms == (fast ? 190U : count ? 200U : candidate ? 110U : 100U));
    assert(info.ready_ms + (count ? 100U : 20U) == info.total_ms);
    assert(info.partial == (count != 0) && info.count == (candidate ? 4U : count));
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

/* 全屏两端的小变化只重建一次底图，两块独立写入，触发一次 BUSY。 */
static void test_policy(void)
{
    epd_stats_t before = epd_stats(now);
    target[0] ^= 0x80;
    target[4999] ^= 1;
    epd_save_peer(target);
    begin(300);
    finish(1, 0, 0, 200, 200);
    assert(epd_refresh_info().windows == 2 && patch_bytes == 2);
    assert(epd_stats(now).area == 16 && epd_stats(now).partial == before.partial + 1);

    epd_request(PAGE_CARD);
    epd_fast_frame();
    memcpy(target, badge_pixels, sizeof(target));
    begin(300);
    finish(2, 0, 0, 200, 200);
    assert(epd_refresh_info().fast && patch_bytes == 0 && epd_refresh_info().bytes < 10300);
    /* 全幅差分用完面积额度，等待清屏时只显示最终页面。 */
    uint64_t due = now + epd_stats(now).wait_ms;
    assert(!strcmp(epd_stats(now).wait_reason, "clean-area") && due <= now + 5000);
    now += 300;
    assert(step() == EPD_IDLE && epd_stats(now).wait_ms > 0);
    epd_request(PAGE_BLACK);
    epd_request(PAGE_WHITE);
    epd_request(PAGE_CARD);
    assert(step() == EPD_IDLE && !lines[EPD_POWER]);
    assert(epd_stats(now).merged >= before.merged + 3 && now + epd_stats(now).wait_ms == due);
    now = due - 20;
    assert(step() == EPD_IDLE && !lines[EPD_POWER]);
    begin(0);
    finish(0, 0, 0, 200, 200);
    assert(!epd_stats(now).area && !epd_stats(now).pending);

    epd_temperature(true, 51);
    target[0] ^= 0x80;
    epd_save_peer(target);
    now += 180000;
    assert(step() == EPD_IDLE && epd_stats(now).blocked && !lines[EPD_POWER]);
    assert(!strcmp(epd_stats(now).wait_reason, "temperature"));
    epd_temperature(true, -1);
    assert(step() == EPD_IDLE && !lines[EPD_POWER]);
    epd_temperature(true, 0); /* 工作边界保守走 OTP 整刷。 */
    epd_fast_frame();
    begin(0);
    finish(0, 0, 0, 200, 200);
    assert(!epd_refresh_info().fast);
    epd_temperature(true, 50);
    epd_request(PAGE_CARD);
    now += 300;
    assert(step() == EPD_IDLE && epd_stats(now).wait_ms);
    epd_temperature(true, 25);
    memcpy(target, badge_pixels, sizeof(target));
    begin(0);
    finish(1, 0, 0, 8, 1);
    epd_temperature(false, 0);
    /* 正在限频时反复操作，最终与当前相同，不再为重复帧上电。 */
    epd_request(PAGE_BLACK);
    epd_request(PAGE_CARD);
    now += 300;
    assert(step() == EPD_IDLE && !lines[EPD_POWER] && !epd_stats(now).pending);
    assert(epd_stats(now).skipped > before.skipped);
}

static void fail_reset(void)
{
    busy = true;
    assert(step() == EPD_RUNNING);
    assert(step() == EPD_RUNNING);
    assert(step() == EPD_RUNNING);
    now += 10000;
    assert(step() == EPD_TIMEOUT_RESET_HIGH && !lines[EPD_POWER]);
    busy = false;
}

static void test_retry(void)
{
    unsigned errors = epd_stats(now).errors;
    epd_request(PAGE_BLACK);
    begin(180000);
    fail_reset();
    assert(epd_stats(now).retry && epd_stats(now).pending);
    assert(epd_stats(now).wait_ms == 180000 && !strcmp(epd_stats(now).wait_reason, "fault-cooldown"));
    assert(step() == EPD_IDLE);
    epd_request(PAGE_WHITE);
    epd_request(PAGE_CARD);
    begin(180000);
    finish(0, 0, 0, 200, 200);
    assert(!epd_stats(now).retry);
    epd_force_full();
    begin(180000);
    fail_reset();
    begin(180000); /* 无新请求时也应执行唯一一次自动恢复。 */
    fail_reset();
    now += 360000;
    assert(step() == EPD_IDLE && epd_stats(now).stopped && !lines[EPD_POWER]);
    assert(!strcmp(epd_stats(now).wait_reason,"retry-exhausted"));
    assert(epd_stats(now).errors == errors + 3);
    epd_request(PAGE_CARD);
    begin(0);
    finish(0, 0, 0, 200, 200);
    assert(!epd_stats(now).stopped);
}

/* 稀疏分布超过窗口上限时允许合并或转整刷，逐像素检查两个 RAM。 */
static void test_scattered(void)
{
    unsigned seed = 42;
    for (unsigned n = 1; n <= 32; ++n) {
        for (unsigned i = 0; i < n; ++i) {
            seed = 1664525U * seed + 1013904223U;
            target[(seed >> 8) % 5000] ^= (uint8_t)(1U << (seed & 7));
        }
        epd_save_peer(target);
        begin(180000);
        epd_refresh_t r = epd_refresh_info();
        if (r.partial) {
            assert(r.windows >= 1 && r.windows <= 8 && (r.fast ? r.pixels == 40000 : r.pixels < 30000));
            finish(1, r.x, r.y, r.width, r.height);
            epd_force_full();
            begin(180000);
        }
        finish(0, 0, 0, 200, 200);
    }
}

static void ui_page(const uint8_t *image)
{
    uint8_t chunk[28 * 13];
    memset(chunk, 0x55, sizeof(chunk));
    for (unsigned y = 0; y < 200; y += 13) {
        unsigned n = y + 13 <= 200 ? 13 : 200 - y;
        for (unsigned k = 0; k < n; ++k) memcpy(chunk + 28 * k, image + 25 * (y + k), 25);
        assert(epd_ui_block(0, y, 200, n, chunk, 28, y + n == 200));
        if (y + n < 200) {
            assert(!epd_ui_current());
            assert(step() == EPD_IDLE && !lines[EPD_POWER]);
        }
    }
    assert(epd_ui_current());
}

static void test_ui_pipeline(void)
{
    /* 对端页尚待显示时切回 LVGL，半页不可触发。重建后首尾像素逐位核对。 */
    epd_request(PAGE_PEER);
    assert(epd_peer_current() && !epd_ui_current());
    uint8_t data[] = {0xA5, 0x5A, 0xCC, 0xCC, 0x31, 0xAC, 0xDD, 0xDD};
    assert(!epd_ui_block(8, 3, 16, 2, data, 4, true));
    assert(!epd_ui_block(1, 0, 8, 1, data, 4, true));
    assert(!epd_ui_block(0, 0, 200, 1, data, 24, false));
    now += 180000;
    memset(target, 0xFF, sizeof(target));
    ui_page(target);
    assert(!epd_peer_current());
    epd_force_full();
    begin(0); finish(0, 0, 0, 200, 200);
    assert(epd_ui_block(8, 3, 16, 2, data, 4, true));
    memcpy(target + 76, data, 2);
    memcpy(target + 101, data + 4, 2);
    begin(2000);
    /* 第一帧在途时写入第二个区域，再撤销第一处。 */
    uint8_t white[4] = {255,255,255,255};
    assert(epd_ui_block(192, 199, 8, 1, data, 4, true));
    assert(epd_ui_block(8, 3, 16, 2, white, 2, true));
    finish(1, 8, 3, 16, 2);
    assert(epd_refresh_info().compare_bytes == 4);
    memset(target, 0xFF, sizeof(target));
    target[4999] = data[0];
    begin(2000);
    finish(2, 8, 3, 192, 197);
    assert(epd_refresh_info().windows == 2 && epd_refresh_info().compare_bytes == 5);
    assert(epd_refresh_info().copy_bytes == 1); /* 交换后的备用页已有第一处白色。 */
    /* A→B→A，最新画面与已经显示的一致。 */
    assert(epd_ui_block(0, 0, 8, 1, data, 4, true));
    assert(epd_ui_block(0, 0, 8, 1, white, 4, true));
    now += 2000;
    assert(step() == EPD_IDLE && !lines[EPD_POWER]);
    unsigned skipped = epd_stats(now).skipped;
    ui_page(target);
    assert(step() == EPD_IDLE && epd_stats(now).skipped == skipped + 1);
    epd_request(PAGE_BLACK);
    assert(!epd_ui_current());
    ui_page(target);
    assert(step() == EPD_IDLE && !lines[EPD_POWER]);
    /* 超时后不沿用损坏的 RAM，重试从最新待显示页整刷。 */
    assert(epd_ui_block(0, 0, 8, 1, data, 4, true));
    begin(0);
    fail_reset();
    target[0] = data[0]; target[1] = data[1];
    assert(epd_ui_block(8, 0, 8, 1, data + 1, 1, true));
    begin(180000);
    finish(0, 0, 0, 200, 200);
    assert(epd_refresh_info().copy_bytes == 5000);
    puts("PASS  I1 直写、对端及诊断切页、在途合并、脏位撤销、指针交换及故障恢复");
}

/* 模拟一次冷启动局刷和后续连续帧。每次重新破坏两块 RAM，要求整页显式恢复。 */
static void burst_frame(bool warm)
{
    target[0] ^= 0x80;
    assert(epd_patch(0, 0, 8, 1, target, 1));
    memset(ram, 0x96, sizeof(ram));
    begin(0);
    for (unsigned i = 0; !triggered && i < 300; ++i) assert(step() == EPD_RUNNING);
    enum epd_wave wave = epd_refresh_info().wave;
    unsigned expected = wave == EPD_OTP2 ? (warm ? 0x1C : 0xFC) : (wave == EPD_PULSE9 ? 0x0C : 0xCF);
    /* OTP2 首帧在原始底图后再写一个新字节，没有外部 LUT 的 C0 步骤。 */
    unsigned extra = wave == EPD_OTP2 && !warm ? 1 : 0;
    assert(triggered && control == expected && base[0] == 5000 + extra && base[1] == 5000);
    assert(lut == (!warm && wave != EPD_OTP2) && powered == lut);
    check_plane(0, target);
    check_plane(1, previous);
    busy = true; assert(step() == EPD_RUNNING);
    busy = false; assert(step() == EPD_SHOWN);
    assert(epd_refresh_info().warm == warm && epd_stats(now).rail);
    memcpy(previous, target, 5000);
}

static void drain(void)
{
    for (unsigned i = 0; lines[EPD_POWER] && i < 55; ++i) assert(step() != EPD_SHOWN);
    assert(!epd_stats(now).rail && !epd_stats(now).burst);
    assert(!epd_burst(true, now));
}

static void test_burst(void)
{
    assert(!epd_burst(true, now));
    now += 2000;
    assert(epd_burst(true, now));
    now += 5000;
    assert(step() == EPD_IDLE && !epd_stats(now).burst);
    assert(epd_burst(true, now));
    burst_frame(false);
    assert(epd_patch(0, 0, 8, 1, target, 1));
    assert(step() == EPD_RUNNING && !epd_stats(now).pending);
    burst_frame(true);
    drain(); /* 空闲超时 */
    now += 2000;
    assert(epd_burst(true, now));
    burst_frame(false);
    epd_temperature(true, 10);
    drain();
    now += 2000;
    assert(!epd_burst(true, now));
    epd_temperature(false, 0);
    assert(epd_burst(true, now));
    burst_frame(false);
    burst_frame(true);
    assert(epd_refresh_info().count == 5 && epd_stats(now).pending);
    drain(); /* 达到清屏门限 */
    begin(180000); finish(0, 0, 0, 200, 200);
    now += 2000;
    assert(epd_burst(true, now));
    burst_frame(false);
    target[0] ^= 0x80;
    assert(epd_patch(0, 0, 8, 1, target, 1));
    fail_write = true;
    assert(step() == EPD_SPI_ERROR && !lines[EPD_POWER] && !epd_stats(now).burst);
    fail_write = false;
    begin(180000); finish(0, 0, 0, 200, 200);
    now += 2000;
    assert(epd_burst(true, now));
    burst_frame(false);
    assert(epd_burst(false, now));
    drain();
    puts("PASS  连刷双 RAM、空闲断电、停止、温度、清屏上限及写失败恢复");
}

static void clean_base(void)
{
    epd_force_full();
    begin(180000);
    finish(0, 0, 0, 200, 200);
    now += 2000;
}

/* 真实 I1 分块与普通页面共用策略，不经 FAST 命令。 */
static void test_adaptive(void)
{
    epd_force_full();
    begin(5000); finish(0, 0, 0, 200, 200);
    for (unsigned round = 0; round < 2; ++round) {
        uint64_t earliest = now + 5000;
        for (unsigned i = 1; i <= 5; ++i) {
            target[0] ^= 0x80;
            assert(epd_patch(0, 0, 8, 1, target, 1));
            begin(300);
            finish(i, 0, 0, 8, 1);
            if (i == 4) assert(!strcmp(epd_stats(now).wait_reason, "clean-idle"));
        }
        epd_request(PAGE_WHITE);
        target[1] ^= 1;
        epd_save_peer(target);
        assert(!strcmp(epd_stats(now).wait_reason, "clean-count"));
        assert(epd_stats(now).wait_ms == earliest - now);
        now = earliest - 20;
        epd_save_peer(target);
        assert(step() == EPD_IDLE && !lines[EPD_POWER]);
        begin(0); finish(0, 0, 0, 200, 200);
        assert(!epd_stats(now).pending);
    }
    /* 4 次后停手。重复帧既不提前清屏，也不能把清屏推迟。 */
    now += 5000;
    for (unsigned i = 1; i <= 4; ++i) {
        target[0] ^= 1;
        epd_save_peer(target);
        begin(300); finish(i, 0, 0, 8, 1);
    }
    uint64_t due = now + 3000;
    assert(epd_stats(now).wait_ms == 3000);
    now += 1000; epd_save_peer(target);
    assert(step() == EPD_IDLE && now + epd_stats(now).wait_ms == due);
    now = due - 20; assert(step() == EPD_IDLE);
    begin(0); finish(0, 0, 0, 200, 200);
    /* 75% 覆盖进入自动全幅差分，成功后按整屏记账。 */
    for (unsigned i = 0; i < 3750; ++i) target[i] ^= 0xFF;
    ui_page(target);
    begin(300); finish(1, 0, 0, 200, 200);
    assert(epd_refresh_info().fast && epd_stats(now).area == 40000);
    now += 300;
    target[0] ^= 1;
    ui_page(target);
    assert(step() == EPD_IDLE && !strcmp(epd_stats(now).wait_reason, "clean-area"));
    begin(epd_stats(now).wait_ms); finish(0, 0, 0, 200, 200);
    assert(!epd_stats(now).pending);
    puts("PASS  普通 I1 自适应差分、停手清理、重复帧不延期、连续两轮第六次整刷");
}

/* 快速整页不走小窗口补写。两块 RAM 任一写坏或 BUSY 未置位都不能提交快照。 */
static void test_fast_recovery(void)
{
    for (unsigned fault = 0; fault < 3; ++fault) {
        unsigned before = epd_stats(now).partial;
        for (unsigned i = 0; i < sizeof(target); ++i) target[i] ^= 0xFF;
        ui_page(target);
        begin(300);
        assert(epd_refresh_info().fast);
        if (fault < 2) {
            for (unsigned i = 0; i < 240 && !base[fault]; ++i) assert(step() == EPD_RUNNING);
            assert(base[fault] && !triggered);
            fail_write = true;
            assert(step() == EPD_SPI_ERROR);
            fail_write = false;
        } else {
            for (unsigned i = 0; i < 240 && !triggered; ++i) assert(step() == EPD_RUNNING);
            assert(triggered && !busy);
            now += 10000;
            assert(step() == EPD_TIMEOUT_REFRESH_ASSERT);
        }
        assert(!lines[EPD_POWER] && epd_stats(now).partial == before);
        memcpy(target, badge_pixels, sizeof(target));
        target[fault] ^= 1;
        uint64_t until = now + 180000;
        ui_page(target); /* 每次分块也会推进模拟时间，恢复截止时刻不变。 */
        assert(now + epd_stats(now).wait_ms == until);
        now = until - 20;
        assert(step() == EPD_IDLE && !lines[EPD_POWER]);
        begin(0); finish(0, 0, 0, 200, 200);
        assert(!epd_stats(now).retry && !epd_stats(now).pending);
    }
    puts("PASS  全幅差分双 RAM 分别断写、BUSY 未置位、180 秒冷却和最新画面恢复");
}

static void test_interaction(void)
{
    now += 3000;
    ui_page(target);
    target[0] ^= 1;
    assert(epd_ui_block(0,0,8,1,target,1,true));
    epd_input(now);
    begin(0);
    for (unsigned i=0; !triggered && i<300; ++i) assert(step()==EPD_RUNNING);
    assert(triggered && epd_refresh_info().profile==EPD_FAST);
    busy=true; assert(step()==EPD_RUNNING);
    check_plane(0,target);
    memcpy(previous,target,5000);
    for (unsigned i=1; i<=2; ++i) {
        target[i] ^= 1;
        assert(epd_ui_block(8*i,0,8,1,target+i,1,true));
        epd_input(now);
    }
    busy=false; assert(step()==EPD_SHOWN);
    assert(epd_stats(now).burst && epd_refresh_info().profile==EPD_TURBO);
    begin(0);
    for (unsigned i=0; !triggered && i<300; ++i) assert(step()==EPD_RUNNING);
    assert(triggered && control==0xCF && !lut && epd_refresh_info().warm);
    assert(epd_refresh_info().wave==EPD_STANDARD && epd_refresh_info().profile==EPD_TURBO);
    check_plane(0,target); check_plane(1,previous);
    busy=true; assert(step()==EPD_RUNNING);
    busy=false; assert(step()==EPD_SHOWN);
    memcpy(previous,target,5000);
    drain();
    now += 2500;
    /* 后台数据变化没有用户输入，不能复用上一轮交互。 */
    target[0] ^= 1;
    assert(epd_ui_block(0,0,8,1,target,1,true));
    epd_input(now);
    begin(0);
    uint8_t newer=target[0]^2;
    assert(epd_ui_block(0,0,8,1,&newer,1,true));
    finish(3,0,0,8,1);
    assert(!epd_stats(now).burst);
    target[0]=newer;
    epd_force_full();
    begin(5000); finish(0,0,0,200,200);
    puts("PASS  快拨触发标准表 TURBO、在途合并、停手断电、后台更新不触发连刷");
}

static void test_clean_candidate(void)
{
    epd_request(PAGE_CARD);
    memcpy(target,badge_pixels,5000);
    begin(0); finish(0,0,0,200,200);
    now += 180000;
    for (unsigned n=1; n<=4; ++n) {
        target[0] ^= 1;
        epd_save_peer(target);
        begin(300); finish(n,0,0,8,1);
    }
    assert(!epd_clean_trial(now));
    epd_temperature(true, 18);
    assert(!epd_clean_trial(now));
    epd_temperature(true, 25);
#if BADGE_ENABLE_CLEAN_FAST
    assert(epd_clean_trial(now));
    assert(!epd_clean_trial(now));
    epd_temperature(false,0);
    epd_temperature(true,25);
    assert(epd_clean_trial(now));
    assert(!epd_burst(true,now));
    unsigned area=epd_stats(now).area;
    begin(3000);
    assert(epd_refresh_info().profile==EPD_CLEAN_FAST);
    finish(0,0,0,200,200);
    assert(lut && epd_stats(now).pending && epd_stats(now).area==area);
    assert(epd_stats(now).full==1 && epd_refresh_info().count==4);
    assert(epd_stats(now).wait_ms==180000);
    assert(!epd_clean_trial(now));
    begin(180000);
#else
    assert(!epd_clean_trial(now));
    begin(3000);
#endif
    finish(0,0,0,200,200);
    assert(!lut && epd_refresh_info().profile==EPD_QUALITY && !epd_stats(now).area);
    assert(epd_stats(now).full==2 && !epd_stats(now).pending);
    printf("PASS  CLEAN_FAST 编译开关=%d、温度门限、仅 QUALITY 清零历史\n", BADGE_ENABLE_CLEAN_FAST);
}

static void test_waveforms(void)
{
    assert(!epd_trial(EPD_OTP2, now));
    clean_base();
    assert(!epd_trial(EPD_STANDARD, now));
    assert(epd_trial(EPD_PULSE9, now));
    now += 5000;
    assert(step() == EPD_IDLE && epd_stats(now).wave == EPD_STANDARD);
    assert(!epd_stats(now).rail && !epd_stats(now).burst);
    epd_temperature(true, 36);
    assert(!epd_trial(EPD_PULSE9, now));
    epd_temperature(false, 0);
    assert(epd_trial(EPD_OTP2, now));
    assert(!epd_trial(EPD_PULSE9, now));
    burst_frame(false);
    burst_frame(true);
    drain(); /* 80 ms 后应先关模拟电源，再进深睡。 */
    assert(shutdowns == 1 && epd_stats(now).pending && epd_stats(now).wait_ms > 170000);
    clean_base();
    assert(epd_trial(EPD_OTP2, now));
    burst_frame(false);
    assert(epd_burst(false, now));
    assert(step() == EPD_RUNNING && control == 0x83);
    busy = true;
    now += 1000;
    assert(step() == EPD_TIMEOUT_DISCHARGE && !lines[EPD_POWER]);
    assert(strstr(epd_timeout_detail(EPD_TIMEOUT_DISCHARGE), "DISCHARGE"));
    busy = false;
    clean_base();
    assert(epd_trial(EPD_OTP2, now));
    burst_frame(false);
    memset(target, 0xA5, sizeof(target));
    epd_save_peer(target);
    drain(); /* 大面积替换不能跳过放电。 */
    assert(shutdowns == 3);
    clean_base();
    assert(epd_trial(EPD_PULSE9, now));
    for (unsigned i = 0; i < 5; ++i) {
        burst_frame(i != 0);
        assert(epd_refresh_info().count == i + 1 && epd_refresh_info().wave == EPD_PULSE9);
    }
    drain();
    assert(shutdowns == 4 && !analog && epd_stats(now).pending);
    clean_base();
    assert(!epd_trial(EPD_PULSE9, now)); /* 同一次启动只能试一轮。 */
    assert(epd_burst(true, now));
    burst_frame(false);
    assert(epd_refresh_info().wave == EPD_STANDARD);
    drain();
    puts("PASS  OTP2、限次短脉冲、原电压及补偿字节、放电超时与标准波形恢复");
}

/* 独立进程模拟一次冷启动，不能通过测试钩子清除实机的单轮限制。 */
static void test_fast_trial(enum epd_wave wave)
{
    epd_request(PAGE_BLACK);
    begin(0); finish(0, 0, 0, 200, 200);
    now += 2000;
    assert(epd_trial(wave, now));
    memcpy(target, badge_pixels, sizeof(target));
    ui_page(target);
    epd_fast_frame();
    begin(0);
    for (unsigned i=0; !triggered && i<300; ++i) assert(step()==EPD_RUNNING);
    assert(triggered && analog && control == (wave == EPD_PULSE9 ? 0x0CU : 0xFCU));
    assert(base[0]==5000 && base[1]==5000 && patch_bytes==0);
    assert(lut == (wave == EPD_PULSE9) && powered == lut);
    check_plane(0, target); check_plane(1, previous);
    busy=true; assert(step()==EPD_RUNNING);
    busy=false; assert(step()==EPD_SHOWN);
    epd_refresh_t r=epd_refresh_info();
    assert(r.fast && !r.warm && r.wave==wave && r.ready_ms==r.total_ms);
    assert(r.pixels==40000 && r.bytes<10300 && epd_stats(now).area==40000);
    drain();
    assert(!analog && shutdowns==1 && epd_stats(now).pending);
    assert(epd_stats(now).wait_ms>170000);
    begin(180000); finish(0, 0, 0, 200, 200);
    assert(!epd_stats(now).pending && !epd_stats(now).errors);
    printf("PASS  全幅差分 wave=%u，新旧双 RAM、单次触发、放电和强制清理\n", (unsigned)wave);
}

int main(int argc, char **argv)
{
    if (argc == 2 && !strcmp(argv[1],"clean")) {
        test_clean_candidate();
        return 0;
    }
    if (argc == 2) {
        assert(!strcmp(argv[1],"pulse9") || !strcmp(argv[1],"otp2"));
        test_fast_trial(!strcmp(argv[1],"pulse9") ? EPD_PULSE9 : EPD_OTP2);
        return 0;
    }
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
    assert(epd_stats(now).wait_ms == 300);
    now += 280; assert(step() == EPD_IDLE);
    begin(0);
    epd_request(PAGE_CARD); /* 发送中撤销方块，不改变正在刷新的快照。 */
    finish(1, 168, 8, 16, 16);
    assert(x0 == 21 && x1 == 22 && y0 == 23 && y1 == 8); /* 右上角，避免镜像到列 2、3 */
    memcpy(target, badge_pixels, 5000);
    begin(300); finish(2, 168, 8, 16, 16);
    epd_request(PAGE_CARD); now += 300; assert(step() == EPD_IDLE && !lines[EPD_POWER]);

    /* 跨字节 3 像素，行末填充位不能污染相邻点。 */
    assert(epd_patch(7, 0, 3, 2, (uint8_t[]){0x40, 0xA0}, 2));
    target[0] &= 0xFE; target[1] &= 0xBF; target[26] &= 0x7F;
    begin(0); finish(3, 0, 0, 16, 2);
    target[4999] &= 0xFE;
    epd_save_peer(target);
    assert(epd_peer_current());
    begin(300); finish(4, 192, 199, 8, 1);
    epd_save_peer(target); now += 300; assert(step() == EPD_IDLE);
    /* 取代等待整刷的大面积请求，窗口跨越 100 字节分块边界。 */
    epd_request(PAGE_BLACK); assert(step() == EPD_IDLE);
    assert(!epd_peer_current());
    epd_request(PAGE_PEER);
    assert(epd_peer_current());
    uint8_t strip[103] = {0};
    assert(epd_patch(0, 2, 8, 103, strip, sizeof(strip)));
    for (unsigned j = 2; j < 105; ++j) target[j * 25] = 0;
    begin(0); finish(5, 0, 2, 8, 103);
    assert(!strcmp(epd_stats(now).wait_reason, "clean-hard"));
    unsigned until = epd_stats(now).wait_ms;
    assert(until >= 750 && until <= 5000);
    now += until - 20; assert(step() == EPD_IDLE);
    begin(0); finish(0, 0, 0, 200, 200); /* 自动清残影 */
    epd_force_full();
    assert(epd_stats(now).wait_ms == 5000 && !strcmp(epd_stats(now).wait_reason, "full"));
    now += 4980; assert(step() == EPD_IDLE);
    begin(0); finish(0, 0, 0, 200, 200);
    epd_request(PAGE_CARD); memcpy(target, badge_pixels, 5000);
    begin(300); finish(1, 0, 0, 200, 200);
    assert(epd_refresh_info().windows == 3 && patch_bytes == 108);
    partial_timeout(false);
    partial_timeout(true);
    assert(epd_patch(168, 8, 16, 16, black, sizeof(black)));
    begin(300);
    for (unsigned i = 0; !epd_transfer_pending() && i < 10; ++i) assert(step() == EPD_RUNNING);
    assert(epd_transfer_pending());
    fail_write = true;
    assert(step() == EPD_SPI_ERROR && !lines[EPD_POWER] && !epd_transfer_pending());
    fail_write = false;
    epd_request(PAGE_CARD);
    epd_temperature(true, 25);
    assert(epd_stats(now).wait_ms == 180000);
    now += 179980; assert(step() == EPD_IDLE && !lines[EPD_POWER]);
    begin(0); finish(0, 0, 0, 200, 200);
    test_policy();
    test_retry();
    test_scattered();
    test_ui_pipeline();
    test_burst();
    test_adaptive();
    test_fast_recovery();
    test_interaction();
    test_waveforms();
    puts("PASS  多窗口、全幅差分、温度限制、面积清屏、最新页合并和有限重试");
    puts("PASS  SSD1681 连续传输、分段计时、SPI 故障断电及整刷恢复");
    puts("PASS  SSD1681 局刷窗口、掉电恢复、合并、字节边界、强制及周期整刷、超时恢复");
    return 0;
}
