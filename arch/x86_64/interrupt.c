#include <kernel/graphics.h>
#include <kernel/input.h>
#include <kernel/log.h>
#include <kernel/scheduler.h>
#include <kernel/symbols.h>
#include <kernel/syscall.h>
#include <kernel/types.h>

struct interrupt_frame {
    uint64_t r15, r14, r13, r12, r11, r10, r9, r8, rdi, rsi, rbp, rdx, rcx, rbx, rax, vector, error,
        rip, cs, rflags, rsp, ss;
};
static uint16_t pic_get_isr(void) {
    uint16_t v;
    __asm__ volatile("outb %0,$0x20; outb %0,$0xa0" ::"a"((uint8_t)0x0b));
    uint8_t a, b;
    __asm__ volatile("inb $0x20,%0" : "=a"(a));
    __asm__ volatile("inb $0xa0,%0" : "=a"(b));
    v = ((uint16_t)b << 8) | a;
    return v;
}
void pic_eoi(uint8_t irq) {
    if (irq >= 8)
        __asm__ volatile("outb %0,$0xa0" ::"a"((uint8_t)0x20));
    __asm__ volatile("outb %0,$0x20" ::"a"((uint8_t)0x20));
}
void pit_tick(void);
void lapic_eoi(void);
void *scheduler_switch_frame(void *);
bool ioapic_active(void);
void *interrupt_dispatch(struct interrupt_frame *f) {
    if (f->vector < 32) {
        if (f->cs & 3) {
            process_t *process = scheduler_current_process();
            klogf(LOG_ERROR, "user process %u fault vector=%u error=%x RIP=%p",
                  process ? (unsigned)process->pid : 0, (unsigned)f->vector, (unsigned)f->error,
                  (void *)f->rip);
            thread_exit();
        }
        klogf(LOG_FATAL, "exception vector=%u error=%x RIP=%p <%s> CS=%x flags=%x",
              (unsigned)f->vector, (unsigned)f->error, (void *)f->rip, symbol_lookup(f->rip),
              (unsigned)f->cs, (unsigned)f->rflags);
        graphics_emergency_text("DesktopOS: CPU exception", 0xff0000);
        panic("CPU exception");
    }
    if (f->vector == 128)
        return syscall_dispatch_frame(f);
    if (f->vector == 48)
        return scheduler_switch_frame(f);
    if (f->vector == 32) {
        pit_tick();
        scheduler_tick();
        if (ioapic_active()) {
            lapic_eoi();
            pic_eoi(0);
        } else {
            pic_eoi(0);
        }
        return scheduler_switch_frame(f);
    }
    if (f->vector >= 32 && f->vector < 48) {
        uint8_t irq = f->vector - 32;
        if (irq == 1 || irq == 12)
            input_irq(irq);
        if (irq == 7 || irq == 15)
            (void)pic_get_isr();
        if (ioapic_active())
            lapic_eoi();
        else
            pic_eoi(irq);
        return f;
    }
    return f;
}
