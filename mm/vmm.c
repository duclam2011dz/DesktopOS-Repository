#include <kernel/log.h>
#include <kernel/memory.h>
#include <kernel/string.h>
extern uint64_t hhdm_offset;
static uint64_t *root;
static uint64_t *table(uint64_t p) { return (uint64_t *)(hhdm_offset + p); }
void vmm_init(void) {
    uint64_t cr3;
    __asm__ volatile("mov %%cr3,%0" : "=r"(cr3));
    root = table(cr3 & ~0xfffULL);
    log_write(LOG_INFO, "VMM: Limine 4-level page tables active");
}
bool vmm_map(uint64_t va, uint64_t pa, uint64_t flags) {
    if (!root || ((va | pa) & 0xfff))
        return false;
    uint64_t idx[4] = {(va >> 39) & 511, (va >> 30) & 511, (va >> 21) & 511, (va >> 12) & 511};
    uint64_t *p = root;
    for (unsigned l = 0; l < 3; l++) {
        if (!(p[idx[l]] & 1)) {
            uint64_t n = pmm_alloc_page();
            if (!n)
                return false;
            memset(table(n), 0, 4096);
            p[idx[l]] = n | 3;
        }
        p = table(p[idx[l]] & ~0xfffULL);
    }
    p[idx[3]] = pa | flags | 1;
    __asm__ volatile("invlpg (%0)" ::"r"(va) : "memory");
    return true;
}
