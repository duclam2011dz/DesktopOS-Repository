#ifndef DESKTOPOS_VFS_INTERNAL_H
#define DESKTOPOS_VFS_INTERNAL_H
#include "vfs.h"
bool vfs_archive_validate(const void *archive, size_t size);
bool vfs_archive_mount(const void *archive, size_t size);
void vfs_clear_mount(void);
bool vfs_insert(const char *path, vfs_type_t type, const void *data, size_t size);
#endif
