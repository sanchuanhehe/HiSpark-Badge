#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "board_io.h"
#include "epd.h"
#include "gauge.h"
#include "card.h"

static bool lines[4], busy, saw_sleep, bus_ok = true;
static unsigned cmd, frames[2], tick_count, starts;
static uint8_t regs[16] = {[0x0A]=0xC0};
static uint64_t now;

void board_epd_line(enum epd_line line, bool value) { lines[line] = value; }
bool board_epd_busy(void) { return busy; }
void board_epd_bytes(const uint8_t *src, unsigned len)
{
    assert(lines[EPD_POWER] && !lines[EPD_SELECT]);
    if (!lines[EPD_DC]) { assert(len == 1); cmd = src[0]; return; }
    if (cmd == 0x24) {
        if (starts == 0) assert(memcmp(src, badge_pixels + frames[0], len) == 0);
        if (starts == 1) for (unsigned i = 0; i < len; ++i) assert(src[i] == 0);
        if (starts >= 3) for (unsigned i=0;i<len;i++) assert(src[i] == (starts == 3 ? 0x35 : 0xCA));
        frames[0] += len;
    }
    if (cmd == 0x26) frames[1] += len;
    if (cmd == 0x10) saw_sleep = true;
}
bool board_i2c_read(uint8_t reg, uint8_t *dst, unsigned n)
{
    if (!bus_ok) return false;
    assert(reg + n <= sizeof(regs)); memcpy(dst, regs + reg, n); return true;
}
bool board_i2c_write(uint8_t reg, uint8_t value) { regs[reg] = value; return bus_ok; }
bool board_battery_alert(void) { return false; }

static enum epd_result step(void) { tick_count++; now += 10; return epd_tick(now); }

int main(void)
{
    assert(!keys_pressed(1) && !keys_pressed(0));
    assert(!keys_pressed(3) && !keys_pressed(3) && keys_pressed(3) == 3);
    assert(!keys_pressed(3)); for (unsigned i=0;i<3;i++) assert(!keys_pressed(0));
    assert(!keys_pressed(2) && !keys_pressed(2) && keys_pressed(2) == 2);
    assert(gauge_wake() && regs[0x0A]==0);
    regs[2]=0x30; regs[3]=0x00; regs[4]=51; regs[5]=128; regs[6]=0x81; regs[8]=2;
    gauge_sample_t s; assert(gauge_read(&s) && s.millivolts==3748 && s.soc_256==51*256+128);
    assert(s.alert && s.profile_loaded && gauge_clear_alert() && regs[6]==1);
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
    now+=11000; assert(step()==EPD_TIMEOUT && !lines[EPD_POWER]);
    starts++; now+=180000; epd_request(PAGE_WHITE); busy=false;
    enum epd_result result=EPD_IDLE;
    for(unsigned i=0;i<1500 && result!=EPD_TIMEOUT;i++) result=step();
    assert(result==EPD_TIMEOUT && !lines[EPD_POWER]); /* BUSY stuck low */
    /* 上一张对端图在刷新途中收到新图：两次整刷各自使用一张完整快照。 */
    uint8_t peer[5000];
    memset(peer, 0x35, sizeof(peer)); epd_save_peer(peer);
    for (starts=3; starts<=4; starts++) {
        now+=180000; frames[0]=frames[1]=0; busy=false;
        for (unsigned i=0;i<350 && frames[1]<5000;i++) {
            step();
            if (starts==3 && frames[0]==100) {
                memset(peer, 0xCA, sizeof(peer)); epd_save_peer(peer);
            }
        }
        assert(frames[0]==5000 && frames[1]==5000);
        busy=true; step(); busy=false; step(); step(); assert(step()==EPD_SHOWN);
    }
    puts("PASS  SSD1681 帧数据、忙时合并与断电，七键去抖，CW2015 读数及告警");
    return 0;
}
