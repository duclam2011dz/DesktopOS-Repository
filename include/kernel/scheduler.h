#ifndef DESKTOPOS_SCHEDULER_H
#define DESKTOPOS_SCHEDULER_H
#include <kernel/types.h>
typedef struct thread { uint64_t id; void *saved_sp; void (*entry)(void *); void *arg; bool active; } thread_t;
void scheduler_init(void);
thread_t *thread_create(void (*entry)(void *),void *arg);
void scheduler_tick(void);
uint64_t scheduler_ticks(void);
#endif
