#include <kernel/log.h>
#include <kernel/types.h>

struct gdt_ptr {
    uint16_t limit;
    uint64_t base;
} PACKED;
struct tss64 {
    uint32_t reserved0;
    uint64_t rsp0, rsp1, rsp2;
    uint64_t reserved1;
    uint64_t ist[7];
    uint64_t reserved2;
    uint16_t reserved3, iomap_base;
} PACKED;
static uint64_t gdt[7] ALIGNED(16);
static struct tss64 tss ALIGNED(16);
extern void gdt_load(const struct gdt_ptr *);
extern char boot_stack_top[];

static void set_tss_descriptor(uint64_t base, uint32_t limit) {
    gdt[5] = (limit & 0xffff) | ((base & 0xffffff) << 16) | (0x89ULL << 40) |
             (((uint64_t)limit & 0xf0000) << 32) | (((base >> 24) & 0xff) << 56);
    gdt[6] = base >> 32;
}

void gdt_init(void) {
    gdt[1] = 0x00af9a000000ffffULL; /* kernel 64-bit code */
    gdt[2] = 0x00cf92000000ffffULL; /* kernel data */
    gdt[3] = 0x00cff2000000ffffULL; /* user data, selector 0x1b */
    gdt[4] = 0x00affa000000ffffULL; /* user 64-bit code, selector 0x23 */
    tss.rsp0 = (uint64_t)(uintptr_t)boot_stack_top;
    tss.iomap_base = sizeof(tss);
    set_tss_descriptor((uint64_t)(uintptr_t)&tss, sizeof(tss) - 1);
    struct gdt_ptr p = {sizeof(gdt) - 1, (uint64_t)gdt};
    gdt_load(&p);
    log_write(LOG_INFO, "GDT initialized with user segments and TSS");
}

void gdt_set_kernel_stack(uint64_t stack_top) { tss.rsp0 = stack_top; }
