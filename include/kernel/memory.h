#ifndef DESKTOPOS_MEMORY_H
#define DESKTOPOS_MEMORY_H
#include <kernel/types.h>
typedef struct {
    uint64_t base, length;
    bool usable;
} pmm_range_t;
typedef struct {
    uint64_t root_physical;
} vmm_space_t;
void pmm_init(void);
void pmm_init_ranges(const pmm_range_t *ranges, size_t count);
uint64_t pmm_alloc_page(void);
void pmm_free_page(uint64_t physical);
uint64_t pmm_total_pages(void);
uint64_t pmm_free_pages(void);
void pmm_reserve_range(uint64_t physical, uint64_t length);
void vmm_init(void);
bool vmm_map(uint64_t virtual_address, uint64_t physical_address, uint64_t flags);
bool vmm_unmap(uint64_t virtual_address, uint64_t *physical_address, uint64_t *flags);
bool vmm_translate(uint64_t virtual_address, uint64_t *physical_address, uint64_t *flags);
bool vmm_space_create(vmm_space_t *space);
void vmm_space_destroy(vmm_space_t *space);
bool vmm_space_map(vmm_space_t *space, uint64_t virtual_address, uint64_t physical_address,
                   uint64_t flags);
bool vmm_space_unmap(vmm_space_t *space, uint64_t virtual_address, uint64_t *physical_address,
                     uint64_t *flags);
bool vmm_space_translate(const vmm_space_t *space, uint64_t virtual_address,
                         uint64_t *physical_address, uint64_t *flags);
void vmm_space_activate(const vmm_space_t *space);
void vmm_activate_kernel(void);
bool vmm_space_is_active(const vmm_space_t *space);
uint64_t vmm_kernel_root_physical(void);
void *vmm_phys_to_virt(uint64_t physical_address);
bool ioapic_active(void);
void *kmalloc(size_t size);
void kfree(void *ptr);
void heap_init(void);
bool heap_request_size(size_t requested, size_t *aligned_size);
void memory_stats(uint64_t *total, uint64_t *free_pages, uint64_t *heap_used);
#endif
