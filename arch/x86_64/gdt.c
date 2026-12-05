#include <kernel/log.h>
#include <kernel/types.h>

struct gdt_entry {
    uint16_t limit0, base0;
    uint8_t base1, access, granularity, base2;
} PACKED;
struct gdt_ptr {
    uint16_t limit;
    uint64_t base;
} PACKED;
static struct gdt_entry gdt[3] ALIGNED(16);
extern void gdt_load(const struct gdt_ptr *);
void gdt_init(void) {
    gdt[1] = (struct gdt_entry){.access = 0x9a, .granularity = 0x20};
    gdt[2] = (struct gdt_entry){.access = 0x92, .granularity = 0};
    struct gdt_ptr p = {sizeof(gdt) - 1, (uint64_t)gdt};
    gdt_load(&p);
    log_write(LOG_INFO, "GDT initialized");
}
