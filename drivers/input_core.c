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
static bool break_pending, extended, caps_lock, caps_led_dirty;
static uint8_t modifiers, pause_index;
static bool left_shift_down, right_shift_down, left_ctrl_down, right_ctrl_down, left_alt_down,
    right_alt_down;
static const uint8_t pause_tail[] = {0x14, 0x77, 0xe1, 0xf0, 0x14, 0xf0, 0x77};
static uint8_t packet[3], packet_index, mouse_buttons;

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

static input_key_t set2_key(uint8_t code, bool ext) {
    if (ext) {
        switch (code) {
        case 0x11:
            return INPUT_KEY_RIGHT_ALT;
        case 0x14:
            return INPUT_KEY_RIGHT_CTRL;
        case 0x69:
            return INPUT_KEY_END;
        case 0x6b:
            return INPUT_KEY_LEFT;
        case 0x70:
            return INPUT_KEY_NONE;
        case 0x71:
            return INPUT_KEY_DELETE;
        case 0x74:
            return INPUT_KEY_RIGHT;
        case 0x75:
            return INPUT_KEY_UP;
        case 0x7a:
            return INPUT_KEY_NONE;
        case 0x6c:
            return INPUT_KEY_HOME;
        case 0x72:
            return INPUT_KEY_DOWN;
        default:
            return INPUT_KEY_NONE;
        }
    }
    switch (code) {
    case 0x1c:
        return INPUT_KEY_A;
    case 0x32:
        return INPUT_KEY_B;
    case 0x21:
        return INPUT_KEY_C;
    case 0x23:
        return INPUT_KEY_D;
    case 0x24:
        return INPUT_KEY_E;
    case 0x2b:
        return INPUT_KEY_F;
    case 0x34:
        return INPUT_KEY_G;
    case 0x33:
        return INPUT_KEY_H;
    case 0x43:
        return INPUT_KEY_I;
    case 0x3b:
        return INPUT_KEY_J;
    case 0x42:
        return INPUT_KEY_K;
    case 0x4b:
        return INPUT_KEY_L;
    case 0x3a:
        return INPUT_KEY_M;
    case 0x31:
        return INPUT_KEY_N;
    case 0x44:
        return INPUT_KEY_O;
    case 0x4d:
        return INPUT_KEY_P;
    case 0x15:
        return INPUT_KEY_Q;
    case 0x2d:
        return INPUT_KEY_R;
    case 0x1b:
        return INPUT_KEY_S;
    case 0x2c:
        return INPUT_KEY_T;
    case 0x3c:
        return INPUT_KEY_U;
    case 0x2a:
        return INPUT_KEY_V;
    case 0x1d:
        return INPUT_KEY_W;
    case 0x22:
        return INPUT_KEY_X;
    case 0x35:
        return INPUT_KEY_Y;
    case 0x1a:
        return INPUT_KEY_Z;
    case 0x16:
        return INPUT_KEY_1;
    case 0x1e:
        return INPUT_KEY_2;
    case 0x26:
        return INPUT_KEY_3;
    case 0x25:
        return INPUT_KEY_4;
    case 0x2e:
        return INPUT_KEY_5;
    case 0x36:
        return INPUT_KEY_6;
    case 0x3d:
        return INPUT_KEY_7;
    case 0x3e:
        return INPUT_KEY_8;
    case 0x46:
        return INPUT_KEY_9;
    case 0x45:
        return INPUT_KEY_0;
    case 0x4e:
        return INPUT_KEY_MINUS;
    case 0x55:
        return INPUT_KEY_EQUAL;
    case 0x54:
        return INPUT_KEY_LBRACKET;
    case 0x5b:
        return INPUT_KEY_RBRACKET;
    case 0x5d:
        return INPUT_KEY_BACKSLASH;
    case 0x4c:
        return INPUT_KEY_SEMICOLON;
    case 0x52:
        return INPUT_KEY_APOSTROPHE;
    case 0x0e:
        return INPUT_KEY_GRAVE;
    case 0x41:
        return INPUT_KEY_COMMA;
    case 0x49:
        return INPUT_KEY_PERIOD;
    case 0x4a:
        return INPUT_KEY_SLASH;
    case 0x29:
        return INPUT_KEY_SPACE;
    case 0x66:
        return INPUT_KEY_BACKSPACE;
    case 0x0d:
        return INPUT_KEY_TAB;
    case 0x5a:
        return INPUT_KEY_ENTER;
    case 0x76:
        return INPUT_KEY_ESCAPE;
    case 0x58:
        return INPUT_KEY_CAPS_LOCK;
    case 0x12:
        return INPUT_KEY_LEFT_SHIFT;
    case 0x59:
        return INPUT_KEY_RIGHT_SHIFT;
    case 0x14:
        return INPUT_KEY_LEFT_CTRL;
    case 0x11:
        return INPUT_KEY_LEFT_ALT;
    default:
        return INPUT_KEY_NONE;
    }
}

