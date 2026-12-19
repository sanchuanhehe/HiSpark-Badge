/**
 * @file
 * @brief 单任务 LVGL 名片、焦点组及 I1 分块传输。
 * @ingroup display
 */
#include "badge_ui.h"
#include "lvgl.h"
#include "epd.h"
#include "card.h"


extern const lv_image_dsc_t badge_image; /**< 课堂名片，含 I1 调色板。 */
extern const char *const badge_states[]; /**< 四项交流状态。 */
extern const char badge_hint[]; /**< 按键提示。 */

enum { SIDE = 200, NONE = PRESENCE_OFF, OPTIONS = NONE + 1, PALETTE = 8 };
static lv_display_t *display;
static lv_obj_t *menu, *tag, *hint, *choices[OPTIONS];
static lv_group_t *group;
static unsigned selected = NONE, frames;
static bool editing, browsing, unavailable;
static lv_obj_t *list, *title, *footer, *rows[PEOPLE_ROWS];
static unsigned page, pages = 1;
static uint32_t revision;
static uint64_t next_list;
static const people_t *model;
static uint32_t tick;
static uint32_t draw[(28 * 32 + PALETTE) / 4];
static bool failed;

static uint32_t ui_tick(void) { return tick; }

static void flush(lv_display_t *disp, const lv_area_t *area, uint8_t *map)
{
    /* I1 已按整字节扩展。跳过调色板，丢弃每行对齐填充，保留 MSB 在左。 */
    bool last = lv_display_flush_is_last(disp);
    unsigned stride = lv_display_get_buf_active(disp)->header.stride;
    if (!failed && !epd_ui_block(area->x1, area->y1, lv_area_get_width(area), lv_area_get_height(area),
                                 map + PALETTE, stride, last)) failed = true;
    if (last && !failed) ++frames;
    lv_display_flush_ready(disp);
}

static lv_obj_t *label(lv_obj_t *parent, const char *text)
{
    lv_obj_t *obj = lv_label_create(parent);
    lv_label_set_text_static(obj, text);
    return obj;
}

static unsigned focus(void)
{
    lv_obj_t *current = lv_group_get_focused(group);
    for (unsigned i = 0; i < OPTIONS; ++i) if (current == choices[i]) return i;
    return 0;
}

unsigned badge_ui_heap_peak(void)
{
    lv_mem_monitor_t mem;
    lv_mem_monitor(&mem);
    return (unsigned)mem.max_used;
}

bool badge_ui_active(void) { return editing || browsing; }
bool badge_ui_nearby(void) { return browsing; }
unsigned badge_ui_status(void) { return selected; }
unsigned badge_ui_frames(void) { return frames; }
const char *badge_ui_selection(void)
{
    unsigned i = editing ? focus() : selected;
    return i == NONE ? (editing ? "停止分享" : "未选择") : badge_states[i];
}

static void draw_list(uint64_t now)
{
    if (!model) return;
    pages = model->count ? (model->count + PEOPLE_ROWS - 1) / PEOPLE_ROWS : 1;
    if (page >= pages) page = pages - 1;
    lv_label_set_text_fmt(title, "附近的人  %u/%u%s 上下翻页", page + 1, pages, model->full ? "+" : "");
    for (unsigned i = 0; i < PEOPLE_ROWS; ++i) {
        unsigned n = page * PEOPLE_ROWS + i;
        if (n < model->count) {
            const person_t *p = &model->people[n];
            lv_label_set_text_fmt(rows[i], "%08X  %s", (unsigned)p->id, badge_states[p->state]);
        } else if (!i) lv_label_set_text_static(rows[i], unavailable ? "星闪不可用" : "暂无分享");
        else lv_label_set_text_static(rows[i], "");
    }
    lv_label_set_text_fmt(footer, "我 %08X  B返回", (unsigned)model->self);
    revision = model->revision;
    next_list = now + 1000;
}

static void draw_tag(void)
{
    lv_obj_set_flag(tag, LV_OBJ_FLAG_HIDDEN, selected == NONE && !unavailable);
    if (unavailable) lv_label_set_text_static(tag, "星闪异常");
    else if (selected != NONE) lv_label_set_text_static(tag, badge_states[selected]);
}

void badge_ui_sync(const people_t *people, unsigned state, uint64_t now)
{
    model = people;
    tick = (uint32_t)now;
    bool changed = selected != state || unavailable != model->unavailable;
    selected = state;
    unavailable = model->unavailable;
    if (changed) draw_tag();
    if (browsing && model->revision != revision && now >= next_list) draw_list(now);
    else if (!changed || !epd_ui_current()) return;
    lv_refr_now(display);
}

