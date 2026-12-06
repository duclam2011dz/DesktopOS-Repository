#ifndef DESKTOPOS_UTIL_H
#define DESKTOPOS_UTIL_H
#include <kernel/types.h>
typedef struct list_node {
    struct list_node *next;
    void *value;
} list_node_t;
typedef struct {
    void **items;
    size_t length, capacity;
} dynarray_t;
void list_push(list_node_t **head, list_node_t *node, void *value);
bool dynarray_push(dynarray_t *array, void *value);
void dynarray_destroy(dynarray_t *array);
static inline bool bit_test(uint64_t word, unsigned bit) {
    return bit < 64 && ((word >> bit) & 1u);
}
static inline uint64_t bit_set(uint64_t word, unsigned bit) {
    return bit < 64 ? word | (1ULL << bit) : word;
}
static inline uint64_t bit_clear(uint64_t word, unsigned bit) {
    return bit < 64 ? word & ~(1ULL << bit) : word;
}
#endif
