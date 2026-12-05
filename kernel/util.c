#include <kernel/memory.h>
#include <kernel/util.h>
void list_push(list_node_t **head, list_node_t *node, void *value) {
    if (!head || !node)
        return;
    node->value = value;
    node->next = *head;
    *head = node;
}
bool dynarray_push(dynarray_t *a, void *v) {
    if (!a)
        return false;
    if (a->length == a->capacity) {
        size_t c = a->capacity ? a->capacity * 2 : 8;
        if (c < a->capacity || c > SIZE_MAX / sizeof(void *))
            return false;
        void **p = kmalloc(c * sizeof(void *));
        if (!p)
            return false;
        for (size_t i = 0; i < a->length; i++)
            p[i] = a->items[i];
        kfree(a->items);
        a->items = p;
        a->capacity = c;
    }
    a->items[a->length++] = v;
    return true;
}
void dynarray_destroy(dynarray_t *a) {
    if (!a)
        return;
    kfree(a->items);
    a->items = 0;
    a->length = 0;
    a->capacity = 0;
}
