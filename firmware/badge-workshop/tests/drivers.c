#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "board_io.h"
#include "keys.h"
#include "epd.h"
#include "gauge.h"
#include "card.h"

static bool lines[4], busy, saw_sleep, bus_ok = true;
static unsigned cmd, frames[2], tick_count, starts;
static uint8_t regs[16] = {[0x0A]=0xC0};
static uint64_t now;
static uint8_t peer_pattern[5000];

/* 按像素坐标独立核对 SPI 数据，覆盖四角、字节内位序和跨块换行。 */
static void check_scan_order(const uint8_t *src, unsigned len, const uint8_t *image)
{
    assert(frames[0] + len <= 5000);
    for (unsigned i = 0; i < len * 8; ++i) {
        unsigned pixel = frames[0] * 8 + i;
        unsigned x = pixel % 200, y = 199 - pixel / 200;
        unsigned expected = (image[y * 25 + x / 8] >> (7 - x % 8)) & 1U;
        assert(((src[i / 8] >> (7 - i % 8)) & 1U) == expected);
    }
}

void board_epd_line(enum epd_line line, bool value) { lines[line] = value; }
uint64_t board_epd_us(void) { return now * 1000; }
bool board_epd_busy(void) { return busy; }
bool board_epd_bytes(const uint8_t *src, unsigned len)
{
    assert(lines[EPD_POWER] && !lines[EPD_SELECT]);
    if (!lines[EPD_DC]) { assert(len == 1); cmd = src[0]; return true; }
    if (cmd == 0x24) {
        if (starts == 0) check_scan_order(src, len, badge_pixels);
        else if (starts == 3) check_scan_order(src, len, peer_pattern);
        else {
            uint8_t fill = starts == 1 ? 0 : starts == 2 ? 0xFF : 0xCA;
            for (unsigned i = 0; i < len; ++i) assert(src[i] == fill);
        }
        frames[0] += len;
    }
    if (cmd == 0x26) {
        for (unsigned i = 0; i < len; ++i) assert(src[i] == 0xFF);
        frames[1] += len;
    }
    if (cmd == 0x10) saw_sleep = true;
    return true;
}
bool board_i2c_read(uint8_t reg, uint8_t *dst, unsigned n)
{
    if (!bus_ok) return false;
    assert(reg + n <= sizeof(regs)); memcpy(dst, regs + reg, n); return true;
}
bool board_i2c_write(uint8_t reg, uint8_t value) { regs[reg] = value; return bus_ok; }
bool board_battery_alert(void) { return false; }

static enum epd_result step(void) { tick_count++; now += 10; return epd_tick(now); }

static void expect_timeout(enum epd_result expected, const char *detail)
{
    enum epd_result result = EPD_RUNNING;
    for (unsigned i = 0; i < 1100 && result == EPD_RUNNING; ++i) result = step();
    assert(result == expected && !lines[EPD_POWER]);
    assert(epd_timeout_detail(result) && strcmp(epd_timeout_detail(result), detail) == 0);
    assert(step() == EPD_IDLE);
}

/* 在硬复位释放、软件复位命令或加载波形命令后，将 BUSY 保持为高。 */
static void init_timeout(unsigned after_cmd, enum epd_result expected, const char *detail)
{
    busy = false;
    cmd = 0;
    epd_request(PAGE_WHITE);
    assert(step() == EPD_IDLE); /* 超时后仍要遵守整刷间隔 */
    now += 180000;
    assert(step() == EPD_RUNNING && lines[EPD_POWER]);
    for (unsigned i = 0; i < 20 && cmd != after_cmd; ++i) assert(step() == EPD_RUNNING);
    assert(cmd == after_cmd);
    busy = true;
    expect_timeout(expected, detail);
    assert(cmd == after_cmd);
}

