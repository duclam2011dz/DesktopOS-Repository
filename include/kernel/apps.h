#ifndef DESKTOPOS_APPS_H
#define DESKTOPOS_APPS_H
#include <kernel/types.h>

enum {
    APP_CAP_GUI = 1u << 0,
    APP_CAP_EVENTS = 1u << 1,
    APP_CAP_VFS_READ = 1u << 2,
    APP_CAP_APPS_LIST = 1u << 3,
    APP_CAP_SYSTEM_INFO = 1u << 4,
    APP_CAP_CLOCK_READ = 1u << 5,
    APP_CAP_PROCESS_EXIT = 1u << 6,
    APP_CAP_SETTINGS_THEME = 1u << 7,
    APP_CAP_SETTINGS_TIMEZONE = 1u << 8,
    APP_CAP_LOG_WRITE = 1u << 9
};

enum { APP_MANIFEST_MAX_APPS = 16, APP_MANIFEST_MAX_START_ITEMS = 4 };
typedef struct {
    char id[32];
    char name[48];
    char executable[128];
    char icon[160];
    char category[24];
    uint32_t capabilities;
    bool autostart;
} app_manifest_entry_t;
typedef struct {
    char id[24];
    char label[32];
    char app_id[32];
} app_start_item_t;
typedef struct {
    app_manifest_entry_t entries[APP_MANIFEST_MAX_APPS];
    size_t count;
    app_start_item_t start_items[APP_MANIFEST_MAX_START_ITEMS];
    size_t start_item_count;
} app_registry_t;

bool app_manifest_load(const char *json, size_t size, app_registry_t *registry);
bool app_registry_init(void);
const app_registry_t *app_registry_get(void);
const app_manifest_entry_t *app_registry_find(const app_registry_t *registry, const char *id);
const app_manifest_entry_t *app_registry_start_target(const app_registry_t *registry, size_t index);
bool app_launch_entry(const app_manifest_entry_t *entry, uint64_t *pid);
#endif
