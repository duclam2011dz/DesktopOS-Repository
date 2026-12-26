#ifndef DESKTOPOS_APPS_TERMINAL_H
#define DESKTOPOS_APPS_TERMINAL_H

#include <kernel/types.h>

namespace desktopos::apps {
using TerminalEmitLine = void (*)(void *context, const char *line);

struct TerminalServices {
    void *context;
    void (*write_line)(void *context, const char *line);
    void (*list_root)(void *context, TerminalEmitLine emit, void *emit_context);
    bool (*read_file)(void *context, const char *path, char *buffer, size_t capacity,
                      size_t *read_size);
    void (*memory_stats)(void *context, uint64_t *total_pages, uint64_t *free_pages,
                         uint64_t *heap_used);
    uint64_t (*uptime_ticks)(void *context);
    void (*log_command)(void *context, const char *command, size_t length);
    const char *version;
};

void terminal_execute(const char *command, size_t length, const TerminalServices *services);
} // namespace desktopos::apps

#endif
