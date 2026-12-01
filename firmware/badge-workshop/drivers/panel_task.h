#ifndef WORKSHOP_PANEL_TASK_H
#define WORKSHOP_PANEL_TASK_H
#include <stdbool.h>
enum panel_command { DIAG_RED, DIAG_GREEN, DIAG_BLUE, DIAG_CARD, DIAG_WHITE, DIAG_BLACK,
                     DIAG_GAUGE, DIAG_ACC_ON, DIAG_ACC_OFF, DIAG_SAO };
bool panel_post(enum panel_command command);
void panel_start(void);
#endif
