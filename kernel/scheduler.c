#include <kernel/log.h>
#include <kernel/scheduler.h>
#include <kernel/string.h>
#define MAX_THREADS 8
#define STACK_SIZE 16384
struct frame {
    uint64_t r15, r14, r13, r12, r11, r10, r9, r8, rdi, rsi, rbp, rdx, rcx, rbx, rax, vector, error,
        rip, cs, rflags, rsp, ss;
};
static thread_t threads[MAX_THREADS];
static uint8_t stacks[MAX_THREADS][STACK_SIZE] __attribute__((aligned(16)));
static unsigned count, current;
static uint64_t ticks;
static bool ready;
static void thread_exit(void) {
    for (;;)
        __asm__ volatile("cli; hlt");
}
static void thread_boot(void) {
    unsigned i = current;
    void (*fn)(void *) = threads[i].entry;
    void *arg = threads[i].arg;
    fn(arg);
    thread_exit();
}
thread_t *thread_create(void (*fn)(void *), void *arg) {
    if (!fn || count >= MAX_THREADS)
        return 0;
    unsigned i = count++;
    thread_t *t = &threads[i];
    t->id = i + 1;
    t->entry = fn;
    t->arg = arg;
    t->active = true;
    uint64_t *sp = (uint64_t *)(stacks[i] + STACK_SIZE - 8);
    *sp = (uint64_t)thread_exit;
    struct frame *f = (struct frame *)(sp - sizeof(struct frame) / 8);
    memset(f, 0, sizeof(*f));
    f->rip = (uint64_t)thread_boot;
    f->cs = 8;
    f->rflags = 0x202;
    f->rsp = (uint64_t)sp;
    f->ss = 0x10;
    t->saved_sp = f;
    return t;
}
static void idle(void *unused) {
    (void)unused;
    log_write(LOG_INFO, "idle kernel thread started; PIT context switching active");
    for (;;)
        __asm__ volatile("sti; hlt");
}
void scheduler_init(void) {
    memset(threads, 0, sizeof(threads));
    count = 1;
    current = 0;
    threads[0].id = 1;
    threads[0].active = true;
    ready = true;
    (void)thread_create(idle, 0);
    log_write(LOG_INFO, "Scheduler initialized: PIT preemption, uniprocessor");
}
void *scheduler_switch_frame(void *frame) {
    if (!ready || count < 2)
        return frame;
    threads[current].saved_sp = frame;
    for (unsigned n = 1; n <= count; n++) {
        unsigned i = (current + n) % count;
        if (threads[i].active) {
            current = i;
            return threads[i].saved_sp;
        }
    }
    return frame;
}
void scheduler_tick(void) { ticks++; }
uint64_t scheduler_ticks(void) { return ticks; }
