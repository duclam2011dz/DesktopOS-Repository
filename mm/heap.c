#include <kernel/log.h>
#include <kernel/memory.h>
#include <kernel/string.h>

#define PAGE_SIZE 4096ULL
#define BLOCK_MAGIC 0x48454150424c4f43ULL

typedef struct __attribute__((aligned(16))) block {
    size_t size;
    uint64_t magic;
    bool free;
    struct block *next;
} block_t;

extern uint8_t __heap_start[];
static uint8_t *const heap_base = __heap_start;
static size_t committed, limit, used;
static block_t *head;

static bool add_overflow(size_t a, size_t b, size_t *result) {
    if (b > SIZE_MAX - a)
        return true;
    *result = a + b;
    return false;
}

static bool commit_page(void) {
    if (committed > limit || limit - committed < PAGE_SIZE)
        return false;
    uint64_t physical = pmm_alloc_page();
    if (!physical)
        return false;
    uint64_t virtual_address = (uint64_t)(uintptr_t)(heap_base + committed);
    if (!vmm_map(virtual_address, physical, 3)) {
        pmm_free_page(physical);
        return false;
    }
    memset((void *)(uintptr_t)virtual_address, 0, PAGE_SIZE);
    if (committed == 0) {
        head = (block_t *)heap_base;
        head->size = PAGE_SIZE - sizeof(*head);
        head->magic = BLOCK_MAGIC;
        head->free = true;
        head->next = 0;
    } else {
        block_t *last = head;
        while (last->next)
            last = last->next;
        uintptr_t page_start = (uintptr_t)(heap_base + committed);
        uintptr_t last_end = (uintptr_t)(last + 1) + last->size;
        if (last->free && last_end == page_start) {
            last->size += PAGE_SIZE;
        } else {
            block_t *next = (block_t *)page_start;
            next->size = PAGE_SIZE - sizeof(*next);
            next->magic = BLOCK_MAGIC;
            next->free = true;
            next->next = 0;
            last->next = next;
        }
    }
    committed += PAGE_SIZE;
    return true;
}

void heap_init(void) {
    committed = used = 0;
    limit = (size_t)(pmm_total_pages() * PAGE_SIZE);
    head = 0;
    if (!commit_page())
        log_write(LOG_ERROR, "Heap initialization failed: no mapped pages available");
}

void *kmalloc(size_t size) {
    if (!heap_request_size(size, &size))
        return 0;
    for (;;) {
        for (block_t *block = head; block; block = block->next) {
            if (!block->free || block->magic != BLOCK_MAGIC || block->size < size)
                continue;
            size_t needed;
            if (!add_overflow(size, sizeof(block_t), &needed) && block->size >= needed &&
                block->size - needed >= 16) {
                block_t *next = (block_t *)((uint8_t *)(block + 1) + size);
                next->size = block->size - needed;
                next->magic = BLOCK_MAGIC;
                next->free = true;
                next->next = block->next;
                block->next = next;
                block->size = size;
            }
            size_t new_used;
            if (add_overflow(used, block->size, &new_used))
                return 0;
            block->free = false;
            used = new_used;
            return block + 1;
        }
        if (!commit_page())
            return 0;
    }
}

void kfree(void *pointer) {
    if (!pointer || !committed)
        return;
    uintptr_t address = (uintptr_t)pointer;
    uintptr_t begin = (uintptr_t)heap_base + sizeof(block_t);
    uintptr_t end = (uintptr_t)heap_base + committed;
    if ((address & 15) || address < begin || address >= end)
        return;
    block_t *block = (block_t *)pointer - 1;
    if (block->magic != BLOCK_MAGIC || block->free || block->size > end - address)
        return;
    block->free = true;
    used -= block->size;
    for (block_t *current = head; current && current->next;) {
        block_t *next = current->next;
        if (current->free && next->free) {
            current->size += sizeof(*current) + next->size;
            current->next = next->next;
            next->magic = 0;
        } else {
            current = next;
        }
    }
}

void memory_stats(uint64_t *total, uint64_t *free_pages, uint64_t *heap_used) {
    if (total)
        *total = pmm_total_pages();
    if (free_pages)
        *free_pages = pmm_free_pages();
    if (heap_used)
        *heap_used = used;
}
