#include <kernel/log.h>
#include <kernel/memory.h>
#include <kernel/string.h>
#include <kernel/symbols.h>
#include <kernel/types.h>
#include <limine.h>

extern volatile struct limine_memmap_request memmap_request;
extern volatile struct limine_hhdm_request hhdm_request;
extern char _kernel_end;
uint64_t hhdm_offset;
uint64_t cpu_features_edx;
uint64_t cpu_features_ecx;
static uint64_t xstate_mask;
static uint32_t xstate_size = 512;
static bool use_xsave;
static volatile uint32_t *lapic;
static volatile uint32_t *ioapic;
static bool ioapic_ready;
static uint64_t rdmsr(uint32_t msr) {
    uint32_t lo, hi;
    __asm__ volatile("rdmsr" : "=a"(lo), "=d"(hi) : "c"(msr));
    return ((uint64_t)hi << 32) | lo;
}
static void wrmsr(uint32_t msr, uint64_t v) {
    __asm__ volatile("wrmsr" ::"c"(msr), "a"((uint32_t)v), "d"((uint32_t)(v >> 32)));
}

static inline uint32_t cpuid(uint32_t leaf, uint32_t sub, uint32_t *b, uint32_t *c, uint32_t *d) {
    uint32_t a;
    __asm__ volatile("cpuid" : "=a"(a), "=b"(*b), "=c"(*c), "=d"(*d) : "a"(leaf), "c"(sub));
    return a;
}
void cpu_init(void) {
    uint32_t b, c, d;
    uint32_t max = cpuid(0, 0, &b, &c, &d);
    char vendor[13];
    memcpy(vendor, &b, 4);
    memcpy(vendor + 4, &d, 4);
    memcpy(vendor + 8, &c, 4);
    vendor[12] = 0;
    klogf(LOG_INFO, "CPU vendor %s, max leaf %u", vendor, max);
    if (max >= 1) {
        cpuid(1, 0, &b, &c, &d);
        cpu_features_ecx = c;
        cpu_features_edx = d;
    }
    if ((cpu_features_edx & (1u << 9)) == 0) {
        log_write(LOG_WARN, "Local APIC not reported by CPUID");
    }
    uint64_t cr0, cr4;
    __asm__ volatile("mov %%cr0,%0" : "=r"(cr0));
    cr0 |= (1ULL << 1) | (1ULL << 5);
    cr0 &= ~(1ULL << 2);
    __asm__ volatile("mov %0,%%cr0" ::"r"(cr0) : "memory");
    __asm__ volatile("mov %%cr4,%0" : "=r"(cr4));
    cr4 |= (1ULL << 9) | (1ULL << 10);
    if ((cpu_features_ecx & (1u << 26)) && max >= 0x0d)
        cr4 |= 1ULL << 18;
    __asm__ volatile("mov %0,%%cr4" ::"r"(cr4) : "memory");
    if ((cr4 & (1ULL << 18)) && (cpu_features_ecx & (1u << 26))) {
        uint32_t b0, c0, supported_hi;
        uint32_t supported_lo = cpuid(0x0d, 0, &b0, &c0, &supported_hi);
        xstate_mask = 3;
        if ((cpu_features_ecx & (1u << 28)) && (supported_lo & 4))
            xstate_mask |= 4;
        uint32_t lo = (uint32_t)xstate_mask, hi = (uint32_t)(xstate_mask >> 32);
        __asm__ volatile("xsetbv" ::"c"(0), "a"(lo), "d"(hi) : "memory");
        uint32_t b, c, d;
        (void)cpuid(0x0d, 0, &b, &c, &d);
        xstate_size = b;
        if (xstate_size > 1024 && (xstate_mask & 4)) {
            xstate_mask = 3;
            __asm__ volatile("xsetbv" ::"c"(0), "a"(3), "d"(0) : "memory");
            (void)cpuid(0x0d, 0, &b, &c, &d);
            xstate_size = b;
        }
        use_xsave = xstate_size <= 1024;
    }
    if (!use_xsave) {
        xstate_mask = 3;
        xstate_size = 512;
        cr4 &= ~(1ULL << 18);
        __asm__ volatile("mov %0,%%cr4" ::"r"(cr4) : "memory");
        log_write(LOG_WARN, "XSAVE unavailable or oversized; using FXSAVE for x87/SSE");
    } else {
        klogf(LOG_INFO, "XSAVE enabled: state mask=%x area=%u bytes", (unsigned)xstate_mask,
              xstate_size);
    }
}

