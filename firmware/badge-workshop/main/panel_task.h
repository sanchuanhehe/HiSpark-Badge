/**
 * @file
 * @brief 将 AT 请求交给面板任务，串行处理按键、无线和外设。
 * @ingroup application
 */
#ifndef WORKSHOP_PANEL_TASK_H
#define WORKSHOP_PANEL_TASK_H
#include <stdbool.h>

/** @brief 单槽信箱命令。前三项按红、绿、蓝排列，数值用于计算 RGB 位掩码。 */
enum panel_command {
    DIAG_RED, DIAG_GREEN, DIAG_BLUE, DIAG_CARD, DIAG_WHITE, DIAG_BLACK,
    DIAG_GAUGE, DIAG_ACC_ON, DIAG_ACC_OFF, DIAG_SAO, DIAG_INVITE, DIAG_LISTEN,
    DIAG_ACCEPT, DIAG_CANCEL, DIAG_NEXT, DIAG_STATUS, DIAG_PEER, DIAG_PARTIAL, DIAG_FULL
};

/**
 * @brief 非阻塞投递一条命令，不覆盖尚未取走的请求。
 * @param[in] command 本次板级操作。
 * @retval true 命令已入队。实际操作结果通过面板任务的串口日志确认。
 * @retval false 任务尚未就绪或信箱已满。
 */
bool panel_post(enum panel_command command);

/** @brief 创建面板任务，启动时仅调用一次。外设初始化在任务内执行。 */
void panel_start(void);
#endif
