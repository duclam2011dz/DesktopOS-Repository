#ifndef DESKTOPOS_VFS_H
#define DESKTOPOS_VFS_H
#include <kernel/types.h>
typedef enum { VFS_FILE, VFS_DIRECTORY } vfs_type_t;
typedef struct vfs_node {
    const char *name;
    vfs_type_t type;
    uint64_t size;
    const void *data;
    struct vfs_node *parent, *children, *next;
} vfs_node_t;
void vfs_init(const void *initramfs, size_t initramfs_size);
const vfs_node_t *vfs_root(void);
const vfs_node_t *vfs_lookup(const char *path);
kstatus_t vfs_read(const vfs_node_t *node, uint64_t offset, void *buffer, size_t size,
                   size_t *read_size);
kstatus_t vfs_write(vfs_node_t *node, uint64_t offset, const void *data, size_t size);
#endif
