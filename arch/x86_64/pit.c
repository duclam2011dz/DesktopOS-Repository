#include <kernel/log.h>
#include <kernel/types.h>
volatile uint64_t system_ticks;
void pit_init(uint32_t hz) {
    if (!hz)
        hz = 100;
    uint32_t d = 1193182 / hz;
    __asm__ volatile("outb %0,$0x43" ::"a"((uint8_t)0x36));
    __asm__ volatile("outb %0,$0x40" ::"a"((uint8_t)d));
    __asm__ volatile("outb %0,$0x40" ::"a"((uint8_t)(d >> 8)));
    klogf(LOG_INFO, "PIT configured at %u Hz", hz);
}
void pit_tick(void) {
    system_ticks++;
    if (system_ticks == 100)
        log_write(LOG_DEBUG, "PIT system tick reached 100");
}
