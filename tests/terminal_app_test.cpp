#include "../apps/terminal.h"
#include <cassert>
#include <cstring>

namespace {
struct Fixture {
    char outputs[8][128]{};
    size_t output_count = 0;
    char logs[8][128]{};
    size_t log_count = 0;
    uint64_t total_pages = 512;
    uint64_t free_pages = 128;
    uint64_t heap_used = 4096;
    uint64_t ticks = 731;
};

void copy_text(char *destination, const char *source) {
    const size_t length = std::strlen(source);
    assert(length < 128);
    std::memcpy(destination, source, length + 1);
}

void write_line(void *context, const char *line) {
    auto *fixture = static_cast<Fixture *>(context);
    if (fixture->output_count < 8)
        copy_text(fixture->outputs[fixture->output_count++], line);
}

void list_root(void *context, desktopos::apps::TerminalEmitLine emit, void *emit_context) {
    emit(emit_context, "initramfs.cpio");
    emit(emit_context, "usr");
    (void)context;
}

bool read_file(void *, const char *path, char *buffer, size_t capacity, size_t *read_size) {
    constexpr char contents[] = "hello from vfs";
    if (std::strcmp(path, "/hello.txt") != 0 || capacity < sizeof(contents) - 1)
        return false;
    std::memcpy(buffer, contents, sizeof(contents) - 1);
    *read_size = sizeof(contents) - 1;
    return true;
}

void memory_stats(void *context, uint64_t *total, uint64_t *free, uint64_t *heap) {
    auto *fixture = static_cast<Fixture *>(context);
    *total = fixture->total_pages;
    *free = fixture->free_pages;
    *heap = fixture->heap_used;
}

uint64_t uptime(void *context) { return static_cast<Fixture *>(context)->ticks; }

void log_command(void *context, const char *command, size_t) {
    auto *fixture = static_cast<Fixture *>(context);
    if (fixture->log_count < 8)
        copy_text(fixture->logs[fixture->log_count++], command);
    else
        fixture->log_count++;
}

void run(Fixture &fixture, const char *command, size_t length) {
    const desktopos::apps::TerminalServices services = {
        &fixture, write_line, list_root, read_file, memory_stats, uptime, log_command, "v0.4.0"};
    desktopos::apps::terminal_execute(command, length, &services);
}
} // namespace

int main() {
    Fixture fixture;
    run(fixture, "help", 4);
    assert(fixture.output_count == 1);
    assert(std::strcmp(fixture.outputs[0], "help ls cat about mem uptime") == 0);
    assert(fixture.log_count == 1 && std::strcmp(fixture.logs[0], "help") == 0);

    run(fixture, "about", 5);
    assert(std::strcmp(fixture.outputs[1], "DesktopOS v0.4.0 x86_64") == 0);
    run(fixture, "mem", 3);
    assert(std::strcmp(fixture.outputs[2], "RAM 128/512 pages free, heap 4096 bytes") == 0);
    run(fixture, "uptime", 6);
    assert(std::strcmp(fixture.outputs[3], "ticks: 731") == 0);

    run(fixture, "ls", 2);
    assert(std::strcmp(fixture.outputs[4], "initramfs.cpio") == 0);
    assert(std::strcmp(fixture.outputs[5], "usr") == 0);
    run(fixture, "cat /hello.txt", 14);
    assert(std::strcmp(fixture.outputs[6], "hello from vfs") == 0);
    run(fixture, "cat /missing", 12);
    assert(std::strcmp(fixture.outputs[7], "file not found") == 0);

    fixture.output_count = 0;
    run(fixture, "x", 1);
    assert(fixture.output_count == 1);
    assert(std::strcmp(fixture.outputs[0], "unknown command (type help)") == 0);
    fixture.output_count = 0;
    run(fixture, "", 0);
    assert(fixture.output_count == 0);
    run(fixture, "too long", 96);
    assert(fixture.output_count == 0);
    assert(fixture.log_count == 9);
    return 0;
}