int main(void)
{
    assert(!epd_timeout_detail(EPD_IDLE) && !epd_timeout_detail(EPD_RUNNING) &&
           !epd_timeout_detail(EPD_SHOWN));
    assert(!keys_pressed(1) && !keys_pressed(0));
    assert(!keys_pressed(3) && !keys_pressed(3) && keys_pressed(3) == 3);
    assert(!keys_pressed(3)); for (unsigned i=0;i<3;i++) assert(!keys_pressed(0));
    assert(!keys_pressed(2) && !keys_pressed(2) && keys_pressed(2) == 2);
    assert(gauge_wake() && regs[0x0A]==0);
    regs[2]=0x30; regs[3]=0x00; regs[4]=51; regs[5]=128; regs[6]=0x81; regs[8]=2;
    gauge_sample_t s; assert(gauge_read(&s) && s.millivolts==3748 && s.soc_256==51*256+128);
    assert(s.alert && s.profile_loaded && gauge_clear_alert() && regs[6]==1);
    assert(gauge_percent(&s)==51 && gauge_percent(NULL)==-1);
    regs[8]=0; regs[4]=100; regs[5]=0;
    assert(gauge_read(&s) && !s.profile_loaded && gauge_percent(&s)==100);
    regs[4]=101; assert(!gauge_read(&s));
    regs[4]=0; assert(gauge_read(&s) && gauge_percent(&s)==0);
    regs[2]=0; assert(gauge_read(&s) && gauge_percent(&s)==-1);
    regs[2]=0x3f; assert(gauge_read(&s) && gauge_percent(&s)==-1);
    bus_ok=false; assert(!gauge_wake() && !gauge_read(&s)); bus_ok=true;
    epd_request(PAGE_CARD);
    while (frames[1] < 5000 && tick_count < 400) step();
    assert(frames[0]==5000 && frames[1]==5000);
    busy=true; step(); epd_request(PAGE_WHITE); epd_request(PAGE_BLACK); step();
    assert(!saw_sleep && lines[EPD_POWER]);
    busy=false; step(); step(); assert(step()==EPD_SHOWN && !lines[EPD_POWER] && saw_sleep);
    assert(step()==EPD_IDLE); starts++; now+=180000; assert(step()==EPD_RUNNING);
    frames[0]=frames[1]=0; saw_sleep=false;
    for (unsigned i=0;i<300 && frames[1]<5000;i++) step();
    assert(frames[0]==5000 && frames[1]==5000);  /* 忙时先排白再排黑，实际传黑 */
    busy=true; for (unsigned i=0;i<10;i++) step();
    expect_timeout(EPD_TIMEOUT_REFRESH_RELEASE, "stage=REFRESH busy=1 wait=low");
    starts++; now+=180000; epd_request(PAGE_WHITE); busy=false;
    frames[0]=frames[1]=0;
    for (unsigned i=0; i<300 && frames[1]<5000; ++i) step();
    assert(frames[1]==5000);
    expect_timeout(EPD_TIMEOUT_REFRESH_ASSERT, "stage=REFRESH busy=0 wait=high");
    init_timeout(0, EPD_TIMEOUT_RESET_HIGH, "stage=RESET_HIGH busy=1 wait=low");
    init_timeout(0x12, EPD_TIMEOUT_SOFT_RESET, "stage=SOFT_RESET busy=1 wait=low");
    init_timeout(0x20, EPD_TIMEOUT_LOAD_OTP, "stage=LOAD_OTP busy=1 wait=low");
    busy=false;
    puts("PASS  SSD1681 三个初始化阶段、刷新未见高电平和未释放共五种超时诊断");
    /* 上一张对端图在刷新途中收到新图：两次整刷各自使用一张完整快照。 */
    for (unsigned i = 0; i < sizeof(peer_pattern); i++) peer_pattern[i] = (uint8_t)(i * 37 + i / 25);
    peer_pattern[0] = 0x80; peer_pattern[24] = 0x03;
    peer_pattern[4975] = 0xE0; peer_pattern[4999] = 0x0F;
    epd_save_peer(peer_pattern);
    for (starts=3; starts<=4; starts++) {
        now+=180000; frames[0]=frames[1]=0; busy=false;
        for (unsigned i=0;i<350 && frames[1]<5000;i++) {
            step();
            if (starts==3 && frames[0]==100) {
                uint8_t next_peer[5000];
                memset(next_peer, 0xCA, sizeof(next_peer)); epd_save_peer(next_peer);
                epd_force_full(); /* 本用例检查整刷快照。自动差分另在 epd_partial.c 验证。 */
            }
        }
        assert(frames[0]==5000 && frames[1]==5000);
        busy=true; step(); busy=false; step(); step(); assert(step()==EPD_SHOWN);
    }
    puts("PASS  SSD1681 本机和对端名片 横向保序、纵向倒序逐像素校验、黑白页、忙时合并与断电，七键去抖，CW2015 读数及告警");
    return 0;
}
