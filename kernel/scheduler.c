#include <kernel/log.h>
#include <kernel/memory.h>
#include <kernel/scheduler.h>
#include <kernel/string.h>

#define MAX_THREADS 16
#define STACK_SIZE 16384

struct frame {
    uint64_t r15, r14, r13, r12, r11, r10, r9, r8, rdi, rsi, rbp, rdx, rcx, rbx, rax, vector, error,
        rip, cs, rflags, rsp, ss;
};
static thread_t threads[MAX_THREADS];
static uint8_t stacks[MAX_THREADS][STACK_SIZE] ALIGNED(16);
static unsigned count, current;
static uint64_t ticks;
static bool ready;
static unsigned xstate_test_done;
extern void cpu_xstate_init_area(void *area);
extern void cpu_xstate_save(void *area);
extern void cpu_xstate_restore(const void *area);
extern void gdt_set_kernel_stack(uint64_t stack_top);
extern void syscall_set_kernel_stack(uint64_t stack_top);
extern char boot_stack_top[];

void thread_exit(void) {
    __asm__ volatile("cli");
    threads[current].active = false;
    __asm__ volatile("int $0x30");
    for (;;)
        __asm__ volatile("cli; hlt");
}

static void thread_boot(void) {
    void (*entry)(void *) = threads[current].entry;
    void *argument = threads[current].arg;
    entry(argument);
    thread_exit();
}

thread_t *thread_create(void (*entry)(void *), void *argument) {
    if (!entry)
        return 0;
    uint64_t flags;
    __asm__ volatile("pushfq; popq %0; cli" : "=r"(flags)::"memory");
    unsigned index = MAX_THREADS;
    for (unsigned i = 1; i < MAX_THREADS; i++)
        if (!threads[i].active) {
            index = i;
            break;
        }
    if (index == MAX_THREADS) {
        if (flags & (1ULL << 9))
            __asm__ volatile("sti" ::: "memory");
        return 0;
    }
    if (index >= count)
        count = index + 1;
    thread_t *thread = &threads[index];
    memset(thread, 0, sizeof(*thread));
    thread->id = index + 1;
    thread->entry = entry;
    thread->arg = argument;
    thread->active = true;
    thread->kernel_stack_top = (uint64_t)(uintptr_t)(stacks[index] + STACK_SIZE);
    cpu_xstate_init_area(thread->xstate);

    uint64_t *stack_top = (uint64_t *)(stacks[index] + STACK_SIZE);
    stack_top[-1] = (uint64_t)thread_exit;
    uint64_t *stack = stack_top - 1;
    struct frame *frame = (struct frame *)(stack - sizeof(struct frame) / sizeof(uint64_t));
    memset(frame, 0, sizeof(*frame));
    frame->rip = (uint64_t)thread_boot;
    frame->cs = 8;
    frame->rflags = 0x202;
    frame->rsp = (uint64_t)stack;
    frame->ss = 0x10;
    thread->saved_sp = frame;
    if (flags & (1ULL << 9))
        __asm__ volatile("sti" ::: "memory");
    return thread;
}

thread_t *thread_create_user(process_t *process) {
    if (!process || !process->allocated || !process->address_space.root_physical ||
        !process->entry || !process->user_stack)
        return 0;
    uint64_t flags;
    __asm__ volatile("pushfq; popq %0; cli" : "=r"(flags)::"memory");
    unsigned index = MAX_THREADS;
    for (unsigned i = 1; i < MAX_THREADS; i++)
        if (!threads[i].active) {
            index = i;
            break;
        }
    if (index == MAX_THREADS) {
        if (flags & (1ULL << 9))
            __asm__ volatile("sti" ::: "memory");
        return 0;
    }
    if (index >= count)
        count = index + 1;
    thread_t *thread = &threads[index];
    memset(thread, 0, sizeof(*thread));
    thread->id = index + 1;
    thread->process = process;
    thread->active = true;
    thread->kernel_stack_top = (uint64_t)(uintptr_t)(stacks[index] + STACK_SIZE);
    cpu_xstate_init_area(thread->xstate);

    struct frame *frame = (struct frame *)(uintptr_t)(thread->kernel_stack_top - sizeof(*frame));
    memset(frame, 0, sizeof(*frame));
    frame->vector = 48;
    frame->rip = process->entry;
    frame->cs = 0x23;
    frame->rflags = 0x202;
    frame->rsp = process->user_stack;
    frame->ss = 0x1b;
    thread->saved_sp = frame;
    if (flags & (1ULL << 9))
        __asm__ volatile("sti" ::: "memory");
    return thread;
}

