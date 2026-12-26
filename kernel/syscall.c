#include "../fs/vfs.h"
#include <kernel/apps.h>
#include <kernel/log.h>
#include <kernel/process.h>
#include <kernel/scheduler.h>
#include <kernel/string.h>
#include <kernel/syscall.h>

#define MSR_EFER 0xc0000080u
#define MSR_STAR 0xc0000081u
#define MSR_LSTAR 0xc0000082u
#define MSR_FMASK 0xc0000084u
#define MSR_GS_BASE 0xc0000101u
#define MSR_KERNEL_GS_BASE 0xc0000102u

struct syscall_cpu_state {
    uint64_t kernel_rsp;
    uint64_t user_rsp;
};
static struct syscall_cpu_state syscall_cpu;
extern void syscall_entry(void);
extern char boot_stack_top[];

static uint64_t read_msr(uint32_t msr) {
    uint32_t low, high;
    __asm__ volatile("rdmsr" : "=a"(low), "=d"(high) : "c"(msr));
    return ((uint64_t)high << 32) | low;
}

static void write_msr(uint32_t msr, uint64_t value) {
    __asm__ volatile("wrmsr" : : "c"(msr), "a"((uint32_t)value), "d"((uint32_t)(value >> 32)));
}

void syscall_set_kernel_stack(uint64_t stack_top) { syscall_cpu.kernel_rsp = stack_top; }

void syscall_init(void) {
    syscall_cpu = (struct syscall_cpu_state){.kernel_rsp = (uint64_t)(uintptr_t)boot_stack_top};
    write_msr(MSR_GS_BASE, (uint64_t)(uintptr_t)&syscall_cpu);
    write_msr(MSR_KERNEL_GS_BASE, 0);
    write_msr(MSR_EFER, read_msr(MSR_EFER) | 1);
    write_msr(MSR_STAR, (0x13ULL << 48) | (0x08ULL << 32));
    write_msr(MSR_LSTAR, (uint64_t)(uintptr_t)syscall_entry);
    write_msr(MSR_FMASK, (1ULL << 8) | (1ULL << 9) | (1ULL << 10));
    log_write(LOG_INFO, "x86-64 SYSCALL entry configured");
}

struct interrupt_frame {
    uint64_t r15, r14, r13, r12, r11, r10, r9, r8, rdi, rsi, rbp, rdx, rcx, rbx, rax, vector, error,
        rip, cs, rflags, rsp, ss;
};

