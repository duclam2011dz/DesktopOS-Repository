#include "vfs.h"
#include <kernel/log.h>
#include <kernel/string.h>
static const char about[] = "DesktopOS v0.1\nAn experimental x86_64 operating system.\n";
static vfs_node_t root, readme;
void vfs_init(void) {
    root = (vfs_node_t){.name = "", .type = VFS_DIRECTORY};
    readme = (vfs_node_t){.name = "README.TXT",
                          .type = VFS_FILE,
                          .size = sizeof(about) - 1,
                          .data = about,
                          .parent = &root};
    root.children = &readme;
    log_write(LOG_INFO, "VFS initialized with read-only ramfs");
}
const vfs_node_t *vfs_root(void) { return &root; }
const vfs_node_t *vfs_lookup(const char *p) {
    if (!p)
        return 0;
    while (*p == '/')
        p++;
    if (!*p)
        return &root;
    const char *name = p;
    while (*p && *p != '/')
        p++;
    size_t n = p - name;
    for (vfs_node_t *c = root.children; c; c = c->next)
        if (strlen(c->name) == n && !memcmp(c->name, name, n))
            return c;
    return 0;
}
kstatus_t vfs_read(const vfs_node_t *n, uint64_t off, void *b, size_t sz, size_t *out) {
    if (out)
        *out = 0;
    if (!n || !b || n->type != VFS_FILE)
        return K_EINVAL;
    if (off >= n->size)
        return K_OK;
    if (sz > n->size - off)
        sz = n->size - off;
    // The read size is clamped against the immutable node's length above.
    // NOLINTNEXTLINE(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
    memcpy(b, (const uint8_t *)n->data + off, sz);
    if (out)
        *out = sz;
    return K_OK;
}
kstatus_t vfs_write(vfs_node_t *n, uint64_t off, const void *d, size_t s) {
    (void)n;
    (void)off;
    (void)d;
    (void)s;
    return K_EROFS;
}
