#include <kernel/input.h>
#include <kernel/string.h>

#define EVENT_CAPACITY 128
#define RAW_CAPACITY 256
#define RING_NEXT(i, cap) (((i) + 1) & ((cap)-1))

struct raw_byte {
    uint8_t source, byte;
};
static struct raw_byte raw[RAW_CAPACITY];
static volatile uint16_t raw_head, raw_tail;
static volatile bool raw_overflow;
static keyboard_event_t key_events[EVENT_CAPACITY];
static mouse_event_t mouse_events[EVENT_CAPACITY];
static volatile uint16_t key_head, key_tail, mouse_head, mouse_tail;
static volatile bool key_overflow, mouse_overflow;
static bool extended, shift_down;
static uint8_t packet[3], packet_index, mouse_buttons;

void input_core_reset(void) {
    raw_head = raw_tail = key_head = key_tail = mouse_head = mouse_tail = 0;
    raw_overflow = key_overflow = mouse_overflow = false;
    extended = shift_down = false;
    packet_index = mouse_buttons = 0;
    memset(raw, 0, sizeof(raw));
    memset(key_events, 0, sizeof(key_events));
    memset(mouse_events, 0, sizeof(mouse_events));
}

static bool raw_push(uint8_t source, uint8_t byte) {
    uint16_t next = RING_NEXT(raw_head, RAW_CAPACITY);
    if (next == raw_tail) {
        raw_overflow = true;
        return false;
    }
    raw[raw_head] = (struct raw_byte){source, byte};
    raw_head = next;
    return true;
}

static void key_push(keyboard_event_t event) {
    uint16_t next = RING_NEXT(key_head, EVENT_CAPACITY);
    if (next == key_tail) {
        key_overflow = true;
        return;
    }
    key_events[key_head] = event;
    key_head = next;
}

static void mouse_push(mouse_event_t event) {
    uint16_t next = RING_NEXT(mouse_head, EVENT_CAPACITY);
    if (next == mouse_tail) {
        mouse_overflow = true;
        return;
    }
    mouse_events[mouse_head] = event;
    mouse_head = next;
}

static uint8_t ascii_for(uint8_t code, bool shift) {
    static const char plain[] = {0,   27,  '1',  '2',  '3',  '4', '5', '6',  '7', '8', '9', '0',
                                 '-', '=', '\b', '\t', 'q',  'w', 'e', 'r',  't', 'y', 'u', 'i',
                                 'o', 'p', '[',  ']',  '\n', 0,   'a', 's',  'd', 'f', 'g', 'h',
                                 'j', 'k', 'l',  ';',  '\'', '`', 0,   '\\', 'z', 'x', 'c', 'v',
                                 'b', 'n', 'm',  ',',  '.',  '/', 0,   '*',  0,   ' '};
    static const char shifted[] = {0,   27,  '!',  '@',  '#',  '$', '%', '^', '&', '*', '(', ')',
                                   '_', '+', '\b', '\t', 'Q',  'W', 'E', 'R', 'T', 'Y', 'U', 'I',
                                   'O', 'P', '{',  '}',  '\n', 0,   'A', 'S', 'D', 'F', 'G', 'H',
                                   'J', 'K', 'L',  ':',  '"',  '~', 0,   '|', 'Z', 'X', 'C', 'V',
                                   'B', 'N', 'M',  '<',  '>',  '?', 0,   '*', 0,   ' '};
    if (code >= sizeof(plain))
        return 0;
    return (uint8_t)(shift ? shifted[code] : plain[code]);
}

static uint16_t key_for(uint8_t code, bool is_extended) {
    if (is_extended)
        return INPUT_KEY_NONE;
    switch (code) {
    case 0x0e:
        return INPUT_KEY_BACKSPACE;
    case 0x0f:
        return INPUT_KEY_TAB;
    case 0x1c:
        return INPUT_KEY_ENTER;
    case 0x01:
        return INPUT_KEY_ESCAPE;
    case 0x2a:
    case 0x36:
        return INPUT_KEY_SHIFT;
    default: {
        uint8_t ascii = ascii_for(code, false);
        return ascii ? ascii : INPUT_KEY_NONE;
    }
    }
}

void input_keyboard_feed(uint8_t scancode) {
    if (scancode == 0xe0) {
        extended = true;
        return;
    }
    bool pressed = !(scancode & 0x80);
    uint8_t code = scancode & 0x7f;
    bool is_extended = extended;
    extended = false;
    if (!is_extended && (code == 0x2a || code == 0x36))
        shift_down = pressed;
    uint16_t key = key_for(code, is_extended);
    if (key == INPUT_KEY_NONE)
        return;
    key_push((keyboard_event_t){.key = key,
                                .ascii = pressed && key < 256 ? ascii_for(code, shift_down) : 0,
                                .modifiers = shift_down ? INPUT_MOD_SHIFT : 0,
                                .pressed = pressed});
}

void input_mouse_feed(uint8_t byte) {
    if (packet_index == 0 && !(byte & 0x08))
        return;
    packet[packet_index++] = byte;
    if (packet_index != 3)
        return;
    packet_index = 0;
    int16_t dx = (int8_t)packet[1];
    int16_t dy = -(int16_t)(int8_t)packet[2];
    uint8_t buttons = packet[0] & 7;
    if ((packet[0] & 0xc0) || (packet[1] == 0 && packet[2] == 0 && buttons == mouse_buttons))
        return;
    mouse_buttons = buttons;
    mouse_push((mouse_event_t){dx, dy, buttons});
}

void input_process(void) {
    for (;;) {
        uint64_t flags;
        __asm__ volatile("pushfq; popq %0; cli" : "=r"(flags)::"memory");
        if (raw_tail == raw_head) {
            if (flags & (1ULL << 9))
                __asm__ volatile("sti" ::: "memory");
            break;
        }
        struct raw_byte value = raw[raw_tail];
        raw_tail = RING_NEXT(raw_tail, RAW_CAPACITY);
        if (flags & (1ULL << 9))
            __asm__ volatile("sti" ::: "memory");
        if (value.source == 1)
            input_keyboard_feed(value.byte);
        else
            input_mouse_feed(value.byte);
    }
    if (raw_overflow) {
        raw_overflow = false;
        extended = false;
        shift_down = false;
        packet_index = 0;
        mouse_buttons = 0;
        key_overflow = true;
        mouse_overflow = true;
    }
}

bool keyboard_event_pop(keyboard_event_t *event) {
    if (!event)
        return false;
    if (key_tail != key_head) {
        *event = key_events[key_tail];
        key_tail = RING_NEXT(key_tail, EVENT_CAPACITY);
        return true;
    }
    if (key_overflow) {
        key_overflow = false;
        shift_down = false;
        *event = (keyboard_event_t){.key = INPUT_KEY_RESET};
        return true;
    }
    return false;
}

bool mouse_event_pop(mouse_event_t *event) {
    if (!event)
        return false;
    if (mouse_tail != mouse_head) {
        *event = mouse_events[mouse_tail];
        mouse_tail = RING_NEXT(mouse_tail, EVENT_CAPACITY);
        return true;
    }
    if (mouse_overflow) {
        mouse_overflow = false;
        mouse_buttons = 0;
        *event = (mouse_event_t){0, 0, 0};
        return true;
    }
    return false;
}

/* Called only by the bounded IRQ top half. */
bool input_raw_push(uint8_t source, uint8_t byte) { return raw_push(source, byte); }