static syscall_result_t invoke(struct interrupt_frame *frame) {
    process_t *process = scheduler_current_process();
    if (!process)
        return (syscall_result_t){.value = -1, .error = DESKTOPOS_ENOSYS};
    switch (frame->rax) {
    case DESKTOPOS_SYS_EXIT:
        if (!(process->capabilities & APP_CAP_PROCESS_EXIT))
            return (syscall_result_t){.value = -1, .error = DESKTOPOS_EACCES};
        thread_exit();
    case DESKTOPOS_SYS_GETPID:
        return (syscall_result_t){.value = (int64_t)process->pid};
    case DESKTOPOS_SYS_YIELD:
        scheduler_yield();
        return (syscall_result_t){0};
    case DESKTOPOS_SYS_WRITE: {
        if (!(process->capabilities & APP_CAP_LOG_WRITE))
            return (syscall_result_t){.value = -1, .error = DESKTOPOS_EACCES};
        uint64_t length = frame->rsi;
        if (length > DESKTOPOS_SYS_MAX_WRITE)
            return (syscall_result_t){.value = -1, .error = DESKTOPOS_EINVAL};
        char message[DESKTOPOS_SYS_MAX_WRITE + 1];
        if (!process_copy_from_user(process, message, frame->rdi, (size_t)length))
            return (syscall_result_t){.value = -1, .error = DESKTOPOS_EFAULT};
        message[length] = 0;
        log_write(LOG_INFO, message);
        return (syscall_result_t){.value = (int64_t)length};
    }
    case DESKTOPOS_SYS_VFS_READ: {
        if (!(process->capabilities & APP_CAP_VFS_READ))
            return (syscall_result_t){.value = -1, .error = DESKTOPOS_EACCES};
        uint64_t requested = frame->r10;
        if (requested > DESKTOPOS_SYS_MAX_VFS_READ)
            return (syscall_result_t){.value = -1, .error = DESKTOPOS_EINVAL};
        char path[DESKTOPOS_SYS_MAX_PATH];
        bool terminated = false;
        for (size_t i = 0; i < sizeof(path); i++) {
            if (frame->rdi > UINT64_MAX - i ||
                !process_copy_from_user(process, &path[i], frame->rdi + i, 1))
                return (syscall_result_t){.value = -1, .error = DESKTOPOS_EFAULT};
            if (!path[i]) {
                terminated = i != 0;
                break;
            }
        }
        if (!terminated)
            return (syscall_result_t){.value = -1, .error = DESKTOPOS_EINVAL};
        const vfs_node_t *node = vfs_lookup(path);
        if (!node)
            return (syscall_result_t){.value = -1, .error = DESKTOPOS_ENOENT};
        uint8_t data[DESKTOPOS_SYS_MAX_VFS_READ];
        size_t bytes_read = 0;
        if (vfs_read(node, frame->rsi, data, (size_t)requested, &bytes_read) != K_OK)
            return (syscall_result_t){.value = -1, .error = DESKTOPOS_EINVAL};
        if (bytes_read && !process_copy_to_user(process, frame->rdx, data, bytes_read))
            return (syscall_result_t){.value = -1, .error = DESKTOPOS_EFAULT};
        return (syscall_result_t){.value = (int64_t)bytes_read};
    }
    case DESKTOPOS_SYS_GUI_SUBMIT: {
        if (!(process->capabilities & APP_CAP_GUI))
            return (syscall_result_t){.value = -1, .error = DESKTOPOS_EACCES};
        uint64_t count = frame->rsi;
        if (count > DESKTOPOS_GUI_MAX_COMMANDS)
            return (syscall_result_t){.value = -1, .error = DESKTOPOS_EINVAL};
        desktopos_gui_command_t commands[DESKTOPOS_GUI_MAX_COMMANDS];
        if (count && !process_copy_from_user(process, commands, frame->rdi,
                                             (size_t)count * sizeof(commands[0])))
            return (syscall_result_t){.value = -1, .error = DESKTOPOS_EFAULT};
        if (!process_gui_submit(process, commands, (size_t)count))
            return (syscall_result_t){.value = -1, .error = DESKTOPOS_EINVAL};
        return (syscall_result_t){.value = (int64_t)count};
    }
    case DESKTOPOS_SYS_EVENT_POLL: {
        if (!(process->capabilities & APP_CAP_EVENTS))
            return (syscall_result_t){.value = -1, .error = DESKTOPOS_EACCES};
        uint64_t capacity = frame->rsi;
        if (capacity > DESKTOPOS_SYS_MAX_EVENTS)
            return (syscall_result_t){.value = -1, .error = DESKTOPOS_EINVAL};
        desktopos_event_t events[DESKTOPOS_SYS_MAX_EVENTS];
        size_t available = process->event_count;
        if (available > capacity)
            available = (size_t)capacity;
        size_t bytes = available * sizeof(events[0]);
        if (bytes && !process_user_write_range_valid(process, frame->rdi, bytes))
            return (syscall_result_t){.value = -1, .error = DESKTOPOS_EFAULT};
        size_t count = process_event_read(process, events, (size_t)capacity);
        if (count && !process_copy_to_user(process, frame->rdi, events, count * sizeof(events[0])))
            return (syscall_result_t){.value = -1, .error = DESKTOPOS_EFAULT};
        return (syscall_result_t){.value = (int64_t)count};
    }
    default:
        return (syscall_result_t){.value = -1, .error = DESKTOPOS_ENOSYS};
    }
}

void *syscall_dispatch_frame(struct interrupt_frame *frame) {
    syscall_result_t result = invoke(frame);
    frame->rax = (uint64_t)result.value;
    frame->rdx = result.error;
    return frame;
}
