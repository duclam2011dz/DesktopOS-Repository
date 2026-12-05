#include <kernel/input.h>
#include <kernel/log.h>
#include <kernel/types.h>

static uint8_t inb(uint16_t port) {
    uint8_t value;
    __asm__ volatile("inb %1,%0" : "=a"(value) : "Nd"(port));
    return value;
}

static void outb(uint16_t port, uint8_t value) {
    __asm__ volatile("outb %0,%1" ::"a"(value), "Nd"(port));
}
static volatile uint64_t keyboard_irq_count, mouse_irq_count;

static bool wait_input_empty(void) {
    for (uint32_t i = 0; i < 100000; i++)
        if (!(inb(0x64) & 2))
            return true;
    return false;
}

static bool wait_output_full(void) {
    for (uint32_t i = 0; i < 100000; i++)
        if (inb(0x64) & 1)
            return true;
    return false;
}

static bool controller_command(uint8_t command) {
    if (!wait_input_empty())
        return false;
    outb(0x64, command);
    return true;
}

static bool controller_write(uint8_t value) {
    if (!wait_input_empty())
        return false;
    outb(0x60, value);
    return true;
}

static bool controller_read(uint8_t *value) {
    if (!value || !wait_output_full())
        return false;
    *value = inb(0x60);
    return true;
}

static bool device_write(bool mouse, uint8_t value) {
    if (mouse && !controller_command(0xd4))
        return false;
    if (!controller_write(value))
        return false;
    uint8_t response;
    return controller_read(&response) && response == 0xfa;
}

void input_init(void) {
    input_core_reset();
    keyboard_irq_count = mouse_irq_count = 0;
    if (!controller_command(0xad) || !controller_command(0xa7))
        goto unavailable;
    while (inb(0x64) & 1)
        (void)inb(0x60);
    uint8_t config;
    if (!controller_command(0x20) || !controller_read(&config))
        goto unavailable;
    config &= (uint8_t) ~((1u << 0) | (1u << 1) | (1u << 4) | (1u << 5));
    config |= 1u << 6; /* Translate keyboard set 2 scancodes to set 1. */
    if (!controller_command(0x60) || !controller_write(config))
        goto unavailable;
    if (!controller_command(0xae) || !controller_command(0xa8))
        goto unavailable;
    if (!device_write(false, 0xf5) || !device_write(false, 0xf0) || !device_write(false, 1) ||
        !device_write(false, 0xf4))
        goto unavailable;
    if (!device_write(true, 0xf6) || !device_write(true, 0xf4))
        goto unavailable;
    config |= 3;
    if (!controller_command(0x60) || !controller_write(config))
        goto unavailable;
    klogf(LOG_INFO, "PS/2 devices enabled; controller config=%x", (unsigned)config);
    return;

unavailable:
    log_write(LOG_WARN, "PS/2 controller unavailable; input devices remain disabled");
}

void input_irq(uint8_t irq) {
    if (irq != 1 && irq != 12)
        return;
    if (irq == 1)
        keyboard_irq_count++;
    else
        mouse_irq_count++;
    (void)input_raw_push(irq == 1 ? 1 : 2, inb(0x60));
}

void input_log_irq_progress(void) {
    static bool keyboard_logged, mouse_logged;
    if (!keyboard_logged && keyboard_irq_count) {
        keyboard_logged = true;
        log_write(LOG_DEBUG, "Keyboard IRQ bytes received");
    }
    if (!mouse_logged && mouse_irq_count) {
        mouse_logged = true;
        log_write(LOG_DEBUG, "Mouse IRQ bytes received");
    }
}
