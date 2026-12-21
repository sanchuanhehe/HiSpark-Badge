/**
 * @file
 * @brief LiteOS 启动入口与工作坊 AT 命令表。
 * @ingroup application
 */
#include "app_init.h"
#include "at.h"
#include "soc_osal.h"
#include "board.h"
#include "panel_task.h"
#include <stddef.h>
#include "card.h"

static at_ret_t show_card(void)
{
    uapi_at_report(badge_name);
    uapi_at_report(" / ");
    uapi_at_report(badge_tag);
    uapi_at_report(" / ");
    uapi_at_report(badge_topic);
    uapi_at_report("\r\n");
    for (unsigned row = 0; row < 7; ++row) {
        uapi_at_report(badge_icon[row]);
        uapi_at_report("\r\n");
    }
    return AT_RET_OK;
}

/**
 * @brief 生成无参数 AT 处理函数，耗时操作交给面板任务。
 * @param name 处理函数名。
 * @param action 送入信箱的命令。
 */
#define PANEL_COMMAND(name, action) \
    static at_ret_t name(void) { return panel_post(action) ? AT_RET_OK : AT_RET_CMD_IN_PROGRESS_BLOCK; }
PANEL_COMMAND(test_red, DIAG_RED)
PANEL_COMMAND(test_green, DIAG_GREEN)
PANEL_COMMAND(test_blue, DIAG_BLUE)
PANEL_COMMAND(test_card, DIAG_CARD)
PANEL_COMMAND(test_white, DIAG_WHITE)
PANEL_COMMAND(test_black, DIAG_BLACK)
PANEL_COMMAND(test_partial, DIAG_PARTIAL)
PANEL_COMMAND(test_full, DIAG_FULL)
PANEL_COMMAND(ui_clear, DIAG_CLEAR)
PANEL_COMMAND(ui_menu, DIAG_MENU)
PANEL_COMMAND(ui_nearby, DIAG_NEARBY)
PANEL_COMMAND(ui_up, DIAG_UP)
PANEL_COMMAND(ui_down, DIAG_DOWN)
PANEL_COMMAND(ui_ok, DIAG_OK)
PANEL_COMMAND(ui_back, DIAG_BACK)
PANEL_COMMAND(test_multi, DIAG_MULTI)
PANEL_COMMAND(test_fast, DIAG_FAST)
PANEL_COMMAND(start_burst, DIAG_BURST)
PANEL_COMMAND(stop_burst, DIAG_STOP)
PANEL_COMMAND(clean_trial, DIAG_CLEAN_TEST)
PANEL_COMMAND(otp_trial, DIAG_OTP2)
PANEL_COMMAND(pulse_trial, DIAG_PULSE9)
PANEL_COMMAND(epd_status, DIAG_EPD)
PANEL_COMMAND(temp_auto, DIAG_AUTO_TEMP)

/** @brief 通过串口输入的环境温度。 */
typedef struct {
    uint32_t present; /**< AT 解析器填写的参数掩码。 */
    int32_t celsius; /**< 摄氏度。 */
} temp_args_t;
static const at_para_parse_syntax_t temp_syntax[] = {{
    .type = AT_SYNTAX_TYPE_INT, .last = 1, .offset = offsetof(temp_args_t, celsius),
    .attribute = AT_SYNTAX_ATTR_AT_MIN_VALUE | AT_SYNTAX_ATTR_AT_MAX_VALUE,
    .entry.int_range = {.min_val = -50, .max_val = 100}
}};

static at_ret_t set_temp(const void *arg)
{
    const temp_args_t *args = arg;
    return panel_post_temperature(args->celsius) ? AT_RET_OK : AT_RET_CMD_IN_PROGRESS_BLOCK;
}
PANEL_COMMAND(test_battery, DIAG_GAUGE)
PANEL_COMMAND(show_runtime, DIAG_RUNTIME)
PANEL_COMMAND(test_acc_on, DIAG_ACC_ON)
PANEL_COMMAND(test_acc_off, DIAG_ACC_OFF)
PANEL_COMMAND(test_sao, DIAG_SAO)

PANEL_COMMAND(show_state, DIAG_STATUS)
PANEL_COMMAND(invite_peer, DIAG_INVITE)
PANEL_COMMAND(open_receiver, DIAG_LISTEN)
PANEL_COMMAND(accept_peer, DIAG_ACCEPT)
PANEL_COMMAND(cancel_peer, DIAG_CANCEL)
PANEL_COMMAND(next_peer, DIAG_NEXT)
PANEL_COMMAND(show_peer, DIAG_PEER)

