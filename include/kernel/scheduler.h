#ifndef DESKTOPOS_SCHEDULER_H
#define DESKTOPOS_SCHEDULER_H
#include <kernel/process.h>
#include <kernel/types.h>
typedef struct ALIGNED(64) thread {
    uint64_t id;
    void *saved_sp;
    void (*entry)(void *);
    void *arg;
    process_t *process;
    uint64_t kernel_stack_top;
    bool active;
    uint8_t xstate[1024] ALIGNED(64);
} thread_t;
void scheduler_init(void);
thread_t *thread_create(void (*entry)(void *), void *arg);
thread_t *thread_create_user(process_t *process);
process_t *scheduler_current_process(void);
void scheduler_yield(void);
void thread_exit(void) __attribute__((noreturn));
void *scheduler_switch_frame(void *frame);
void scheduler_tick(void);
uint64_t scheduler_ticks(void);
#endif
