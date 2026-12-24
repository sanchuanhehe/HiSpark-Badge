/**
 * @file
 * @brief 单任务调度按键、面板、星闪会话和电量采样。
 * @ingroup application
 */
#include "panel_task.h"
#include "badge_ui.h"
#include "board_io.h"
#include "keys.h"
#include "epd.h"
#include "radio.h"
#include "radio_sdk.h"
#include "gauge.h"
#include "soc_osal.h"
#include "tcxo.h"

/* AT 与按键共用一个硬件任务；I²C 和屏幕事务不会交错。 */
static bool queued, ready;
static enum panel_command mailbox;

static int mailbox_value;
static unsigned replaced;

static bool page_command(enum panel_command cmd)
{
    return cmd == DIAG_CARD || cmd == DIAG_WHITE || cmd == DIAG_BLACK ||
           cmd == DIAG_FAST || cmd == DIAG_PARTIAL || cmd == DIAG_MULTI;
}

static bool post(enum panel_command cmd, int value)
{
    unsigned long flags = osal_irq_lock();
    bool accepted = ready && (!queued || (page_command(mailbox) && page_command(cmd)));
    if (accepted) {
        if (queued) ++replaced;
        mailbox = cmd;
        mailbox_value = value;
        queued = true;
    }
    osal_irq_restore(flags);
    return accepted;
}

bool panel_post(enum panel_command command) { return post(command, 0); }
bool panel_post_temperature(int celsius) { return post(DIAG_TEMP, celsius); }

static bool take_command(enum panel_command *command, int *value)
{
    unsigned long flags = osal_irq_lock();
    bool present = queued;
    if (present) { *command = mailbox; *value = mailbox_value; queued = false; }
    osal_irq_restore(flags);
    return present;
}

static void report_screen(void)
{
    epd_stats_t s = epd_stats(uapi_tcxo_get_ms());
    unsigned long flags = osal_irq_lock();
    unsigned dropped = replaced;
    osal_irq_restore(flags);
    osal_printk("[epd] full=%u partial=%u area=%u merged=%u skipped=%u errors=%u last_error=%u\r\n",
                s.full, s.partial, s.area, s.merged + dropped, s.skipped, s.errors, (unsigned)s.last_error);
    osal_printk("[epd] burst=%u rail=%u\r\n", (unsigned)s.burst, (unsigned)s.rail);
    osal_printk("[epd] pending=%u wait_ms=%u blocked=%u retry=%u stopped=%u reason=%s\r\n",
                (unsigned)s.pending, s.wait_ms, (unsigned)s.blocked, (unsigned)s.retry, (unsigned)s.stopped,
                s.wait_reason);
}

static bool ui_ready;
static uint64_t browse_until;

static void ui_action(enum ui_action action, uint64_t now)
{
    if (!ui_ready) {
        if (action == UI_CARD) epd_request(PAGE_CARD);
        return;
    }
    if ((action == UI_MENU || action == UI_NEARBY) && radio_engaged()) {
        osal_printk("[ui] radio busy\r\n");
        return;
    }
    bool was_near = badge_ui_nearby();
    bool confirm = action == UI_OK && badge_ui_active() && !was_near;
    unsigned frames = badge_ui_frames();
    badge_ui_action(action, now);
    if (badge_ui_frames() != frames) epd_input(now);
    if (confirm || action == UI_CLEAR) radio_share(badge_ui_status(), now);
    if (was_near != badge_ui_nearby()) radio_browse(badge_ui_nearby());
    if (badge_ui_nearby()) browse_until = now + 60000;
    osal_printk("[ui] page=%s selected=%s frames=%u heap_peak=%u\r\n",
                badge_ui_nearby() ? "nearby" : (badge_ui_active() ? "menu" : "card"), badge_ui_selection(),
                badge_ui_frames(), badge_ui_heap_peak());
}

