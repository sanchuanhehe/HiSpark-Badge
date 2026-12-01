#include "app_init.h"
#include "at.h"
#include "soc_osal.h"
#include "board.h"
#include "panel_task.h"
#include "card.h"
#include "exchange.h"

static badge_exchange_t exchange;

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

static at_ret_t show_state(void)
{
    uapi_at_report(badge_state_name(exchange.state));
    uapi_at_report("\r\n");
    return AT_RET_OK;
}

/* 单机串口调试入口。无线对端确认须由后续 SLE 适配器提供。 */
static at_ret_t local_invite(void)
{
    badge_apply(&exchange, INVITE, exchange.invitation);
    return show_state();
}

static at_ret_t local_cancel(void)
{
    badge_apply(&exchange, CANCEL, exchange.invitation);
    return show_state();
}

/* 无参数的板级检查命令仅排队，耗时操作在 panel_loop 完成。 */
#define PANEL_COMMAND(name, action) \
    static at_ret_t name(void) { return panel_post(action) ? AT_RET_OK : AT_RET_CMD_IN_PROGRESS_BLOCK; }
PANEL_COMMAND(test_red, DIAG_RED)
PANEL_COMMAND(test_green, DIAG_GREEN)
PANEL_COMMAND(test_blue, DIAG_BLUE)
PANEL_COMMAND(test_card, DIAG_CARD)
PANEL_COMMAND(test_white, DIAG_WHITE)
PANEL_COMMAND(test_black, DIAG_BLACK)
PANEL_COMMAND(test_battery, DIAG_GAUGE)
PANEL_COMMAND(test_acc_on, DIAG_ACC_ON)
PANEL_COMMAND(test_acc_off, DIAG_ACC_OFF)
PANEL_COMMAND(test_sao, DIAG_SAO)

static const at_cmd_entry_t workshop_commands[] = {
    { .name = "BDRED", .cmd_id = 0x7b10, .cmd = test_red },
    { .name = "BDGREEN", .cmd_id = 0x7b11, .cmd = test_green },
    { .name = "BDBLUE", .cmd_id = 0x7b12, .cmd = test_blue },
    { .name = "BDSHOW", .cmd_id = 0x7b13, .cmd = test_card },
    { .name = "BDWHITE", .cmd_id = 0x7b14, .cmd = test_white },
    { .name = "BDBLACK", .cmd_id = 0x7b15, .cmd = test_black },
    { .name = "BDBAT", .cmd_id = 0x7b16, .cmd = test_battery },
    { .name = "BDACCON", .cmd_id = 0x7b17, .cmd = test_acc_on },
    { .name = "BDACCOFF", .cmd_id = 0x7b18, .cmd = test_acc_off },
    { .name = "BDSAO", .cmd_id = 0x7b19, .cmd = test_sao },
    { .name = "BDCARD", .cmd_id = 0x7B00, .cmd = show_card },
    { .name = "BDSTATE", .cmd_id = 0x7B01, .cmd = show_state },
    { .name = "BDINVITE", .cmd_id = 0x7B02, .cmd = local_invite },
    { .name = "BDCANCEL", .cmd_id = 0x7B03, .cmd = local_cancel },
};

static void badge_entry(void)
{
    badge_exchange_init(&exchange);
    panel_start();
    errcode_t status = uapi_at_cmd_table_register(workshop_commands,
        sizeof(workshop_commands) / sizeof(workshop_commands[0]), 0);
    osal_printk("[badge] %s %s commands=%x\r\n", BADGE_BOARD_ID, badge_tag,
        (unsigned int)status);
}

app_run(badge_entry);