void badge_ui_action(enum ui_action action, uint64_t now)
{
    tick = (uint32_t)now;
    if (action == UI_NEARBY) {
        browsing = true; editing = false; page = 0;
    } else if (browsing && (action == UI_NEXT || action == UI_PREV)) {
        page = (page + (action == UI_NEXT ? 1 : pages - 1)) % pages;
    } else browsing = false;
    lv_obj_set_flag(list, LV_OBJ_FLAG_HIDDEN, !browsing);
    if (browsing) draw_list(now);
    switch (action) {
        case UI_NEARBY: break;
        case UI_CLEAR: selected = NONE; editing = false; break;
        case UI_CARD: case UI_BACK: editing = false; break;
        case UI_MENU:
            editing = true;
            lv_obj_remove_flag(menu, LV_OBJ_FLAG_HIDDEN);
            lv_group_focus_obj(choices[selected == NONE ? 0 : selected]);
            break;
        case UI_NEXT: if (editing) lv_group_focus_next(group); break;
        case UI_PREV: if (editing) lv_group_focus_prev(group); break;
        case UI_OK:
            if (editing) selected = focus();
            editing = false;
            break;
    }
    if (editing) lv_label_set_text_static(hint, focus() == NONE ? "A 确认停止  B 返回" : badge_hint);
    lv_obj_set_flag(menu, LV_OBJ_FLAG_HIDDEN, !editing);
    if (!browsing) draw_tag();
    /* 无标签名片与预生成的 I1 完全相同。保留 LVGL 的首次绘制和所有动态覆盖层。
     * 仍经 UI 提交入口覆盖完整待显示页，避免诊断页或对端图残留。 */
    if (frames && !failed && !editing && !browsing && selected == NONE && !unavailable &&
        (action == UI_CARD || action == UI_BACK || action == UI_CLEAR) &&
        epd_ui_block(0, 0, SIDE, SIDE, badge_pixels, SIDE / 8, true)) {
        ++frames;
        return;
    }
    /* 诊断页和星闪页可绕开 LVGL。显式回到名片时必须重新提交完整底图。 */
    if (failed || !epd_ui_current() || action == UI_CARD || action == UI_BACK || action == UI_CLEAR)
        lv_obj_invalidate(lv_display_get_screen_active(display));
    failed = false;
    lv_refr_now(display);
}

bool badge_ui_init(uint64_t now)
{
    lv_init();
    lv_tick_set_cb(ui_tick);
    display = lv_display_create(SIDE, SIDE);
    if (!display) return false;
    lv_display_set_color_format(display, LV_COLOR_FORMAT_I1);
    lv_display_set_buffers(display, draw, NULL, sizeof(draw), LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(display, flush);
    lv_obj_t *screen = lv_display_get_screen_active(display);
    lv_obj_remove_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(screen, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    lv_obj_set_style_text_color(screen, lv_color_black(), 0);
    lv_obj_t *photo = lv_image_create(screen);
    lv_image_set_src(photo, &badge_image);
    tag = label(screen, "");
    lv_obj_set_pos(tag, 84, 8);
    menu = lv_obj_create(screen);
    lv_obj_remove_flag(menu, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(menu, SIDE, 164);
    lv_obj_set_pos(menu, 0, 36);
    lv_obj_set_style_bg_color(menu, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(menu, LV_OPA_COVER, 0);
    group = lv_group_create();
    lv_group_set_wrap(group, true);
    for (unsigned i = 0; i < OPTIONS; ++i) {
        lv_obj_t *o = choices[i] = lv_obj_create(menu);
        lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_size(o, 94, 34);
        lv_obj_set_pos(o, i == NONE ? 53 : 4 + (i % 2) * 98, 8 + (i / 2) * 42);
        lv_obj_set_style_border_color(o, lv_color_black(), 0);
        lv_obj_set_style_border_width(o, 2, LV_STATE_FOCUSED);
        lv_obj_center(label(o, i == NONE ? "停止分享" : badge_states[i]));
        lv_group_add_obj(group, o);
    }
    hint = label(menu, badge_hint);
    lv_obj_align(hint, LV_ALIGN_CENTER, 0, 64);
    list = lv_obj_create(screen);
    lv_obj_set_size(list, SIDE, SIDE);
    lv_obj_remove_flag(list, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(list, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(list, LV_OPA_COVER, 0);
    title = label(list, "");
    lv_obj_set_pos(title, 10, 6);
    for (unsigned i = 0; i < PEOPLE_ROWS; ++i) {
        rows[i] = label(list, "");
        lv_obj_set_pos(rows[i], 10, 36 + 28 * i);
    }
    footer = label(list, "");
    lv_obj_set_pos(footer, 10, 178);
    badge_ui_action(UI_CARD, now);
    return frames != 0;
}