/* 选择器从不发起连接或替用户同意交换。B 的取消优先级最高。 */
static void handle_keys(uint8_t keys, uint64_t now)
{
    if (keys & (1U << KEY_B)) {
        board_accessory(false);
        if (badge_ui_active()) ui_action(UI_BACK, now);
        else if (epd_peer_current() && !radio_engaged()) ui_action(UI_CARD, now);
        else radio_command(RADIO_B, now);
    } else if (badge_ui_active()) {
        if (keys & ((1U << KEY_CENTER) | (1U << KEY_A))) ui_action(UI_OK, now);
        else if (keys & ((1U << KEY_DOWN) | (1U << KEY_RIGHT))) ui_action(UI_NEXT, now);
        else if (keys & ((1U << KEY_UP) | (1U << KEY_LEFT))) ui_action(UI_PREV, now);
    } else if (keys & (1U << KEY_A)) radio_command(RADIO_A, now);
    else if (keys & (1U << KEY_RIGHT)) radio_command(RADIO_RIGHT, now);
    else if (keys & (1U << KEY_LEFT)) radio_command(RADIO_PEER, now);
    else if (keys & (1U << KEY_DOWN)) ui_action(UI_MENU, now);
    else if (keys & (1U << KEY_UP)) ui_action(UI_NEARBY, now);
    else if (keys & (1U << KEY_CENTER)) ui_action(UI_CARD, now);
}

