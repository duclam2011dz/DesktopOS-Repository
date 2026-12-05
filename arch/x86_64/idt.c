#include <kernel/log.h>
#include <kernel/types.h>

struct idt_entry {
    uint16_t lo, sel;
    uint8_t ist, flags;
    uint16_t mid;
    uint32_t hi, zero;
} PACKED;
struct idt_ptr {
    uint16_t limit;
    uint64_t base;
} PACKED;
static struct idt_entry idt[256] ALIGNED(16);
extern void isr_default(void);
#define DECL(n) extern void isr##n(void)
DECL(0);
DECL(1);
DECL(2);
DECL(3);
DECL(4);
DECL(5);
DECL(6);
DECL(7);
DECL(8);
DECL(9);
DECL(10);
DECL(11);
DECL(12);
DECL(13);
DECL(14);
DECL(15);
DECL(16);
DECL(17);
DECL(18);
DECL(19);
DECL(20);
DECL(21);
DECL(22);
DECL(23);
DECL(24);
DECL(25);
DECL(26);
DECL(27);
DECL(28);
DECL(29);
DECL(30);
DECL(31);
DECL(32);
DECL(33);
DECL(34);
DECL(35);
DECL(36);
DECL(37);
DECL(38);
DECL(39);
DECL(40);
DECL(41);
DECL(42);
DECL(43);
DECL(44);
DECL(45);
DECL(46);
DECL(47);
DECL(48);
static void (*const exceptions[32])(void) = {
    isr0,  isr1,  isr2,  isr3,  isr4,  isr5,  isr6,  isr7,  isr8,  isr9,  isr10,
    isr11, isr12, isr13, isr14, isr15, isr16, isr17, isr18, isr19, isr20, isr21,
    isr22, isr23, isr24, isr25, isr26, isr27, isr28, isr29, isr30, isr31};
static void set_gate(unsigned n, void (*fn)(void)) {
    uint64_t a = (uint64_t)fn;
    idt[n] = (struct idt_entry){.lo = a, .sel = 8, .flags = 0x8e, .mid = a >> 16, .hi = a >> 32};
}
static void (*const irqs[16])(void) = {isr32, isr33, isr34, isr35, isr36, isr37, isr38, isr39,
                                       isr40, isr41, isr42, isr43, isr44, isr45, isr46, isr47};
void idt_init(void) {
    log_write(LOG_DEBUG, "building IDT");
    for (unsigned i = 0; i < 256; i++)
        set_gate(i, isr_default);
    log_write(LOG_DEBUG, "default IDT gates built");
    for (unsigned i = 0; i < 32; i++)
        set_gate(i, exceptions[i]);
    log_write(LOG_DEBUG, "exception IDT gates built");
    for (unsigned i = 0; i < 16; i++)
        set_gate(32 + i, irqs[i]);
    set_gate(48, isr48);
    log_write(LOG_DEBUG, "IRQ and scheduler gates built");
    struct idt_ptr p = {sizeof(idt) - 1, (uint64_t)idt};
    __asm__ volatile("lidt %0" ::"m"(p));
    log_write(LOG_INFO, "IDT and CPU exception vectors initialized");
}