uint32_t cpu_xstate_size(void) { return xstate_size; }
void cpu_xstate_init_area(void *area) {
    uint8_t *bytes = area;
    memset(bytes, 0, 1024);
    if (!use_xsave) {
        *(uint16_t *)(void *)bytes = 0x037f;
        *(uint32_t *)(void *)(bytes + 24) = 0x1f80;
        *(uint32_t *)(void *)(bytes + 28) = 0xffbf;
    }
}
void cpu_xstate_save(void *area) {
    if (use_xsave) {
        uint32_t lo = (uint32_t)xstate_mask, hi = (uint32_t)(xstate_mask >> 32);
        __asm__ volatile("xsave64 (%0)" ::"r"(area), "a"(lo), "d"(hi) : "memory");
    } else {
        __asm__ volatile("fxsave64 (%0)" ::"r"(area) : "memory");
    }
}
void cpu_xstate_restore(const void *area) {
    if (use_xsave) {
        uint32_t lo = (uint32_t)xstate_mask, hi = (uint32_t)(xstate_mask >> 32);
        __asm__ volatile("xrstor64 (%0)" ::"r"(area), "a"(lo), "d"(hi) : "memory");
    } else {
        __asm__ volatile("fxrstor64 (%0)" ::"r"(area) : "memory");
    }
}
void lapic_init(void) {
    if ((cpu_features_edx & (1u << 9)) == 0)
        return;
    uint64_t apic_base = rdmsr(0x1b);
    apic_base |= 1ULL << 11;
    wrmsr(0x1b, apic_base);
    if (apic_base & (1ULL << 10)) {
        log_write(LOG_WARN, "x2APIC active; MMIO Local APIC access skipped");
        return;
    }
    uint64_t physical = apic_base & 0xfffff000ULL;
    if (!vmm_map(hhdm_offset + physical, physical, 0x1b)) {
        log_write(LOG_WARN, "Local APIC MMIO mapping unavailable");
        return;
    }
    lapic = (volatile uint32_t *)(hhdm_offset + physical);
    lapic[0xf0 / 4] = (lapic[0xf0 / 4] & ~0xffu) | 0x1ffu;
    lapic[0x320 / 4] |= 1u << 16;
    log_write(LOG_INFO,
              "Local APIC enabled; spurious vector configured, PIT/PIC remains timer source");
}
void lapic_eoi(void) {
    if (lapic)
        lapic[0xb0 / 4] = 0;
}
static void ioapic_write(uint8_t reg, uint32_t value) {
    ioapic[0] = reg;
    ioapic[4] = value;
}
static uint32_t ioapic_read(uint8_t reg) {
    ioapic[0] = reg;
    return ioapic[4];
}
void ioapic_init(void) {
    extern void pic_use_fallback(void);
    extern void pic_enable_timer_shadow(void);
    if (!lapic) {
        pic_use_fallback();
        return;
    }
    const uint64_t physical = 0xfec00000ULL;
    if (!vmm_map(hhdm_offset + physical, physical, 0x1b)) {
        log_write(LOG_WARN, "I/O APIC MMIO mapping unavailable");
        pic_use_fallback();
        return;
    }
    ioapic = (volatile uint32_t *)(hhdm_offset + physical);
    uint32_t max_redir = (ioapic_read(1) >> 16) & 0xff;
    uint32_t apic_id = lapic[0x20 / 4] >> 24;
    if (max_redir < 12 || max_redir > 119) {
        ioapic = 0;
        pic_use_fallback();
        return;
    }
    for (uint32_t irq = 0; irq <= max_redir; irq++) {
        uint8_t reg = (uint8_t)(0x10 + irq * 2);
        ioapic_write(reg, (1u << 16) | (32u + irq));
        ioapic_write(reg + 1, 0);
    }
    const uint8_t irqs[] = {0, 1, 12};
    const uint8_t vectors[] = {32, 33, 44};
    for (unsigned i = 0; i < sizeof(irqs); i++) {
        uint8_t reg = (uint8_t)(0x10 + irqs[i] * 2);
        ioapic_write(reg, (1u << 16) | vectors[i]);
        ioapic_write(reg + 1, apic_id << 24);
        ioapic_write(reg, vectors[i]);
    }
    ioapic_ready = true;
    pic_enable_timer_shadow();
    log_write(LOG_INFO, "I/O APIC routed PIT, keyboard, and mouse IRQs");
}

bool ioapic_active(void) { return ioapic_ready; }
void boot_info_init(void) {
    if (!memmap_request.response || !hhdm_request.response)
        panic("Limine memory responses unavailable");
    hhdm_offset = hhdm_request.response->offset;
    if (!memmap_request.response->entry_count)
        panic("Limine memory map is empty");
    symbols_init();
    klogf(LOG_INFO, "Limine memory map entries=%u HHDM=%p",
          (unsigned)memmap_request.response->entry_count, (void *)hhdm_offset);
    for (uint64_t i = 0; i < memmap_request.response->entry_count; i++) {
        const struct limine_memmap_entry *e = memmap_request.response->entries[i];
        klogf(LOG_DEBUG, "mem[%u] base=%p length=%u type=%u", (unsigned)i, (void *)e->base,
              (unsigned)(e->length >> 20), (unsigned)e->type);
    }
}