static const at_cmd_entry_t workshop_commands[] = {
    { .name = "BDRED", .cmd_id = 0x7b10, .cmd = test_red },
    { .name = "BDGREEN", .cmd_id = 0x7b11, .cmd = test_green },
    { .name = "BDBLUE", .cmd_id = 0x7b12, .cmd = test_blue },
    { .name = "BDSHOW", .cmd_id = 0x7b13, .cmd = test_card },
    { .name = "BDWHITE", .cmd_id = 0x7b14, .cmd = test_white },
    { .name = "BDBLACK", .cmd_id = 0x7b15, .cmd = test_black },
    { .name = "BDBAT", .cmd_id = 0x7b16, .cmd = test_battery },
    { .name = "BDRUNTIME", .cmd_id = 0x7b2c, .cmd = show_runtime },
    { .name = "BDACCON", .cmd_id = 0x7b17, .cmd = test_acc_on },
    { .name = "BDACCOFF", .cmd_id = 0x7b18, .cmd = test_acc_off },
    { .name = "BDSAO", .cmd_id = 0x7b19, .cmd = test_sao },
    { .name = "BDPART", .cmd_id = 0x7b1A, .cmd = test_partial },
    { .name = "BDFULL", .cmd_id = 0x7b1B, .cmd = test_full },
    { .name = "BDMULTI", .cmd_id = 0x7b1C, .cmd = test_multi },
    { .name = "BDFAST", .cmd_id = 0x7b1D, .cmd = test_fast },
    { .name = "BDEPD", .cmd_id = 0x7b1E, .cmd = epd_status },
    { .name = "BDTEMP", .cmd_id = 0x7b1F, .cmd = temp_auto, .set = set_temp, .syntax = temp_syntax },
    { .name = "BDBURST", .cmd_id = 0x7b26, .cmd = start_burst },
    { .name = "BDCLNTEST", .cmd_id = 0x7b2b, .cmd = clean_trial },
    { .name = "BDOTP2", .cmd_id = 0x7b28, .cmd = otp_trial },
    { .name = "BDPULSE9", .cmd_id = 0x7b29, .cmd = pulse_trial },
    { .name = "BDSTOP", .cmd_id = 0x7b27, .cmd = stop_burst },
    { .name = "BDUICLEAR", .cmd_id = 0x7b25, .cmd = ui_clear },
    { .name = "BDNEAR", .cmd_id = 0x7b2a, .cmd = ui_nearby },
    { .name = "BDUIMENU", .cmd_id = 0x7b20, .cmd = ui_menu },
    { .name = "BDUIUP", .cmd_id = 0x7b21, .cmd = ui_up },
    { .name = "BDUIDOWN", .cmd_id = 0x7b22, .cmd = ui_down },
    { .name = "BDUIOK", .cmd_id = 0x7b23, .cmd = ui_ok },
    { .name = "BDUIBACK", .cmd_id = 0x7b24, .cmd = ui_back },
    { .name = "BDCARD", .cmd_id = 0x7B00, .cmd = show_card },
    { .name = "BDSTATE", .cmd_id = 0x7B01, .cmd = show_state },
    { .name = "BDINVITE", .cmd_id = 0x7B02, .cmd = invite_peer },
    { .name = "BDCANCEL", .cmd_id = 0x7B03, .cmd = cancel_peer },
    { .name = "BDLISTEN", .cmd_id = 0x7B04, .cmd = open_receiver },
    { .name = "BDACCEPT", .cmd_id = 0x7B05, .cmd = accept_peer },
    { .name = "BDNEXT", .cmd_id = 0x7B06, .cmd = next_peer },
    { .name = "BDPEER", .cmd_id = 0x7B07, .cmd = show_peer },
};

static void badge_entry(void)
{
    panel_start();
    errcode_t status = uapi_at_cmd_table_register(workshop_commands,
        sizeof(workshop_commands) / sizeof(workshop_commands[0]), 0);
    osal_printk("[badge] %s %s commands=%x\r\n", BADGE_BOARD_ID, badge_tag,
        (unsigned int)status);
}

app_run(badge_entry);
