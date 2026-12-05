#include <kernel/graphics.h>
#include <kernel/log.h>
#include <kernel/string.h>
#include <kernel/symbols.h>
#include <kernel/types.h>
#include <limits.h>
static const char *names[] = {"DEBUG", "INFO", "WARN", "ERROR", "FATAL"};
static inline void outb(uint16_t p, uint8_t v) { __asm__ volatile("outb %0,%1" ::"a"(v), "Nd"(p)); }
static inline uint8_t inb(uint16_t p) {
    uint8_t v;
    __asm__ volatile("inb %1,%0" : "=a"(v) : "Nd"(p));
    return v;
}
void log_init(void) {
    outb(0x3f9, 0);
    outb(0x3fb, 0x80);
    outb(0x3f8, 3);
    outb(0x3f9, 0);
    outb(0x3fb, 3);
    outb(0x3fa, 0xc7);
    outb(0x3fc, 0x0b);
}
static void putc_serial(char c) {
    while (!(inb(0x3fd) & 0x20))
        ;
    outb(0x3f8, (uint8_t)c);
}
void log_write(log_level_t l, const char *m) {
    if ((unsigned)l > LOG_FATAL)
        return;
    if (!m)
        m = "(null)";
    putc_serial('[');
    for (const char *p = names[l]; *p; p++)
        putc_serial(*p);
    putc_serial(']');
    putc_serial(' ');
    for (; *m; m++)
        putc_serial(*m);
    putc_serial('\r');
    putc_serial('\n');
}
void klogf(log_level_t l, const char *f, ...) {
    __builtin_va_list ap;
    __builtin_va_start(ap, f);
    char msg[512];
    (void)kvsnprintf(msg, sizeof(msg), f, ap);
    __builtin_va_end(ap);
    log_write(l, msg);
}
void panic(const char *m) {
    __asm__ volatile("cli");
    log_write(LOG_FATAL, m);
    stack_trace();
    graphics_emergency_text("KERNEL PANIC - see serial log", 0xff2020);
    for (;;)
        __asm__ volatile("hlt");
}
