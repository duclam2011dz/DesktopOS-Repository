#include "terminal.h"
extern "C" {
#include <kernel/log.h>
#include <kernel/string.h>
}

namespace desktopos::apps {
namespace {
constexpr size_t max_command_length = 95;

bool equals(const char *command, size_t length, const char *expected) {
    const size_t expected_length = strlen(expected);
    return length == expected_length && memcmp(command, expected, length) == 0;
}

void emit(const TerminalServices *services, const char *text) {
    services->write_line(services->context, text);
}
} // namespace

void terminal_execute(const char *command, size_t length, const TerminalServices *services) {
    if (!command || !services || !services->write_line || length > max_command_length)
        return;
    if (services->log_command) {
        char logged[max_command_length + 1];
        memcpy(logged, command, length);
        logged[length] = 0;
        services->log_command(services->context, logged, length);
    }

    if (equals(command, length, "help")) {
        emit(services, "help ls cat about mem uptime");
    } else if (equals(command, length, "about")) {
        const char *version = services->version ? services->version : "unknown";
        char line[64];
        ksnprintf(line, sizeof(line), "DesktopOS %s x86_64", version);
        emit(services, line);
    } else if (equals(command, length, "mem")) {
        uint64_t total = 0, free_pages = 0, heap_used = 0;
        char line[96];
        if (services->memory_stats)
            services->memory_stats(services->context, &total, &free_pages, &heap_used);
        ksnprintf(line, sizeof(line), "RAM %llu/%llu pages free, heap %llu bytes",
                  (unsigned long long)free_pages, (unsigned long long)total,
                  (unsigned long long)heap_used);
        emit(services, line);
    } else if (equals(command, length, "uptime")) {
        char line[64];
        uint64_t ticks = services->uptime_ticks ? services->uptime_ticks(services->context) : 0;
        ksnprintf(line, sizeof(line), "ticks: %llu", (unsigned long long)ticks);
        emit(services, line);
    } else if (equals(command, length, "ls")) {
        if (services->list_root)
            services->list_root(services->context, services->write_line, services->context);
    } else if (length >= 4 && memcmp(command, "cat ", 4) == 0) {
        char path[max_command_length + 1];
        size_t path_length = length - 4;
        memcpy(path, command + 4, path_length);
        path[path_length] = 0;
        char contents[96];
        size_t read_size = 0;
        if (services->read_file &&
            services->read_file(services->context, path, contents, sizeof(contents) - 1,
                                &read_size) &&
            read_size < sizeof(contents)) {
            contents[read_size] = 0;
            emit(services, contents);
        } else {
            emit(services, "file not found");
        }
    } else if (length) {
        emit(services, "unknown command (type help)");
    }
}
} // namespace desktopos::apps
