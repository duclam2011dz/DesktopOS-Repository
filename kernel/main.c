#include "../fs/vfs.h"
#include <kernel/config.h>
#include <kernel/desktop.h>
#include <kernel/graphics.h>
#include <kernel/input.h>
#include <kernel/log.h>
#include <kernel/memory.h>
#include <kernel/scheduler.h>
#include <kernel/string.h>
#include <kernel/symbols.h>
#include <kernel/types.h>
#include <limine.h>
extern volatile struct limine_framebuffer_request framebuffer_request;
extern void gdt_init(void);
extern void idt_init(void);
extern void pic_init(void);
extern void cpu_init(void);
extern void lapic_init(void);
extern void ioapic_init(void);
extern void boot_info_init(void);
extern void pmm_init(void);
extern void vmm_init(void);
extern void heap_init(void);
extern void timer_init(void);
extern void input_init(void);
extern void pci_init(void);
extern void desktop_init(void);
extern volatile struct limine_module_request initramfs_request;
void kernel_main(void) {
    log_init();
    klogf(LOG_INFO, "DesktopOS %s booting", DESKTOPOS_VERSION);
    boot_info_init();
    klogf(LOG_DEBUG, "ELF symbol lookup: %s", symbol_lookup((uintptr_t)kernel_main));
    cpu_init();
    gdt_init();
    idt_init();
    pic_init();
    pmm_init();
    vmm_init();
    lapic_init();
    ioapic_init();
    heap_init();
    timer_init();
    input_init();
    pci_init();
    const void *initramfs = 0;
    size_t initramfs_size = 0;
    struct limine_module_response *modules = initramfs_request.response;
    if (modules && modules->module_count && modules->modules[0]) {
        initramfs = modules->modules[0]->address;
        initramfs_size = modules->modules[0]->size;
    }
    vfs_init(initramfs, initramfs_size);
    if (!framebuffer_request.response || !framebuffer_request.response->framebuffer_count)
        panic("Limine framebuffer unavailable");
    struct limine_framebuffer *f = framebuffer_request.response->framebuffers[0];
    graphics_init(f->address, f->width, f->height, f->pitch, f->bpp, f->memory_model,
                  f->red_mask_size, f->red_mask_shift, f->green_mask_size, f->green_mask_shift,
                  f->blue_mask_size, f->blue_mask_shift);
    desktop_init();
    scheduler_init();
    if (!thread_create(desktop_task, 0))
        panic("failed to create desktop thread");
    klogf(LOG_INFO, "DesktopOS %s initialized; interrupts enabled", DESKTOPOS_VERSION);
    __asm__ volatile("sti");
    for (;;)
        __asm__ volatile("hlt");
}
