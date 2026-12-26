#include "../fs/vfs.h"
#include <kernel/apps.h>
#include <kernel/log.h>
#include <kernel/process.h>
#include <kernel/scheduler.h>
#include <kernel/string.h>

bool app_launch_entry(const app_manifest_entry_t *entry, uint64_t *pid) {
    if (pid)
        *pid = 0;
    if (!entry || !entry->id[0] || !entry->executable[0])
        return false;
    const app_registry_t *registry = app_registry_get();
    uint8_t app_slot = UINT8_MAX;
    if (registry) {
        for (size_t i = 0; i < registry->count && i < APP_MANIFEST_MAX_APPS; i++) {
            if (&registry->entries[i] == entry || !strcmp(registry->entries[i].id, entry->id)) {
                app_slot = (uint8_t)i;
                break;
            }
        }
    }
    if (app_slot != UINT8_MAX && process_app_running(app_slot))
        return false;
    const vfs_node_t *image = vfs_lookup(entry->executable);
    process_t *process = 0;
    if (!image || !process_load_elf(image, &process))
        return false;
    process->capabilities = entry->capabilities;
    process->app_slot = app_slot;
    if (!thread_create_user(process)) {
        (void)process_destroy(process);
        return false;
    }
    if (pid)
        *pid = process->pid;
    klogf(LOG_INFO, "App launched from manifest: %s pid=%u", entry->id, (unsigned)process->pid);
    return true;
}
