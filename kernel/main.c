#include "../fs/vfs.h"
#include <kernel/apps.h>
#include <kernel/config.h>
#include <kernel/desktop.h>
#include <kernel/graphics.h>
#include <kernel/input.h>
#include <kernel/log.h>
#include <kernel/memory.h>
#include <kernel/process.h>
#include <kernel/scheduler.h>
#include <kernel/string.h>
#include <kernel/symbols.h>
#include <kernel/syscall.h>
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
#ifdef DESKTOPOS_USER_TEST
static const app_manifest_entry_t test_app = {
    .id = "about",
    .executable = "/usr/bin/ring3-test.elf",
    .capabilities =
        APP_CAP_GUI | APP_CAP_EVENTS | APP_CAP_LOG_WRITE | APP_CAP_PROCESS_EXIT | APP_CAP_VFS_READ,
};
static const app_manifest_entry_t no_vfs_test_app = {
    .id = "ring3-vfs-denied",
    .executable = "/usr/bin/ring3-test.elf",
    .capabilities = APP_CAP_LOG_WRITE | APP_CAP_PROCESS_EXIT,
};

static void user_process_reuse_test(void *unused) {
    (void)unused;
    if (!app_launch_entry(&no_vfs_test_app, 0))
        panic("failed to launch restricted VFS test ELF");
    while (process_count())
        scheduler_yield();
    for (unsigned iteration = 0; iteration < 24; iteration++) {
        while (process_count())
            scheduler_yield();
        if (!app_launch_entry(&test_app, 0))
            panic("user process/thread slot reuse failed");
    }
    while (process_count())
        scheduler_yield();
    log_write(LOG_INFO, "USER_PROCESS_REUSE_OK");
    const app_registry_t *registry = app_registry_get();
    const app_manifest_entry_t *about = app_registry_find(registry, "about");
    if (!about || !app_launch_entry(about, 0))
        panic("manifest About ELF failed to launch");
    size_t about_slot = 0;
    while (about_slot < registry->count && &registry->entries[about_slot] != about)
        about_slot++;
    const desktopos_event_t closed = {DESKTOPOS_EVENT_WINDOW_CLOSED, 0, 0, 0, 0};
    if (about_slot >= APP_MANIFEST_MAX_APPS || !process_event_push((uint8_t)about_slot, &closed))
        panic("manifest About close event delivery failed");
    while (process_count())
        scheduler_yield();
    log_write(LOG_INFO, "USERSPACE_ABOUT_LIFECYCLE_OK");
}
#endif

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
    process_init();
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
    syscall_init();
#ifdef DESKTOPOS_USER_TEST
    if (!app_launch_entry(&test_app, 0))
        panic("failed to launch ring-3 syscall test ELF");
    if (!thread_create(user_process_reuse_test, 0))
        panic("failed to create user process reuse test thread");
    log_write(LOG_INFO, "USERSPACE_TEST_ELF_LOADED");
#endif
    klogf(LOG_INFO, "DesktopOS %s initialized; interrupts enabled", DESKTOPOS_VERSION);
    __asm__ volatile("sti");
    for (;;)
        __asm__ volatile("hlt");
}
