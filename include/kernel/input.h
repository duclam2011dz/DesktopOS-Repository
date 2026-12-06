#ifndef DESKTOPOS_INPUT_H
#define DESKTOPOS_INPUT_H
#include <kernel/types.h>

typedef enum {
    INPUT_KEY_NONE = 0,
    INPUT_KEY_A = 1,
    INPUT_KEY_B,
    INPUT_KEY_C,
    INPUT_KEY_D,
    INPUT_KEY_E,
    INPUT_KEY_F,
    INPUT_KEY_G,
    INPUT_KEY_H,
    INPUT_KEY_I,
    INPUT_KEY_J,
    INPUT_KEY_K,
    INPUT_KEY_L,
    INPUT_KEY_M,
    INPUT_KEY_N,
    INPUT_KEY_O,
    INPUT_KEY_P,
    INPUT_KEY_Q,
    INPUT_KEY_R,
    INPUT_KEY_S,
    INPUT_KEY_T,
    INPUT_KEY_U,
    INPUT_KEY_V,
    INPUT_KEY_W,
    INPUT_KEY_X,
    INPUT_KEY_Y,
    INPUT_KEY_Z,
    INPUT_KEY_1,
    INPUT_KEY_2,
    INPUT_KEY_3,
    INPUT_KEY_4,
    INPUT_KEY_5,
    INPUT_KEY_6,
    INPUT_KEY_7,
    INPUT_KEY_8,
    INPUT_KEY_9,
    INPUT_KEY_0,
    INPUT_KEY_MINUS,
    INPUT_KEY_EQUAL,
    INPUT_KEY_LBRACKET,
    INPUT_KEY_RBRACKET,
    INPUT_KEY_BACKSLASH,
    INPUT_KEY_SEMICOLON,
    INPUT_KEY_APOSTROPHE,
    INPUT_KEY_GRAVE,
    INPUT_KEY_COMMA,
    INPUT_KEY_PERIOD,
    INPUT_KEY_SLASH,
    INPUT_KEY_SPACE,
    INPUT_KEY_BACKSPACE = 128,
    INPUT_KEY_ENTER,
    INPUT_KEY_TAB,
    INPUT_KEY_SHIFT,
    INPUT_KEY_RESET,
    INPUT_KEY_ESCAPE,
    INPUT_KEY_CAPS_LOCK,
    INPUT_KEY_LEFT_SHIFT,
    INPUT_KEY_RIGHT_SHIFT,
    INPUT_KEY_LEFT_CTRL,
    INPUT_KEY_RIGHT_CTRL,
    INPUT_KEY_LEFT_ALT,
    INPUT_KEY_RIGHT_ALT,
    INPUT_KEY_UP,
    INPUT_KEY_DOWN,
    INPUT_KEY_LEFT,
    INPUT_KEY_RIGHT,
    INPUT_KEY_HOME,
    INPUT_KEY_END,
    INPUT_KEY_DELETE,
    INPUT_KEY_PAUSE
} input_key_t;

typedef struct {
    input_key_t key;
    uint8_t ascii;
    uint8_t modifiers;
    bool pressed;
} keyboard_event_t;

typedef struct {
    int16_t dx, dy;
    uint8_t buttons;
} mouse_event_t;

enum { INPUT_MOD_SHIFT = 1, INPUT_MOD_CTRL = 2, INPUT_MOD_ALT = 4, INPUT_MOD_CAPS = 8 };

void input_init(void);
void input_sync_keyboard_leds(void);
void input_irq(uint8_t irq);
bool input_raw_push(uint8_t source, uint8_t byte);
void input_process(void);
void input_log_irq_progress(void);
bool keyboard_event_pop(keyboard_event_t *event);
bool mouse_event_pop(mouse_event_t *event);
void input_core_reset(void);
void input_keyboard_feed(uint8_t scancode);
bool input_caps_led_update(uint8_t *leds);
bool input_ps2_response_is_ack(uint8_t response);
bool input_ps2_response_is_resend(uint8_t response);
void input_mouse_feed(uint8_t byte);

#endif
