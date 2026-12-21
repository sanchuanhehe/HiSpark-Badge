#ifndef BADGE_RUNTIME_H
#define BADGE_RUNTIME_H

#include <stdint.h>

/* 仅由面板任务调用。首次调度读取上一轮记录，后续调度返回距下次写入的毫秒数。 */
uint32_t runtime_checkpoint(void);
void runtime_report(void);

#endif
