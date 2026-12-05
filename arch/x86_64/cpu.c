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
static volatile uint32_t *lapic;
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
static volatile uint32_t *ioapic;
static void ioapic_write(uint8_t reg, uint32_t value) {
    ioapic[0] = reg;
    ioapic[4] = value;
}
static uint32_t ioapic_read(uint8_t reg) {
    ioapic[0] = reg;
    return ioapic[4];
}
void ioapic_init(void) {
    if (!lapic)
        return;
    const uint64_t physical = 0xfec00000ULL;
    if (!vmm_map(hhdm_offset + physical, physical, 0x1b)) {
        log_write(LOG_WARN, "I/O APIC MMIO mapping unavailable");
        return;
    }
    ioapic = (volatile uint32_t *)(hhdm_offset + physical);
    uint8_t max_redir = (ioapic_read(1) >> 16) & 0xff;
    uint32_t apic_id = lapic[0x20 / 4] >> 24;
    for (uint8_t irq = 0; irq <= max_redir; irq++) {
        uint8_t reg = (uint8_t)(0x10 + irq * 2);
        ioapic_write(reg, (1u << 16) | (32u + irq));
        ioapic_write(reg + 1, 0);
    }
    ioapic_write(0x10, 32);
    ioapic_write(0x11, apic_id << 24);
    log_write(LOG_INFO, "I/O APIC routed PIT IRQ0 to Local APIC vector 32");
}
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
