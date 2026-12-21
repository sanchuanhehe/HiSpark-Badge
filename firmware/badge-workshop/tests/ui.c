/* 使用真正的 LVGL I1 软件绘制和模拟面板收件箱。 */
#include "badge_ui.h"
#include "epd.h"
#include "card.h"
#include "lvgl.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static uint8_t frame[5000], first[5000];
static unsigned submissions;

static unsigned chunks, first_row;
static bool owner;
bool epd_ui_current(void) { return owner; }

bool epd_ui_block(unsigned x, unsigned y, unsigned width, unsigned height,
                  const uint8_t *data, unsigned stride, bool last)
{
    assert(!(x % 8) && !(width % 8) && x + width <= 200 && y + height <= 200);
    bool direct = data == badge_pixels + 36 * 25;
    if (direct) assert(owner && !x && y == 36 && width == 200 && height == 164 && stride == 25 && last);
    else assert(stride == (width / 8 + 3) / 4 * 4);
    if (!owner) {
        assert(!x && width == 200 && y == first_row && last == (y + height == 200));
        first_row += height;
    }
    for (unsigned i = 0; i < height; ++i)
        memcpy(frame + (y + i) * 25 + x / 8, data + i * stride, width / 8);
    ++chunks;
    if (last) {
        if (!owner && !direct) assert(chunks > 1);
        owner = true;
        first_row = chunks = 0;
        ++submissions;
    }
    return true;
}

static FILE *preview;
static uint8_t card[5000];

static void check_battery_only(const uint8_t *baseline)
{
    assert(memcmp(frame, baseline, sizeof(frame)));
    for (unsigned i = 0; i < sizeof(frame); ++i) {
        unsigned col = i % 25, row = i / 25;
        if (row < 6 || row >= 25 || col < 19 || col >= 24) assert(frame[i] == baseline[i]);
    }
}

static void save(void)
{
    if (preview) assert(fwrite(frame, 1, sizeof(frame), preview) == sizeof(frame));
}