static int panel_loop(void *arg)
{
    (void)arg;
    if (!board_init()) {
        osal_printk("[badge] board GPIO setup failed\r\n");
        return -1;
    }
    bool gauge_ready = gauge_wake();
    uint64_t battery_due = 0, led_until = 0;
    unsigned previous_led = 0;
    ui_ready = badge_ui_init(uapi_tcxo_get_ms());
    if (!ui_ready) epd_request(PAGE_CARD);
    osal_printk("[ui] lvgl ready=%u heap_peak=%u\r\n", (unsigned)ui_ready,
                ui_ready ? badge_ui_heap_peak() : 0);
    unsigned long flags = osal_irq_lock();
    ready = true;
    osal_irq_restore(flags);
    for (;;) {
        uint64_t now = uapi_tcxo_get_ms();
        radio_tick(now);
        if (ui_ready) {
            if (badge_ui_nearby() && now >= browse_until) ui_action(UI_BACK, now);
            badge_ui_sync(radio_people(), radio_selected(), now);
        }
        enum panel_command cmd = DIAG_CARD;
        int value = 0;
        if (take_command(&cmd, &value)) {
            if (badge_ui_active() && (cmd == DIAG_INVITE || cmd == DIAG_LISTEN ||
                cmd == DIAG_PEER || cmd == DIAG_WHITE || cmd == DIAG_BLACK ||
                cmd == DIAG_PARTIAL || cmd == DIAG_MULTI)) ui_action(UI_BACK, now);
            switch (cmd) {
                case DIAG_CLEAR: ui_action(UI_CLEAR, now); break;
                case DIAG_NEARBY: ui_action(UI_NEARBY, now); break;
                case DIAG_MENU: ui_action(UI_MENU, now); break;
                case DIAG_UP: ui_action(UI_PREV, now); break;
                case DIAG_DOWN: ui_action(UI_NEXT, now); break;
                case DIAG_OK: ui_action(UI_OK, now); break;
                case DIAG_BACK: ui_action(UI_BACK, now); break;
                case DIAG_RED: case DIAG_GREEN: case DIAG_BLUE:
                    board_rgb(4U >> (unsigned)cmd); led_until = now + 1500; break;
                case DIAG_CARD: ui_action(UI_CARD, now); break;
                case DIAG_WHITE: epd_request(PAGE_WHITE); break;
                case DIAG_BLACK: epd_request(PAGE_BLACK); break;
                case DIAG_CLEAN_TEST:
                    osal_printk("[epd] CLEAN_FAST accepted=%u\r\n", (unsigned)epd_clean_trial(now));
                    break;
                case DIAG_OTP2: case DIAG_PULSE9: {
                    enum epd_wave wave = cmd == DIAG_OTP2 ? EPD_OTP2 : EPD_PULSE9;
                    bool accepted = epd_trial(wave, now);
                    osal_printk("[epd] wave=%u accepted=%u\r\n", (unsigned)wave, (unsigned)accepted);
                    break;
                }
                case DIAG_BURST: case DIAG_STOP:
                    if (!epd_burst(cmd == DIAG_BURST, now)) osal_printk("[epd] burst rejected\r\n");
                    report_screen();
                    break;
                case DIAG_EPD: report_screen(); break;
                case DIAG_TEMP: case DIAG_AUTO_TEMP:
                    epd_temperature(cmd == DIAG_TEMP, value);
                    if (cmd == DIAG_TEMP) osal_printk("[epd] input_c=%d\r\n", value);
                    else osal_printk("[epd] temperature input cleared\r\n");
                    report_screen();
                    break;
                case DIAG_FAST: ui_action(UI_CARD, now); epd_fast_frame(); break;
                case DIAG_MULTI: case DIAG_PARTIAL: {
                    static const uint8_t square[32] = {0};
                    if (!epd_patch(168, 8, 16, 16, square, sizeof(square)) ||
                        (cmd == DIAG_MULTI && !epd_patch(8, 176, 16, 16, square, sizeof(square))))
                        osal_printk("[epd] patch rejected\r\n");
                    break;
                }
                case DIAG_FULL: epd_force_full(); break;
                case DIAG_GAUGE: battery_due = 0; break;
                case DIAG_ACC_ON: case DIAG_ACC_OFF:
                    osal_printk("[accessory] enable=%u\r\n", (unsigned)board_accessory(cmd == DIAG_ACC_ON)); break;
                case DIAG_INVITE: radio_command(RADIO_INVITE, now); break;
                case DIAG_LISTEN: radio_command(RADIO_LISTEN, now); break;
                case DIAG_ACCEPT: radio_command(RADIO_ACCEPT, now); break;
                case DIAG_CANCEL: radio_command(RADIO_B, now); break;
                case DIAG_NEXT: radio_command(RADIO_NEXT, now); break;
                case DIAG_STATUS:
                    radio_command(RADIO_STATUS, now);
                    radio_sdk_scan_report();
                    break;
                case DIAG_PEER: radio_command(RADIO_PEER, now); break;
                case DIAG_SAO: {
                    bool first = false, second = false;
                    if (board_sao(0, &first) && board_sao(1, &second))
                        osal_printk("[sao] IO1=%u IO2=%u\r\n", (unsigned)first, (unsigned)second);
                    else osal_printk("[sao] accessory rail off\r\n");
                    break;
                }
            }
        }
        uint8_t keys = keys_pressed(board_raw_keys());
        if (keys) {
            osal_printk("[badge] keys=%02x\r\n", keys);
            board_rgb((keys & (1U << KEY_B)) ? 4 : 2);
            led_until = now + 180;
            if (!badge_ui_active() && (keys & (1U << KEY_DOWN))) battery_due = 0;
            handle_keys(keys, now);
        }
        if (now >= led_until) {
            unsigned led = radio_led(now);
            if (led_until || led != previous_led) board_rgb(led);
            previous_led = led;
            led_until = 0;
        }
        if (board_accessory_fault()) board_accessory(false);
        if (now >= battery_due) {
            gauge_sample_t sample;
            if (!gauge_ready) gauge_ready = gauge_wake();
            bool valid = gauge_ready && gauge_read(&sample);
            if (valid) {
                osal_printk("[cw2015] %u mV SOC=%u%% profile=%u alert=%u\r\n",
                    (unsigned)sample.millivolts, sample.soc_256 / 256U,
                    (unsigned)sample.profile_loaded, (unsigned)sample.alert);
                if (sample.alert) (void)gauge_clear_alert();
            } else {
                gauge_ready = false;
                osal_printk("[cw2015] no reading\r\n");
            }
            /* 首次采样与开机名片合并。后台采样不能解除屏幕的故障锁定。 */
            if (ui_ready && !epd_stats(now).stopped)
                badge_ui_battery(gauge_percent(valid ? &sample : NULL), now);
            battery_due = now + 30000;
        }
        /* 只在有连续数据时连发。每 10 ms 回到外层处理按键、星闪和邮箱。 */
        enum epd_result display;
        do {
            display = epd_tick(uapi_tcxo_get_ms());
        } while (epd_transfer_pending() && uapi_tcxo_get_ms() - now < 10);
        if (display == EPD_SPI_ERROR) osal_printk("[epd] SPI error; rail off\r\n");
        if (display == EPD_SHOWN) {
            unsigned done = (unsigned)uapi_tcxo_get_ms();
            epd_refresh_t r = epd_refresh_info();
            if (r.wave != EPD_STANDARD) {
                /* 连刷时只打印一行，完成时刻采样先于串口输出。 */
                osal_printk("[epd] wave=%u n=%u done_ms=%u busy=%u total=%u queue=%u spi_us=%u pixels=%u\r\n",
                            (unsigned)r.wave, r.count, done, r.busy_ms, r.total_ms,
                            r.queue_ms, r.spi_us, r.pixels);
            } else {
                osal_printk("[epd] refresh complete mode=%s x=%u y=%u w=%u h=%u partial_count=%u\r\n",
                            r.profile == EPD_CLEAN_FAST ? "candidate" :
                                (r.fast ? "fast" : (r.partial ? "partial" : "full")), r.x, r.y, r.width, r.height, r.count);
                osal_printk("[epd] ms setup=%u base=%u start=%u busy=%u total=%u\r\n",
                            r.setup_ms, r.base_ms, r.start_ms, r.busy_ms, r.total_ms);
                osal_printk("[epd] queue_ms=%u spi_us=%u bytes=%u windows=%u pixels=%u elapsed_ms=%u\r\n",
                            r.queue_ms, r.spi_us, r.bytes, r.windows, r.pixels, r.queue_ms + r.total_ms);
                osal_printk("[epd] diff_bytes=%u snapshot_bytes=%u warm=%u done_ms=%u\r\n",
                            r.compare_bytes, r.copy_bytes, (unsigned)r.warm, done);
                if (epd_stats(now).pending) report_screen();
            }
            if (r.wave == EPD_STANDARD)
                osal_printk("[epd] profile=%s ready_ms=%u warm=%u\r\n",
                            epd_profile_name(r.profile), r.ready_ms, (unsigned)r.warm);
            if (r.fast) {
                osal_printk("[epd] fast wave=%u ready_ms=%u bytes=%u setup=%u base=%u start=%u\r\n",
                            (unsigned)r.wave, r.ready_ms, r.bytes, r.setup_ms, r.base_ms, r.start_ms);
            }
        }
        const char *detail = epd_timeout_detail(display);
        if (detail) osal_printk("[epd] BUSY timeout %s; rail off mode=%s\r\n", detail,
                                epd_refresh_info().partial ? "partial" : "full");
        if (detail || display == EPD_SPI_ERROR) {
            epd_refresh_t r = epd_refresh_info();
            osal_printk("[epd] failed queue_ms=%u spi_us=%u total_ms=%u\r\n", r.queue_ms, r.spi_us, r.total_ms);
            report_screen();
        }
        if (!epd_transfer_pending()) {
            epd_stats_t screen = epd_stats(now);
            /* 已有下一帧时立即再调度一次，等待硬件期间仍让出 CPU。 */
            if (display == EPD_SHOWN && screen.burst && screen.pending) continue;
            osal_msleep(screen.wave != EPD_STANDARD && screen.rail ? 1 : 10);
        }
    }
    return 0;
}

void panel_start(void)
{
    osal_task *task = osal_kthread_create(panel_loop, NULL, "BadgePanel", 8192);
    if (task) osal_kthread_set_priority(task, 26);
    else osal_printk("[badge] panel task creation failed\r\n");
}
