#include <kernel/log.h>
#include <kernel/types.h>
static inline void outb(uint16_t p, uint8_t v) { __asm__ volatile("outb %0,%1" ::"a"(v), "Nd"(p)); }
void pic_init(void) {
    outb(0x20, 0x11);
    outb(0xa0, 0x11);
    outb(0x21, 0x20);
    outb(0xa1, 0x28);
    outb(0x21, 4);
    outb(0xa1, 2);
    outb(0x21, 1);
    outb(0xa1, 1);
    outb(0x21, 0xff);
    outb(0xa1, 0xff);
    log_write(LOG_INFO, "PIC remapped and initially masked");
}
void pic_use_fallback(void) {
    outb(0x21, 0xf8); /* PIT, keyboard, and cascade */
    outb(0xa1, 0xef); /* PS/2 mouse on IRQ12 */
    log_write(LOG_WARN, "Using PIC fallback for PIT and PS/2 input IRQs");
}
void pic_enable_timer_shadow(void) {
    outb(0x21, 0xfe);
    outb(0xa1, 0xff);
}
