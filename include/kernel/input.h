#ifndef DESKTOPOS_INPUT_H
#define DESKTOPOS_INPUT_H
#include <kernel/types.h>

typedef enum {
    INPUT_KEY_NONE = 0,
    INPUT_KEY_BACKSPACE = 256,
    INPUT_KEY_ENTER,
    INPUT_KEY_TAB,
    INPUT_KEY_SHIFT,
    INPUT_KEY_RESET,
    INPUT_KEY_ESCAPE
} input_key_t;

typedef struct {
    uint16_t key;
    uint8_t ascii;
    uint8_t modifiers;
    bool pressed;
} keyboard_event_t;

typedef struct {
    int16_t dx, dy;
    uint8_t buttons;
} mouse_event_t;

enum { INPUT_MOD_SHIFT = 1 };

void input_init(void);
void input_irq(uint8_t irq);
bool input_raw_push(uint8_t source, uint8_t byte);
void input_process(void);
void input_log_irq_progress(void);
bool keyboard_event_pop(keyboard_event_t *event);
bool mouse_event_pop(mouse_event_t *event);
void input_core_reset(void);
void input_keyboard_feed(uint8_t scancode);
void input_mouse_feed(uint8_t byte);

#endif
