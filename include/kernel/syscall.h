#ifndef DESKTOPOS_SYSCALL_H
#define DESKTOPOS_SYSCALL_H
#include <desktopos/abi.h>
#include <kernel/types.h>

typedef desktopos_syscall_result_t syscall_result_t;

void syscall_init(void);
void syscall_set_kernel_stack(uint64_t stack_top);
struct interrupt_frame;
void *syscall_dispatch_frame(struct interrupt_frame *frame);

#endif
