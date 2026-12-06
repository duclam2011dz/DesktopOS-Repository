#ifndef DESKTOPOS_ASSERT_H
#define DESKTOPOS_ASSERT_H
#include <kernel/log.h>
#define KASSERT(expr)                                                                              \
    do {                                                                                           \
        if (!(expr)) {                                                                             \
            klogf(LOG_FATAL, "assertion failed: %s (%s:%u)", #expr, __FILE__, (unsigned)__LINE__); \
            panic("kernel assertion failed");                                                      \
        }                                                                                          \
    } while (0)
#endif