static uint8_t key_ascii(input_key_t key, bool shifted, bool caps) {
    if (key >= INPUT_KEY_A && key <= INPUT_KEY_Z) {
        uint8_t letter = (uint8_t)('a' + key - INPUT_KEY_A);
        return (uint8_t)((shifted ^ caps) ? letter - 'a' + 'A' : letter);
    }
    const char plain[] = "1234567890-=[]\\;'`,./ ";
    const char shifted_symbols[] = "!@#$%^&*()_+{}|:\"~<>? ";
    if (key >= INPUT_KEY_1 && key <= INPUT_KEY_SPACE) {
        unsigned index = (unsigned)(key - INPUT_KEY_1);
        if (index < sizeof(plain) - 1)
            return (uint8_t)(shifted ? shifted_symbols[index] : plain[index]);
    }
    if (key == INPUT_KEY_ENTER)
        return '\n';
    if (key == INPUT_KEY_BACKSPACE)
        return '\b';
    if (key == INPUT_KEY_TAB)
        return '\t';
    return 0;
}

static uint8_t modifier_flags(void) {
    return (uint8_t)(modifiers | (caps_lock ? INPUT_MOD_CAPS : 0));
}

static uint8_t modifier_bit(input_key_t key) {
    switch (key) {
    case INPUT_KEY_LEFT_SHIFT:
    case INPUT_KEY_RIGHT_SHIFT:
        return INPUT_MOD_SHIFT;
    case INPUT_KEY_LEFT_CTRL:
    case INPUT_KEY_RIGHT_CTRL:
        return INPUT_MOD_CTRL;
    case INPUT_KEY_LEFT_ALT:
    case INPUT_KEY_RIGHT_ALT:
        return INPUT_MOD_ALT;
    default:
        return 0;
    }
}

static void set_modifier(input_key_t key, bool pressed) {
    switch (key) {
    case INPUT_KEY_LEFT_SHIFT:
        left_shift_down = pressed;
        break;
    case INPUT_KEY_RIGHT_SHIFT:
        right_shift_down = pressed;
        break;
    case INPUT_KEY_LEFT_CTRL:
        left_ctrl_down = pressed;
        break;
    case INPUT_KEY_RIGHT_CTRL:
        right_ctrl_down = pressed;
        break;
    case INPUT_KEY_LEFT_ALT:
        left_alt_down = pressed;
        break;
    case INPUT_KEY_RIGHT_ALT:
        right_alt_down = pressed;
        break;
    default:
        return;
    }
    modifiers = (uint8_t)((left_shift_down || right_shift_down ? INPUT_MOD_SHIFT : 0) |
                          (left_ctrl_down || right_ctrl_down ? INPUT_MOD_CTRL : 0) |
                          (left_alt_down || right_alt_down ? INPUT_MOD_ALT : 0));
}

static void clear_modifiers(void) {
    left_shift_down = right_shift_down = false;
    left_ctrl_down = right_ctrl_down = false;
    left_alt_down = right_alt_down = false;
    modifiers = 0;
}

void input_core_reset(void) {
    raw_head = raw_tail = key_head = key_tail = mouse_head = mouse_tail = 0;
    raw_overflow = key_overflow = mouse_overflow = false;
    break_pending = extended = caps_lock = caps_led_dirty = false;
    modifiers = pause_index = 0;
    clear_modifiers();
    packet_index = mouse_buttons = 0;
    memset(raw, 0, sizeof(raw));
    memset(key_events, 0, sizeof(key_events));
    memset(mouse_events, 0, sizeof(mouse_events));
}

void input_keyboard_feed(uint8_t byte) {
    if (pause_index) {
        if (byte == pause_tail[pause_index - 1]) {
            if (++pause_index == sizeof(pause_tail) + 1) {
                pause_index = 0;
                key_push((keyboard_event_t){.key = INPUT_KEY_PAUSE, .pressed = true});
            }
            return;
        }
        pause_index = 0;
    }
    if (byte == 0xe1) {
        pause_index = 1;
        return;
    }
    if (byte == 0xe0) {
        extended = true;
        return;
    }
    if (byte == 0xf0) {
        break_pending = true;
        return;
    }
    if (input_ps2_response_is_ack(byte) || input_ps2_response_is_resend(byte))
        return;

    bool pressed = !break_pending;
    bool ext = extended;
    break_pending = extended = false;
    input_key_t key = set2_key(byte, ext);
    if (key == INPUT_KEY_NONE)
        return;

    uint8_t bit = modifier_bit(key);
    if (bit) {
        set_modifier(key, pressed);
    }
    if (key == INPUT_KEY_CAPS_LOCK && pressed) {
        caps_lock = !caps_lock;
        caps_led_dirty = true;
    }
    uint8_t ascii = pressed ? key_ascii(key, (modifiers & INPUT_MOD_SHIFT) != 0, caps_lock) : 0;
    key_push((keyboard_event_t){
        .key = key, .ascii = ascii, .modifiers = modifier_flags(), .pressed = pressed});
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
        break_pending = extended = false;
        clear_modifiers();
        pause_index = packet_index = mouse_buttons = 0;
        key_overflow = mouse_overflow = true;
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
        clear_modifiers();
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

bool input_raw_push(uint8_t source, uint8_t byte) { return raw_push(source, byte); }
bool input_caps_led_update(uint8_t *leds) {
    if (!leds || !caps_led_dirty)
        return false;
    caps_led_dirty = false;
    *leds = caps_lock ? 4 : 0;
    return true;
}
bool input_ps2_response_is_ack(uint8_t response) { return response == 0xfa; }
bool input_ps2_response_is_resend(uint8_t response) { return response == 0xfe; }
