#ifndef DESKTOPOS_MEMORY_H
#define DESKTOPOS_MEMORY_H
#include <kernel/types.h>
void pmm_init(void);
uint64_t pmm_alloc_page(void);
void pmm_free_page(uint64_t physical);
uint64_t pmm_total_pages(void);
uint64_t pmm_free_pages(void);
void vmm_init(void);
bool vmm_map(uint64_t virtual_address, uint64_t physical_address, uint64_t flags);
void *kmalloc(size_t size);
void kfree(void *ptr);
void heap_init(void);
void memory_stats(uint64_t *total, uint64_t *free_pages, uint64_t *heap_used);
#endif
