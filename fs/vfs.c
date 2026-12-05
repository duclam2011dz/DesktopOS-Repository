#include "vfs.h"
#include "vfs_internal.h"
#include <kernel/log.h>
#include <kernel/memory.h>
#include <kernel/string.h>

#define PATH_MAX_BYTES 256
#define NAME_MAX_BYTES 255

static const char fallback_text[] =
    "DesktopOS v0.2\nThe initramfs is unavailable; this fallback root is read-only.\n";
static vfs_node_t root;

static bool normalize_path(const char *path, size_t length, bool archive_name,
                           char out[PATH_MAX_BYTES], bool *trailing_slash) {
    if (!path || !length)
        return false;
    if (archive_name && path[0] == '/')
        return false;
    *trailing_slash = path[length - 1] == '/';
    size_t read = 0, written = 0;
    while (read < length) {
        while (read < length && path[read] == '/')
            read++;
        size_t begin = read;
        while (read < length && path[read] != '/') {
            if (!path[read])
                return false;
            read++;
        }
        size_t count = read - begin;
        if (!count || (count == 1 && path[begin] == '.'))
            continue;
        if (count == 2 && path[begin] == '.' && path[begin + 1] == '.') {
            if (!written)
                return false;
            while (written && out[written - 1] != '/')
                written--;
            if (written)
                written--;
            continue;
        }
        if (count > NAME_MAX_BYTES || written + count + (written != 0) >= PATH_MAX_BYTES)
            return false;
        if (written)
            out[written++] = '/';
        memcpy(out + written, path + begin, count);
        written += count;
    }
    out[written] = 0;
    return true;
}

static vfs_node_t *find_child(vfs_node_t *directory, const char *name, size_t length) {
    for (vfs_node_t *child = directory->children; child; child = child->next)
        if (strlen(child->name) == length && !memcmp(child->name, name, length))
            return child;
    return 0;
}

static vfs_node_t *new_node(const char *name, size_t length, vfs_type_t type, const void *data,
                            size_t size, vfs_node_t *parent) {
    vfs_node_t *node = kmalloc(sizeof(*node));
    char *copy = kmalloc(length + 1);
    if (!node || !copy) {
        kfree(node);
        kfree(copy);
        return 0;
    }
    memcpy(copy, name, length);
    copy[length] = 0;
    *node = (vfs_node_t){.name = copy, .type = type, .size = size, .data = data, .parent = parent};
    if (parent) {
        node->next = parent->children;
        parent->children = node;
    }
    return node;
}

bool vfs_insert(const char *path, vfs_type_t type, const void *data, size_t size) {
    char normalized[PATH_MAX_BYTES];
    bool trailing;
    size_t input_length = strlen(path);
    if (!normalize_path(path, input_length, true, normalized, &trailing))
        return false;
    if (!normalized[0])
        return type == VFS_DIRECTORY;
    vfs_node_t *directory = &root;
    char *component = normalized;
    for (;;) {
        char *slash = component;
        while (*slash && *slash != '/')
            slash++;
        bool leaf = !*slash;
        size_t component_size = slash - component;
        vfs_node_t *child = find_child(directory, component, component_size);
        if (!child) {
            if (!leaf || type == VFS_DIRECTORY) {
                child = new_node(component, component_size, leaf ? type : VFS_DIRECTORY,
                                 leaf ? data : 0, leaf ? size : 0, directory);
                if (!child)
                    return false;
            } else {
                child = new_node(component, component_size, type, data, size, directory);
                if (!child)
                    return false;
            }
        } else if (leaf) {
            if (type == VFS_DIRECTORY && child->type == VFS_DIRECTORY)
                return true;
            return false;
        }
        if (leaf)
            return !trailing || child->type == VFS_DIRECTORY;
        if (child->type != VFS_DIRECTORY)
            return false;
        directory = child;
        component = slash + 1;
    }
}

static void free_children(vfs_node_t *parent) {
    vfs_node_t *node = parent->children;
    parent->children = 0;
    while (node) {
        vfs_node_t *next = node->next;
        free_children(node);
        kfree((void *)node->name);
        kfree(node);
        node = next;
    }
}

void vfs_clear_mount(void) { free_children(&root); }

void vfs_init(const void *archive, size_t size) {
    vfs_clear_mount();
    root = (vfs_node_t){.name = "", .type = VFS_DIRECTORY};
    if (!archive || !size || !vfs_archive_validate(archive, size) ||
        !vfs_archive_mount(archive, size)) {
        vfs_clear_mount();
        (void)new_node("README.TXT", sizeof("README.TXT") - 1, VFS_FILE, fallback_text,
                       sizeof(fallback_text) - 1, &root);
        log_write(LOG_ERROR, "Initramfs unavailable or invalid; mounted fallback RAM filesystem");
        return;
    }
    log_write(LOG_INFO, "Mounted read-only cpio newc initramfs");
}

const vfs_node_t *vfs_root(void) { return &root; }

const vfs_node_t *vfs_lookup(const char *path) {
    if (!path)
        return 0;
    size_t length = strlen(path);
    if (!length)
        return 0;
    char normalized[PATH_MAX_BYTES];
    bool trailing;
    if (!normalize_path(path, length, false, normalized, &trailing))
        return 0;
    if (!normalized[0])
        return &root;
    vfs_node_t *node = &root;
    char *component = normalized;
    while (*component) {
        char *slash = component;
        while (*slash && *slash != '/')
            slash++;
        node = find_child(node, component, slash - component);
        if (!node)
            return 0;
        if (*slash && node->type != VFS_DIRECTORY)
            return 0;
        component = *slash ? slash + 1 : slash;
    }
    if (trailing && node->type != VFS_DIRECTORY)
        return 0;
    return node;
}

kstatus_t vfs_read(const vfs_node_t *node, uint64_t offset, void *buffer, size_t size,
                   size_t *read_size) {
    if (read_size)
        *read_size = 0;
    if (!node || (!buffer && size) || node->type != VFS_FILE)
        return K_EINVAL;
    if (offset >= node->size || !size)
        return K_OK;
    uint64_t available = node->size - offset;
    if (available < size)
        size = (size_t)available;
    memcpy(buffer, (const uint8_t *)node->data + (size_t)offset, size);
    if (read_size)
        *read_size = size;
    return K_OK;
}

kstatus_t vfs_write(vfs_node_t *node, uint64_t offset, const void *data, size_t size) {
    (void)node;
    (void)offset;
    (void)data;
    (void)size;
    return K_EROFS;
}
