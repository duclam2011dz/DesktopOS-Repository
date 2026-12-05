#ifndef DESKTOPOS_SYMBOLS_H
#define DESKTOPOS_SYMBOLS_H
#include <kernel/types.h>
void symbols_init(void);
const char *symbol_lookup(uint64_t address);
void stack_trace(void);
#endif