int main(int argc, char **argv)
{
    if (argc == 2) { preview = fopen(argv[1], "wb"); assert(preview); }
    assert(badge_ui_init(100));
    check_battery_only(badge_pixels);
    badge_ui_battery(87, 110);
    check_battery_only(badge_pixels);
    memcpy(card, frame, sizeof(card));
    badge_ui_battery(87, 115);
    save();
    assert(submissions == 2);
    badge_ui_action(UI_MENU, 200);
    save();
    assert(submissions == 3 && badge_ui_active() && !strcmp(badge_ui_selection(), "空闲"));
    memcpy(first, frame, sizeof(frame));
    badge_ui_action(UI_NEXT, 300);
    save();
    assert(submissions == 4 && memcmp(frame, first, sizeof(frame)));
    assert(!strcmp(badge_ui_selection(), "正在交流"));
    badge_ui_action(UI_PREV, 400);
    assert(!memcmp(first, frame, sizeof(frame)));
    badge_ui_action(UI_PREV, 450);
    assert(!strcmp(badge_ui_selection(), "停止分享"));
    badge_ui_action(UI_PREV, 500);
    assert(!strcmp(badge_ui_selection(), "求合作"));
    badge_ui_action(UI_OK, 600);
    save();
    assert(!badge_ui_active() && !strcmp(badge_ui_selection(), "求合作"));
    assert(memcmp(frame, card, 5000) && !memcmp(frame + 750, card + 750, 4250));
    memcpy(first, frame, sizeof(frame));
    badge_ui_action(UI_MENU, 700);
    badge_ui_action(UI_NEXT, 750);
    assert(!strcmp(badge_ui_selection(), "停止分享"));
    badge_ui_action(UI_NEXT, 800);
    assert(!strcmp(badge_ui_selection(), "空闲"));
    badge_ui_action(UI_BACK, 900);
    assert(!memcmp(first, frame, sizeof(frame)));
    for (unsigned i = 0; i < 64; ++i) {
        badge_ui_action(UI_MENU, 1000 + i * 3);
        badge_ui_action(UI_NEXT, 1001 + i * 3);
        badge_ui_action(UI_BACK, 1002 + i * 3);
        assert(!memcmp(first, frame, sizeof(frame)));
    }
    owner = false;
    memset(frame, 0, sizeof(frame));
    badge_ui_action(UI_MENU, 1350);
    badge_ui_action(UI_CLEAR, 1400);
    assert(!memcmp(frame, card, 5000));
    people_t view = {.self=0x1234ab};
    badge_ui_sync(&view,PRESENCE_OFF,1450);
    badge_ui_action(UI_NEARBY,1500);
    assert(badge_ui_nearby()); save();
    unsigned before = submissions;
    for (unsigned i=0; i<7; ++i) view.people[i]=(person_t){.id=0x12345670+i,.state=i%4};
    view.count=7; ++view.revision;
    badge_ui_sync(&view,PRESENCE_OFF,1800);
    assert(submissions==before);
    badge_ui_sync(&view,PRESENCE_OFF,2500);
    assert(submissions==before+1); save();
    memcpy(first,frame,sizeof(frame));
    badge_ui_action(UI_NEXT,2600); save();
    assert(memcmp(first,frame,sizeof(frame)));
    view.count=5; ++view.revision;
    badge_ui_sync(&view,PRESENCE_OFF,3700);
    badge_ui_action(UI_BACK,3800);
    assert(!badge_ui_active() && !memcmp(frame,card,5000));
    badge_ui_action(UI_MENU,3900);
    badge_ui_action(UI_PREV,4000);
    badge_ui_action(UI_OK,4100);
    assert(badge_ui_status()==PRESENCE_OFF);
    badge_ui_action(UI_MENU,4200); badge_ui_action(UI_OK,4300);
    assert(badge_ui_status()==0);
    badge_ui_sync(&view,PRESENCE_OFF,4400);
    assert(badge_ui_status()==PRESENCE_OFF && !memcmp(frame,card,5000));
    owner = false;
    memset(frame, 0, sizeof(frame));
    badge_ui_action(UI_CARD,4500);
    assert(owner && !memcmp(frame,card,5000));
    view.unavailable=true;
    badge_ui_sync(&view,PRESENCE_OFF,4600);
    badge_ui_action(UI_CARD,4700);
    assert(memcmp(frame,card,5000));
    view.unavailable=false;
    badge_ui_sync(&view,1,4800);
    badge_ui_action(UI_CARD,4900);
    assert(memcmp(frame,card,5000));
    badge_ui_action(UI_CLEAR,5000);
    assert(!memcmp(frame,card,5000));
    before = submissions;
    badge_ui_battery(100, 5010);
    assert(submissions == before + 1);
    check_battery_only(card);
    badge_ui_sync(&view, 2, 5020);
    save();
    badge_ui_action(UI_CLEAR, 5030);
    badge_ui_battery(10, 5040);
    check_battery_only(card);
    assert(frame[8 * 25 + 19] == 0); /* 10% 时边框内侧也为黑底。 */
    save();
    badge_ui_battery(0, 5050);
    check_battery_only(card);
    save();
    badge_ui_battery(-1, 5060);
    check_battery_only(card);
    assert(frame[8 * 25 + 19] != 0);
    save();
    before = submissions;
    badge_ui_battery(101, 5070);
    assert(submissions == before);
    owner = false;
    memset(frame, 0, sizeof(frame));
    badge_ui_battery(87, 5080);
    assert(submissions == before && frame[0] == 0);
    badge_ui_action(UI_CARD, 5090);
    assert(!memcmp(frame,card,5000));
    badge_ui_action(UI_NEARBY, 5100);
    before = submissions;
    badge_ui_battery(5, 5110);
    assert(submissions == before);
    badge_ui_action(UI_BACK, 5120);
    check_battery_only(card);
    badge_ui_action(UI_MENU, 5130);
    badge_ui_battery(87, 5140);
    badge_ui_action(UI_BACK, 5150);
    assert(!memcmp(frame,card,5000));
    for (int pct = 0; pct <= 100; ++pct) {
        memcpy(first, frame, sizeof(first));
        badge_ui_battery(pct, 5200 + pct);
        check_battery_only(first);
        assert((frame[8 * 25 + 19] == 0) == (pct <= 10));
    }
    puts("PASS  电量局部更新、低电量、无读数、对端隔离、菜单和附近页恢复");
    lv_mem_monitor_t mem;
    lv_mem_monitor(&mem);
    fprintf(stderr, "PASS LVGL I1, frames=%u heap_peak=%u free=%u\n",
            submissions, (unsigned)mem.max_used, (unsigned)mem.free_size);
    if (preview) fclose(preview);
    lv_deinit();
    return 0;
}
