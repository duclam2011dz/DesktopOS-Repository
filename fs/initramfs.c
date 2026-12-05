#include "vfs_internal.h"
#include <kernel/string.h>
#include <kernel/types.h>

#define CPIO_HEADER_SIZE 110
#define CPIO_ENTRY_LIMIT 8192

struct cpio_entry {
    const char *name;
    size_t name_size;
    const uint8_t *data;
    size_t file_size;
    vfs_type_t type;
    bool trailer;
};

static bool read_hex8(const uint8_t *field, uint32_t *value) {
    uint32_t result = 0;
    for (unsigned i = 0; i < 8; i++) {
        uint8_t c = field[i];
        unsigned digit;
        if (c >= '0' && c <= '9')
            digit = c - '0';
        else if (c >= 'a' && c <= 'f')
            digit = c - 'a' + 10;
        else if (c >= 'A' && c <= 'F')
            digit = c - 'A' + 10;
        else
            return false;
        result = (result << 4) | digit;
    }
    *value = result;
    return true;
}

static bool align4(size_t value, size_t *aligned) {
    if (value > SIZE_MAX - 3)
        return false;
    *aligned = (value + 3) & ~(size_t)3;
    return true;
}

static bool has_embedded_nul(const char *text, size_t length) {
    for (size_t i = 0; i < length; i++)
        if (!text[i])
            return true;
    return false;
}

static bool archive_name_valid(const char *name, size_t length) {
    if (!length || name[0] == '/')
        return false;
    size_t component = 0;
    for (size_t i = 0; i <= length; i++) {
        if (i == length || name[i] == '/') {
            if (component > 255)
                return false;
            if (component == 2 && name[i - 2] == '.' && name[i - 1] == '.')
                return false;
            component = 0;
        } else {
            if (!name[i])
                return false;
            component++;
        }
    }
    return true;
}

static bool next_entry(const uint8_t *bytes, size_t size, size_t *offset,
                       struct cpio_entry *entry) {
    if (*offset > size || size - *offset < CPIO_HEADER_SIZE)
        return false;
    const uint8_t *header = bytes + *offset;
    if (memcmp(header, "070701", 6))
        return false;
    uint32_t mode, file_size, name_size;
    if (!read_hex8(header + 14, &mode) || !read_hex8(header + 54, &file_size) ||
        !read_hex8(header + 94, &name_size) || name_size < 1 || name_size > 256)
        return false;
    size_t names_begin = *offset + CPIO_HEADER_SIZE;
    if (names_begin > size || name_size > size - names_begin)
        return false;
    const char *name = (const char *)(bytes + names_begin);
    if (name[name_size - 1] != 0 || has_embedded_nul(name, name_size - 1))
        return false;
    size_t data_begin;
    if (!align4(names_begin + name_size, &data_begin) || data_begin > size ||
        file_size > size - data_begin)
        return false;
    size_t next;
    if (!align4(data_begin + file_size, &next) || next > size)
        return false;
    entry->name = name;
    entry->name_size = name_size - 1;
    entry->data = bytes + data_begin;
    entry->file_size = file_size;
    entry->trailer = entry->name_size == 10 && !memcmp(name, "TRAILER!!!", 10);
    if (entry->trailer) {
        entry->type = VFS_FILE;
    } else {
        if (!archive_name_valid(name, entry->name_size))
            return false;
        uint32_t kind = mode & 0170000;
        if (kind == 0040000)
            entry->type = VFS_DIRECTORY;
        else if (kind == 0100000)
            entry->type = VFS_FILE;
        else
            return false;
        if (entry->type == VFS_DIRECTORY && file_size)
            return false;
    }
    *offset = next;
    return true;
}

bool vfs_archive_validate(const void *archive, size_t size) {
    if (!archive || size < CPIO_HEADER_SIZE)
        return false;
    const uint8_t *bytes = archive;
    size_t offset = 0;
    for (size_t count = 0; count < CPIO_ENTRY_LIMIT; count++) {
        struct cpio_entry entry;
        if (!next_entry(bytes, size, &offset, &entry))
            return false;
        if (entry.trailer)
            return true;
    }
    return false;
}

bool vfs_archive_mount(const void *archive, size_t size) {
    if (!vfs_archive_validate(archive, size))
        return false;
    const uint8_t *bytes = archive;
    size_t offset = 0;
    for (size_t count = 0; count < CPIO_ENTRY_LIMIT; count++) {
        struct cpio_entry entry;
        if (!next_entry(bytes, size, &offset, &entry))
            return false;
        if (entry.trailer)
            return true;
        if (!vfs_insert(entry.name, entry.type, entry.data, entry.file_size))
            return false;
    }
    return false;
}
