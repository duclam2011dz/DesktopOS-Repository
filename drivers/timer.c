#include <kernel/log.h>
#include <kernel/types.h>
void pit_init(uint32_t hz);
void timer_init(void) { pit_init(100); }
