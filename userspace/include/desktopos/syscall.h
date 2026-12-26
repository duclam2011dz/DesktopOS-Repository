#ifndef DESKTOPOS_USER_SYSCALL_H
#define DESKTOPOS_USER_SYSCALL_H
#include <desktopos/abi.h>
#include <stddef.h>
#include <stdint.h>

static inline desktopos_syscall_result_t desktopos_call(uint64_t number, uint64_t arg0,
                                                        uint64_t arg1, uint64_t arg2) {
    register uint64_t rax __asm__("rax") = number;
    register uint64_t rdi __asm__("rdi") = arg0;
    register uint64_t rsi __asm__("rsi") = arg1;
    register uint64_t rdx __asm__("rdx") = arg2;
    __asm__ volatile("syscall"
                     : "+a"(rax), "+d"(rdx)
                     : "D"(rdi), "S"(rsi)
                     : "rcx", "r11", "memory");
    return (desktopos_syscall_result_t){.value = (int64_t)rax, .error = rdx};
}

static inline desktopos_syscall_result_t
desktopos_call4(uint64_t number, uint64_t arg0, uint64_t arg1, uint64_t arg2, uint64_t arg3) {
    register uint64_t rax __asm__("rax") = number;
    register uint64_t rdi __asm__("rdi") = arg0;
    register uint64_t rsi __asm__("rsi") = arg1;
    register uint64_t rdx __asm__("rdx") = arg2;
    register uint64_t r10 __asm__("r10") = arg3;
    __asm__ volatile("syscall"
                     : "+a"(rax), "+d"(rdx)
                     : "D"(rdi), "S"(rsi), "r"(r10)
                     : "rcx", "r11", "memory");
    return (desktopos_syscall_result_t){.value = (int64_t)rax, .error = rdx};
}

static inline desktopos_syscall_result_t desktopos_write(const void *data, size_t size) {
    return desktopos_call(DESKTOPOS_SYS_WRITE, (uint64_t)(uintptr_t)data, size, 0);
}
static inline desktopos_syscall_result_t desktopos_getpid(void) {
    return desktopos_call(DESKTOPOS_SYS_GETPID, 0, 0, 0);
}
static inline desktopos_syscall_result_t desktopos_yield(void) {
    return desktopos_call(DESKTOPOS_SYS_YIELD, 0, 0, 0);
}
static inline desktopos_syscall_result_t desktopos_vfs_read(const char *path, uint64_t offset,
                                                            void *buffer, size_t size) {
    return desktopos_call4(DESKTOPOS_SYS_VFS_READ, (uint64_t)(uintptr_t)path, offset,
                           (uint64_t)(uintptr_t)buffer, size);
}
static inline desktopos_syscall_result_t
desktopos_gui_submit(const desktopos_gui_command_t *commands, size_t count) {
    return desktopos_call(DESKTOPOS_SYS_GUI_SUBMIT, (uint64_t)(uintptr_t)commands, count, 0);
}
static inline desktopos_syscall_result_t desktopos_event_poll(desktopos_event_t *events,
                                                              size_t capacity) {
    return desktopos_call(DESKTOPOS_SYS_EVENT_POLL, (uint64_t)(uintptr_t)events, capacity, 0);
}

#endif
