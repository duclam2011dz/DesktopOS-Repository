#include <kernel/log.h>
#include <kernel/memory.h>
#include <kernel/string.h>

#define PAGE_SIZE 4096ULL
#define PAGE_MASK (~(PAGE_SIZE - 1))
#define PTE_PRESENT 1ULL
#define PTE_USER 4ULL
#define PTE_LARGE (1ULL << 7)

extern uint64_t hhdm_offset;
static uint64_t *root;
static uint64_t kernel_root_physical;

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

void *vmm_phys_to_virt(uint64_t physical_address) {
#ifdef DESKTOPOS_HOST_TEST
    uint8_t *page = vmm_test_phys_to_ptr(physical_address & PAGE_MASK);
    return page ? page + (physical_address & (PAGE_SIZE - 1)) : 0;
#else
    return (void *)(uintptr_t)(hhdm_offset + physical_address);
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
    kernel_root_physical = cr3 & PAGE_MASK;
    log_write(LOG_INFO, "VMM: Limine 4-level page tables active");
}

static bool indices(uint64_t va, uint16_t index[4]);

uint64_t vmm_kernel_root_physical(void) { return kernel_root_physical; }

bool vmm_space_create(vmm_space_t *space) {
    if (!space || !root)
        return false;
    uint64_t physical = pmm_alloc_page();
    if (!physical)
        return false;
    uint64_t *new_root = table(physical);
    memset(new_root, 0, PAGE_SIZE);
    /* Keep the kernel half shared and supervisor-only in every process. */
    for (unsigned i = 256; i < 512; i++)
        new_root[i] = root[i] & ~PTE_USER;
    space->root_physical = physical;
    return true;
}

static bool space_indices(const vmm_space_t *space, uint64_t va, uint16_t idx[4]) {
    return space && space->root_physical && va < (1ULL << 47) && indices(va, idx);
}

bool vmm_space_map(vmm_space_t *space, uint64_t va, uint64_t pa, uint64_t flags) {
    uint16_t idx[4];
    if (!space_indices(space, va, idx) || ((va | pa) & (PAGE_SIZE - 1)) || !(flags & PTE_USER))
        return false;
    uint64_t *current = table(space->root_physical);
    uint64_t *parents[3];
    uint16_t parent_indices[3];
    uint64_t allocated[3];
    unsigned allocated_count = 0;
    for (unsigned level = 0; level < 3; level++) {
        uint64_t entry = current[idx[level]];
        if (entry & PTE_PRESENT) {
            if (entry & PTE_LARGE)
                return false;
            current[idx[level]] |= PTE_USER;
            current = table(entry & PAGE_MASK);
            continue;
        }
        uint64_t next = pmm_alloc_page();
        if (!next) {
            while (allocated_count) {
                allocated_count--;
                parents[allocated_count][parent_indices[allocated_count]] = 0;
                pmm_free_page(allocated[allocated_count]);
            }
            return false;
        }
        memset(table(next), 0, PAGE_SIZE);
        parents[allocated_count] = current;
        parent_indices[allocated_count] = idx[level];
        allocated[allocated_count++] = next;
        current[idx[level]] = next | PTE_PRESENT | PTE_USER | 2;
        current = table(next);
    }
    if (current[idx[3]] & PTE_PRESENT)
        return false;
    current[idx[3]] = (pa & PAGE_MASK) | (flags & ~PAGE_MASK) | PTE_PRESENT | PTE_USER;
#ifndef DESKTOPOS_HOST_TEST
    uint64_t active;
    __asm__ volatile("mov %%cr3,%0" : "=r"(active));
    if ((active & PAGE_MASK) == space->root_physical)
        invalidate(va);
#endif
    return true;
}

bool vmm_space_translate(const vmm_space_t *space, uint64_t va, uint64_t *pa, uint64_t *flags) {
    uint16_t idx[4];
    if (!pa || !space_indices(space, va, idx))
        return false;
    uint64_t *current = table(space->root_physical);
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

bool vmm_space_unmap(vmm_space_t *space, uint64_t va, uint64_t *pa, uint64_t *flags) {
    uint16_t idx[4];
    if ((va & (PAGE_SIZE - 1)) || !space_indices(space, va, idx))
        return false;
    uint64_t *current = table(space->root_physical);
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
#ifndef DESKTOPOS_HOST_TEST
    uint64_t active;
    __asm__ volatile("mov %%cr3,%0" : "=r"(active));
    if ((active & PAGE_MASK) == space->root_physical)
        invalidate(va);
#endif
    return true;
}

static void destroy_table(uint64_t physical, unsigned level) {
    uint64_t *entries = table(physical);
    for (unsigned i = 0; i < 512; i++) {
        uint64_t entry = entries[i];
        if (!(entry & PTE_PRESENT))
            continue;
        if (level == 3 || (entry & PTE_LARGE)) {
            /* Leaf frames are owned by the mapping caller, not the page-table API. */
            continue;
        }
        destroy_table(entry & PAGE_MASK, level + 1);
        pmm_free_page(entry & PAGE_MASK);
    }
}

void vmm_space_destroy(vmm_space_t *space) {
    if (!space || !space->root_physical || space->root_physical == kernel_root_physical)
        return;
#ifndef DESKTOPOS_HOST_TEST
    uint64_t active;
    __asm__ volatile("mov %%cr3,%0" : "=r"(active));
    if ((active & PAGE_MASK) == space->root_physical)
        return;
#endif
    uint64_t *entries = table(space->root_physical);
    for (unsigned i = 0; i < 256; i++) {
        if (entries[i] & PTE_PRESENT) {
            destroy_table(entries[i] & PAGE_MASK, 1);
            pmm_free_page(entries[i] & PAGE_MASK);
        }
    }
    pmm_free_page(space->root_physical);
    space->root_physical = 0;
}

void vmm_space_activate(const vmm_space_t *space) {
    if (!space || !space->root_physical)
        return;
#ifndef DESKTOPOS_HOST_TEST
    __asm__ volatile("mov %0,%%cr3" : : "r"(space->root_physical) : "memory");
#endif
}

void vmm_activate_kernel(void) {
    if (!kernel_root_physical)
        return;
#ifndef DESKTOPOS_HOST_TEST
    __asm__ volatile("mov %0,%%cr3" : : "r"(kernel_root_physical) : "memory");
#endif
}

bool vmm_space_is_active(const vmm_space_t *space) {
    if (!space || !space->root_physical)
        return false;
#ifdef DESKTOPOS_HOST_TEST
    return false;
#else
    uint64_t active;
    __asm__ volatile("mov %%cr3,%0" : "=r"(active));
    return (active & PAGE_MASK) == space->root_physical;
#endif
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
