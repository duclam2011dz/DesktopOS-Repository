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
static uint8_t controller_config;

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
    for (unsigned attempt = 0; attempt < 3; attempt++) {
        if (mouse && !controller_command(0xd4))
            return false;
        if (!controller_write(value))
            return false;
        uint8_t response;
        if (!controller_read(&response))
            return false;
        if (input_ps2_response_is_ack(response))
            return true;
        if (!input_ps2_response_is_resend(response))
            return false;
    }
    return false;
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
    config &= (uint8_t) ~((1u << 0) | (1u << 1) | (1u << 4) | (1u << 5) | (1u << 6));
    if (!controller_command(0x60) || !controller_write(config))
        goto unavailable;
    if (!controller_command(0xae) || !controller_command(0xa8))
        goto unavailable;
    if (!device_write(false, 0xf5) || !device_write(false, 0xf0) || !device_write(false, 2) ||
        !device_write(false, 0xf4))
        goto unavailable;
    if (!device_write(true, 0xf6) || !device_write(true, 0xf4))
        goto unavailable;
    config |= 3;
    if (!controller_command(0x60) || !controller_write(config))
        goto unavailable;
    controller_config = config;
    klogf(LOG_INFO, "PS/2 devices enabled; controller config=%x", (unsigned)config);
    return;

unavailable:
    log_write(LOG_WARN, "PS/2 controller unavailable; input devices remain disabled");
}

void input_sync_keyboard_leds(void) {
    uint8_t leds;
    if (!input_caps_led_update(&leds))
        return;
    uint64_t flags;
    __asm__ volatile("pushfq; popq %0; cli" : "=r"(flags)::"memory");
    uint8_t disabled = controller_config & (uint8_t)~3u;
    bool ok = controller_command(0x60) && controller_write(disabled) && device_write(false, 0xed) &&
              device_write(false, leds);
    uint8_t restored = controller_config;
    if (!ok)
        log_write(LOG_WARN, "PS/2 keyboard LED update failed");
    if (!controller_command(0x60) || !controller_write(restored))
        log_write(LOG_WARN, "PS/2 keyboard IRQ could not be restored after LED update");
    if (flags & (1ULL << 9))
        __asm__ volatile("sti" ::: "memory");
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
