#ifndef BADGE_TEST_OSAL_H
#define BADGE_TEST_OSAL_H
#include <stdio.h>
#define osal_printk printf
static inline unsigned long osal_irq_lock(void) { return 0; }
static inline void osal_irq_restore(unsigned long flags) { (void)flags; }
#endif
