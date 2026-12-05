#include <kernel/log.h>
#include <kernel/memory.h>
#include <kernel/string.h>
#define HEAP_BYTES (2 * 1024 * 1024)
#define ALIGN_UP(x, a) (((x) + (a)-1) & ~((a)-1))
static uint8_t heap[HEAP_BYTES] ALIGNED(4096);
typedef struct __attribute__((aligned(16))) block {
    size_t size;
    bool free;
    struct block *next;
} block_t;
static block_t *head;
static size_t used;
void heap_init(void) {
    head = (block_t *)heap;
    head->size = HEAP_BYTES - sizeof(*head);
    head->free = true;
    head->next = 0;
}
void *kmalloc(size_t size) {
    if (!size)
        return 0;
    size = ALIGN_UP(size, 16);
    for (block_t *b = head; b; b = b->next)
        if (b->free && b->size >= size) {
            if (b->size >= size + sizeof(*b) + 16) {
                block_t *n = (block_t *)((uint8_t *)(b + 1) + size);
                n->size = b->size - sizeof(*b) - size;
                n->free = true;
                n->next = b->next;
                b->next = n;
                b->size = size;
            }
            b->free = false;
            used += b->size;
            return b + 1;
        }
    return 0;
}
void kfree(void *p) {
    if (!p)
        return;
    if ((uint8_t *)p < heap + sizeof(block_t) || (uint8_t *)p >= heap + HEAP_BYTES)
        return;
    block_t *b = (block_t *)p - 1;
    if (b->free)
        return;
    b->free = true;
    used -= b->size;
    for (block_t *i = head; i && i->next;) {
        if (i->free && i->next->free) {
            i->size += sizeof(*i) + i->next->size;
            i->next = i->next->next;
        } else
            i = i->next;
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