static void idle(void *unused) {
    (void)unused;
    log_write(LOG_INFO, "idle kernel thread started");
    for (;;)
        __asm__ volatile("sti; hlt");
}

static void xstate_test_thread(void *argument) {
    uint64_t expected = (uint64_t)(uintptr_t)argument;
    for (unsigned iteration = 0; iteration < 64; iteration++) {
        __asm__ volatile("movq %0,%%xmm0" ::"r"(expected));
        for (volatile unsigned delay = 0; delay < 20000; delay++)
            __asm__ volatile("" ::: "memory");
        uint64_t actual;
        __asm__ volatile("movq %%xmm0,%0" : "=r"(actual));
        if (actual != expected)
            panic("FPU/SIMD state corrupted across preemption");
        scheduler_yield();
    }
    unsigned completed = __atomic_add_fetch(&xstate_test_done, 1, __ATOMIC_RELAXED);
    if (completed == 2)
        log_write(LOG_INFO, "Scheduler/XSTATE self-test passed");
}

static void start_xstate_self_test(void) {
    xstate_test_done = 0;
    if (!thread_create(xstate_test_thread, (void *)(uintptr_t)0x1122334455667788ULL) ||
        !thread_create(xstate_test_thread, (void *)(uintptr_t)0x8877665544332211ULL))
        panic("failed to create scheduler self-test threads");
}

void scheduler_init(void) {
    memset(threads, 0, sizeof(threads));
    count = 1;
    current = 0;
    ticks = 0;
    threads[0].id = 1;
    threads[0].active = true;
    threads[0].kernel_stack_top = (uint64_t)(uintptr_t)boot_stack_top;
    cpu_xstate_init_area(threads[0].xstate);
    ready = true;
    if (!thread_create(idle, 0))
        panic("failed to create idle thread");
    start_xstate_self_test();
    log_write(LOG_INFO, "Scheduler initialized: preemptive single-core round robin");
}

void *scheduler_switch_frame(void *frame) {
    if (!ready || count < 2)
        return frame;
    threads[current].saved_sp = frame;
    cpu_xstate_save(threads[current].xstate);
    process_t *retired = 0;
    if (!threads[current].active) {
        retired = threads[current].process;
        threads[current].process = 0;
    }
    for (unsigned offset = 1; offset <= count; offset++) {
        unsigned next = (current + offset) % count;
        if (!threads[next].active)
            continue;
        current = next;
        cpu_xstate_restore(threads[current].xstate);
        if (threads[current].process)
            vmm_space_activate(&threads[current].process->address_space);
        else
            vmm_activate_kernel();
        gdt_set_kernel_stack(threads[current].kernel_stack_top);
        syscall_set_kernel_stack(threads[current].kernel_stack_top);
        if (retired) {
            uint64_t pid = retired->pid;
            if (process_destroy(retired))
                klogf(LOG_INFO, "USER_PROCESS_REAPED pid=%u", (unsigned)pid);
        }
        return threads[current].saved_sp;
    }
    panic("scheduler has no runnable thread");
}

process_t *scheduler_current_process(void) { return ready ? threads[current].process : 0; }

void scheduler_yield(void) {
    if (ready)
        __asm__ volatile("int $0x30" ::: "memory");
}

void scheduler_tick(void) { ticks++; }
uint64_t scheduler_ticks(void) { return ticks; }
