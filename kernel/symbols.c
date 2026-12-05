#include <kernel/log.h>
#include <kernel/symbols.h>
#include <limine.h>

typedef struct {
    unsigned char ident[16];
    uint16_t type, machine;
    uint32_t version;
    uint64_t entry, phoff, shoff;
    uint32_t flags;
    uint16_t ehsize, phentsize, phnum, shentsize, shnum, shstrndx;
} elf_header_t;
typedef struct {
    uint32_t name, type;
    uint64_t flags, addr, offset, size;
    uint32_t link, info;
    uint64_t addralign, entsize;
} elf_section_t;
typedef struct {
    uint32_t name;
    uint8_t info, other;
    uint16_t shndx;
    uint64_t value, size;
} elf_symbol_t;
extern volatile struct limine_executable_file_request executable_file_request;
static const uint8_t *elf;
static uint64_t elf_size;

static bool range_ok(uint64_t off, uint64_t size) {
    return off <= elf_size && size <= elf_size - off;
}
void symbols_init(void) {
    if (!executable_file_request.response || !executable_file_request.response->executable_file)
        return;
    struct limine_file *f = executable_file_request.response->executable_file;
    if (!f->address || f->size < sizeof(elf_header_t))
        return;
    elf = f->address;
    elf_size = f->size;
    const elf_header_t *h = (const elf_header_t *)elf;
    if (h->ident[0] != 0x7f || h->ident[1] != 'E' || h->ident[2] != 'L' || h->ident[3] != 'F' ||
        h->shentsize != sizeof(elf_section_t) ||
        !range_ok(h->shoff, (uint64_t)h->shnum * h->shentsize)) {
        elf = 0;
        return;
    }
    log_write(LOG_INFO, "ELF symbol table source available");
}
const char *symbol_lookup(uint64_t address) {
    if (!elf)
        return "?";
    const elf_header_t *h = (const elf_header_t *)elf;
    const elf_section_t *sections = (const elf_section_t *)(elf + h->shoff);
    const char *best = "?";
    uint64_t best_value = 0;
    for (uint16_t i = 0; i < h->shnum; i++) {
        const elf_section_t *s = &sections[i];
        if (s->type != 2 || s->link >= h->shnum || !s->entsize || !range_ok(s->offset, s->size) ||
            !range_ok(sections[s->link].offset, sections[s->link].size))
            continue;
        const elf_symbol_t *symbols = (const elf_symbol_t *)(elf + s->offset);
        const char *strings = (const char *)(elf + sections[s->link].offset);
        uint64_t n = s->size / s->entsize;
        for (uint64_t j = 0; j < n; j++) {
            const elf_symbol_t *sym = &symbols[j];
            if ((sym->info & 0xf) != 2 || sym->shndx == 0 || sym->name >= sections[s->link].size ||
                sym->value > address || sym->value < best_value)
                continue;
            best_value = sym->value;
            best = strings + sym->name;
        }
    }
    return best;
}
void stack_trace(void) {
    uintptr_t *frame = __builtin_frame_address(0);
    for (unsigned depth = 0; depth < 8 && frame; depth++) {
        uintptr_t next = frame[0], ret = frame[1];
        if (!ret)
            break;
        klogf(LOG_FATAL, "  #%u %p %s", depth, (void *)ret, symbol_lookup(ret));
        if (next <= (uintptr_t)frame || next - (uintptr_t)frame > 1024 * 1024)
            break;
        frame = (uintptr_t *)next;
    }
}
