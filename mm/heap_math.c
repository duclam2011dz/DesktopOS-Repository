#include <kernel/memory.h>

bool heap_request_size(size_t requested, size_t *aligned_size) {
    if (!requested || !aligned_size || requested > SIZE_MAX - 15)
        return false;
    *aligned_size = (requested + 15) & ~(size_t)15;
    return true;
}
