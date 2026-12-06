#ifndef DESKTOPOS_TYPES_H
#define DESKTOPOS_TYPES_H
#include <stddef.h>
#include <stdint.h>
#ifndef __cplusplus
typedef _Bool bool;
#define true 1
#define false 0
#endif
#ifndef NULL
#define NULL ((void *)0)
#endif
#define PACKED __attribute__((packed))
#define ALIGNED(n) __attribute__((aligned(n)))
#define UNUSED __attribute__((unused))
typedef enum {
    K_OK = 0,
    K_ERR = -1,
    K_ENOMEM = -2,
    K_EINVAL = -3,
    K_EROFS = -4,
    K_ENOENT = -5,
    K_EOVERFLOW = -6
} kstatus_t;
#endif
