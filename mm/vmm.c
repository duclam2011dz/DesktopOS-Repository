#include <kernel/log.h>
#include <kernel/memory.h>
#include <kernel/string.h>

#define PAGE_SIZE 4096ULL
#define PAGE_MASK (~(PAGE_SIZE - 1))
#define PTE_PRESENT 1ULL
#define PTE_LARGE (1ULL << 7)

extern uint64_t hhdm_offset;
static uint64_t *root;

#ifdef DESKTOPOS_HOST_TEST
extern void *vmm_test_phys_to_ptr(uint64_t physical);
void vmm_test_set_root(uint64_t *page_table_root) { root = page_table_root; }
#endif

static uint64_t *table(uint64_t physical) {
#ifdef DESKTOPOS_HOST_TEST
    return vmm_test_phys_to_ptr(physical);
#else
    return (uint64_t *)(uintptr_t)(hhdm_offset + physical);
#endif
}

static void invalidate(uint64_t address) {
#ifdef DESKTOPOS_HOST_TEST
    (void)address;
#else
    __asm__ volatile("invlpg (%0)" ::"r"(address) : "memory");
#endif
}

void vmm_init(void) {
    uint64_t cr3;
    __asm__ volatile("mov %%cr3,%0" : "=r"(cr3));
    root = table(cr3 & PAGE_MASK);
    log_write(LOG_INFO, "VMM: Limine 4-level page tables active");
}

static bool indices(uint64_t va, uint16_t index[4]) {
    uint64_t sign = (va >> 47) & 1;
    uint64_t upper = va >> 48;
    if ((!sign && upper) || (sign && upper != 0xffff))
        return false;
    index[0] = (va >> 39) & 511;
    index[1] = (va >> 30) & 511;
    index[2] = (va >> 21) & 511;
    index[3] = (va >> 12) & 511;
    return true;
}

bool vmm_map(uint64_t va, uint64_t pa, uint64_t flags) {
    uint16_t idx[4];
    if (!root || ((va | pa) & (PAGE_SIZE - 1)) || !indices(va, idx))
        return false;
    uint64_t *current = root;
    for (unsigned level = 0; level < 3; level++) {
        uint64_t entry = current[idx[level]];
        if (entry & PTE_PRESENT) {
            if (entry & PTE_LARGE)
                return false;
            current = table(entry & PAGE_MASK);
            continue;
        }
        uint64_t next = pmm_alloc_page();
        if (!next)
            return false;
        memset(table(next), 0, PAGE_SIZE);
        current[idx[level]] = next | PTE_PRESENT | 2;
        current = table(next);
    }
    if (current[idx[3]] & PTE_PRESENT)
        return false;
    current[idx[3]] = (pa & PAGE_MASK) | (flags & ~PAGE_MASK) | PTE_PRESENT;
    invalidate(va);
    return true;
}

bool vmm_translate(uint64_t va, uint64_t *pa, uint64_t *flags) {
    uint16_t idx[4];
    if (!root || !pa || !indices(va, idx))
        return false;
    uint64_t *current = root;
    for (unsigned level = 0; level < 4; level++) {
        uint64_t entry = current[idx[level]];
        if (!(entry & PTE_PRESENT))
            return false;
        if (level == 1 && (entry & PTE_LARGE)) {
            *pa = (entry & 0x000fffffc0000000ULL) | (va & 0x3fffffffULL);
            if (flags)
                *flags = entry & 0xfff;
            return true;
        }
        if (level == 2 && (entry & PTE_LARGE)) {
            *pa = (entry & 0x000fffffffe00000ULL) | (va & 0x1fffffULL);
            if (flags)
                *flags = entry & 0xfff;
            return true;
        }
        if (level == 3) {
            *pa = (entry & PAGE_MASK) | (va & (PAGE_SIZE - 1));
            if (flags)
                *flags = entry & 0xfff;
            return true;
        }
        if (entry & PTE_LARGE)
            return false;
        current = table(entry & PAGE_MASK);
    }
    return false;
}

bool vmm_unmap(uint64_t va, uint64_t *pa, uint64_t *flags) {
    uint16_t idx[4];
    if (!root || (va & (PAGE_SIZE - 1)) || !indices(va, idx))
        return false;
    uint64_t *current = root;
    for (unsigned level = 0; level < 3; level++) {
        uint64_t entry = current[idx[level]];
        if (!(entry & PTE_PRESENT) || (entry & PTE_LARGE))
            return false;
        current = table(entry & PAGE_MASK);
    }
    uint64_t entry = current[idx[3]];
    if (!(entry & PTE_PRESENT))
        return false;
    if (pa)
        *pa = entry & PAGE_MASK;
    if (flags)
        *flags = entry & 0xfff;
    current[idx[3]] = 0;
    invalidate(va);
    return true;
}
