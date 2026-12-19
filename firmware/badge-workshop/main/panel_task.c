/**
 * @file
 * @brief 单任务调度按键、面板、星闪会话和电量采样。
 * @ingroup application
 */
#include "panel_task.h"
#include "board_io.h"
#include "keys.h"
#include "epd.h"
#include "radio.h"
#include "gauge.h"
#include "soc_osal.h"
#include "tcxo.h"

/* AT 与按键共用一个硬件任务；I²C 和屏幕事务不会交错。 */
static bool queued, ready;
static enum panel_command mailbox;

bool panel_post(enum panel_command command)
{
    unsigned long flags = osal_irq_lock();
    bool accepted = ready && !queued;
    if (accepted) { mailbox = command; queued = true; }
    osal_irq_restore(flags);
    return accepted;
}

static bool take_command(enum panel_command *command)
{
    unsigned long flags = osal_irq_lock();
    bool present = queued;
    if (present) { *command = mailbox; queued = false; }
    osal_irq_restore(flags);
    return present;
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
    epd_request(PAGE_CARD);
    unsigned long flags = osal_irq_lock();
    ready = true;
    osal_irq_restore(flags);
    for (;;) {
        uint64_t now = uapi_tcxo_get_ms();
        radio_tick(now);
        enum panel_command cmd = DIAG_CARD;
        if (take_command(&cmd)) {
            switch (cmd) {
                case DIAG_RED: case DIAG_GREEN: case DIAG_BLUE:
                    board_rgb(4U >> (unsigned)cmd); led_until = now + 1500; break;
                case DIAG_CARD: epd_request(PAGE_CARD); break;
                case DIAG_WHITE: epd_request(PAGE_WHITE); break;
                case DIAG_BLACK: epd_request(PAGE_BLACK); break;
                case DIAG_PARTIAL: {
                    static const uint8_t square[32] = {0};
                    if (!epd_patch(168, 8, 16, 16, square, sizeof(square)))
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
                case DIAG_STATUS: radio_command(RADIO_STATUS, now); break;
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
            if (keys & ((1U << KEY_CENTER) | (1U << KEY_UP))) epd_request(PAGE_CARD);
            if (keys & (1U << KEY_LEFT)) radio_command(RADIO_PEER, now);
            if (keys & (1U << KEY_RIGHT)) radio_command(RADIO_RIGHT, now);
            if (keys & (1U << KEY_DOWN)) battery_due = 0;
            if (keys & (1U << KEY_B)) {
                board_accessory(false);
                radio_command(RADIO_B, now);
            } else if (keys & (1U << KEY_A)) radio_command(RADIO_A, now);
        }
        if (now >= led_until) {
            unsigned led = radio_led(now);
            if (led_until || led != previous_led) board_rgb(led);
            previous_led = led;
            led_until = 0;
        }
        if (board_accessory_fault()) board_accessory(false);
        enum epd_result display = epd_tick(now);
        if (display == EPD_SHOWN) {
            epd_refresh_t r = epd_refresh_info();
            osal_printk("[epd] refresh complete mode=%s x=%u y=%u w=%u h=%u partial_count=%u\r\n",
                        r.partial ? "partial" : "full", r.x, r.y, r.width, r.height, r.count);
        }
        const char *detail = epd_timeout_detail(display);
        if (detail) osal_printk("[epd] BUSY timeout %s; rail off mode=%s\r\n", detail,
                                epd_refresh_info().partial ? "partial" : "full");
        if (now >= battery_due) {
            gauge_sample_t sample;
            if (!gauge_ready) gauge_ready = gauge_wake();
            if (gauge_ready && gauge_read(&sample)) {
                osal_printk("[cw2015] %u mV SOC=%u%% profile=%u alert=%u\r\n",
                    sample.millivolts, sample.soc_256 / 256U,
                    (unsigned)sample.profile_loaded, (unsigned)sample.alert);
                if (sample.alert) (void)gauge_clear_alert();
            } else {
                gauge_ready = false;
                osal_printk("[cw2015] no reading\r\n");
            }
            battery_due = now + 30000;
        }
        osal_msleep(10);
    }
    return 0;
}

void panel_start(void)
{
    osal_task *task = osal_kthread_create(panel_loop, NULL, "BadgePanel", 4096);
    if (task) osal_kthread_set_priority(task, 26);
    else osal_printk("[badge] panel task creation failed\r\n");
}
