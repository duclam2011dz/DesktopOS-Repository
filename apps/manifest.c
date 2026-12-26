#include "../fs/vfs.h"
#include <kernel/apps.h>
#include <kernel/log.h>
#include <kernel/string.h>

#define JSON_TOKEN_LIMIT 768
#define MANIFEST_MAX_BYTES 65536
enum json_kind { JSON_OBJECT, JSON_ARRAY, JSON_STRING, JSON_PRIMITIVE };
struct json_token {
    enum json_kind kind;
    size_t begin, end, subtree_end;
    size_t child_count;
};
struct parser {
    const char *text;
    size_t size, cursor, count;
    struct json_token tokens[JSON_TOKEN_LIMIT];
};

static void whitespace(struct parser *p) {
    while (p->cursor < p->size && (p->text[p->cursor] == ' ' || p->text[p->cursor] == '\n' ||
                                   p->text[p->cursor] == '\r' || p->text[p->cursor] == '\t'))
        p->cursor++;
}

static size_t token_new(struct parser *p, enum json_kind kind, size_t begin) {
    if (p->count == JSON_TOKEN_LIMIT)
        return SIZE_MAX;
    size_t index = p->count++;
    p->tokens[index] = (struct json_token){.kind = kind, .begin = begin};
    return index;
}

static bool parse_value(struct parser *p, unsigned depth, size_t *result);

static bool parse_string(struct parser *p, size_t *result) {
    if (p->cursor >= p->size || p->text[p->cursor] != '"')
        return false;
    p->cursor++;
    size_t begin = p->cursor;
    while (p->cursor < p->size) {
        char c = p->text[p->cursor++];
        if (c == '"') {
            size_t index = token_new(p, JSON_STRING, begin);
            if (index == SIZE_MAX)
                return false;
            p->tokens[index].end = p->cursor - 1;
            p->tokens[index].subtree_end = p->count;
            *result = index;
            return true;
        }
        if ((unsigned char)c < 0x20)
            return false;
        if (c == '\\') {
            if (p->cursor == p->size)
                return false;
            char escaped = p->text[p->cursor++];
            if (escaped == 'u') {
                for (unsigned i = 0; i < 4; i++) {
                    if (p->cursor == p->size)
                        return false;
                    char h = p->text[p->cursor++];
                    if (!((h >= '0' && h <= '9') || (h >= 'a' && h <= 'f') ||
                          (h >= 'A' && h <= 'F')))
                        return false;
                }
            } else if (escaped != '"' && escaped != '\\' && escaped != '/' && escaped != 'b' &&
                       escaped != 'f' && escaped != 'n' && escaped != 'r' && escaped != 't') {
                return false;
            }
        }
    }
    return false;
}

static bool parse_container(struct parser *p, unsigned depth, bool object, size_t *result) {
    if (depth >= 16)
        return false;
    char close = object ? '}' : ']';
    size_t index = token_new(p, object ? JSON_OBJECT : JSON_ARRAY, p->cursor);
    if (index == SIZE_MAX)
        return false;
    p->cursor++;
    whitespace(p);
    if (p->cursor < p->size && p->text[p->cursor] == close) {
        p->cursor++;
        p->tokens[index].end = p->cursor;
        p->tokens[index].subtree_end = p->count;
        *result = index;
        return true;
    }
    for (;;) {
        size_t ignored;
        if (object) {
            if (!parse_string(p, &ignored))
                return false;
            whitespace(p);
            if (p->cursor == p->size || p->text[p->cursor++] != ':')
                return false;
            whitespace(p);
            if (!parse_value(p, depth + 1, &ignored))
                return false;
            p->tokens[index].child_count += 2;
        } else {
            if (!parse_value(p, depth + 1, &ignored))
                return false;
            p->tokens[index].child_count++;
        }
        whitespace(p);
        if (p->cursor == p->size)
            return false;
        char delimiter = p->text[p->cursor++];
        if (delimiter == close)
            break;
        if (delimiter != ',')
            return false;
        whitespace(p);
    }
    p->tokens[index].end = p->cursor;
    p->tokens[index].subtree_end = p->count;
    *result = index;
    return true;
}

static bool valid_primitive(const char *text, size_t length) {
    if ((length == 4 && (!memcmp(text, "true", 4) || !memcmp(text, "null", 4))) ||
        (length == 5 && !memcmp(text, "false", 5)))
        return true;
    size_t i = 0;
    if (i < length && text[i] == '-')
        i++;
    if (i == length)
        return false;
    if (text[i] == '0')
        i++;
    else {
        if (text[i] < '1' || text[i] > '9')
            return false;
        do {
            i++;
        } while (i < length && text[i] >= '0' && text[i] <= '9');
    }
    if (i < length && text[i] == '.') {
        size_t first_fraction = ++i;
        while (i < length && text[i] >= '0' && text[i] <= '9')
            i++;
        if (i == first_fraction)
            return false;
    }
    if (i < length && (text[i] == 'e' || text[i] == 'E')) {
        i++;
        if (i < length && (text[i] == '+' || text[i] == '-'))
            i++;
        size_t first_exponent = i;
        while (i < length && text[i] >= '0' && text[i] <= '9')
            i++;
        if (i == first_exponent)
            return false;
    }
    return i == length;
}

static bool parse_value(struct parser *p, unsigned depth, size_t *result) {
    whitespace(p);
    if (p->cursor == p->size)
        return false;
    char c = p->text[p->cursor];
    if (c == '{')
        return parse_container(p, depth, true, result);
    if (c == '[')
        return parse_container(p, depth, false, result);
    if (c == '"')
        return parse_string(p, result);
    size_t begin = p->cursor;
    while (p->cursor < p->size && p->text[p->cursor] != ',' && p->text[p->cursor] != ']' &&
           p->text[p->cursor] != '}' && p->text[p->cursor] != ' ' && p->text[p->cursor] != '\n' &&
           p->text[p->cursor] != '\r' && p->text[p->cursor] != '\t')
        p->cursor++;
    if (p->cursor == begin)
        return false;
    size_t index = token_new(p, JSON_PRIMITIVE, begin);
    if (index == SIZE_MAX)
        return false;
    p->tokens[index].end = p->cursor;
    p->tokens[index].subtree_end = p->count;
    if (!valid_primitive(p->text + begin, p->cursor - begin))
        return false;
    *result = index;
    return true;
}

static bool string_equal(const struct parser *p, size_t token, const char *value) {
    const struct json_token *t = &p->tokens[token];
    size_t length = strlen(value);
    return t->kind == JSON_STRING && t->end - t->begin == length &&
           !memcmp(p->text + t->begin, value, length);
}

static size_t object_get(const struct parser *p, size_t object, const char *key) {
    const struct json_token *container = &p->tokens[object];
    if (container->kind != JSON_OBJECT)
        return SIZE_MAX;
    size_t i = object + 1;
    size_t found = SIZE_MAX;
    while (i < container->subtree_end) {
        size_t value = i + 1;
        if (string_equal(p, i, key)) {
            if (found != SIZE_MAX)
                return SIZE_MAX;
            found = value;
        }
        i = p->tokens[value].subtree_end;
    }
    return found;
}

static bool copy_string(const struct parser *p, size_t token, char *out, size_t capacity) {
    if (token == SIZE_MAX || p->tokens[token].kind != JSON_STRING)
        return false;
    const struct json_token *t = &p->tokens[token];
    size_t source_length = t->end - t->begin, written = 0;
    if (source_length >= capacity)
        return false;
    for (size_t i = t->begin; i < t->end; i++) {
        char c = p->text[i];
        if (c == '\\') {
            if (++i >= t->end)
                return false;
            c = p->text[i];
            if (c == 'u') {
                /* Manifest identity and paths are ASCII; reject escaped Unicode. */
                return false;
            }
            if (c == 'n')
                c = '\n';
            else if (c == 'r')
                c = '\r';
            else if (c == 't')
                c = '\t';
        }
        out[written++] = c;
    }
    out[written] = 0;
    return true;
}

static bool safe_absolute_path(const char *path) {
    size_t length = strlen(path);
    if (length < 2 || path[0] != '/' || path[length - 1] == '/')
        return false;
    for (size_t i = 0; path[i]; i++)
        if (path[i] == '.' && path[i + 1] == '.' && (i == 0 || path[i - 1] == '/') &&
            (path[i + 2] == '/' || path[i + 2] == 0))
            return false;
    return true;
}

static bool safe_id(const char *id) {
    if (id[0] < 'a' || id[0] > 'z')
        return false;
    for (size_t i = 1; id[i]; i++)
        if (!((id[i] >= 'a' && id[i] <= 'z') || (id[i] >= '0' && id[i] <= '9') || id[i] == '-'))
            return false;
    return true;
}

static bool safe_label(const char *label) {
    if (!label[0])
        return false;
    for (size_t i = 0; label[i]; i++)
        if ((unsigned char)label[i] < 0x20 || (unsigned char)label[i] > 0x7e)
            return false;
    return true;
}

static uint32_t capability(const struct parser *p, size_t token) {
    static const struct {
        const char *name;
        uint32_t bit;
    } known[] = {{"gui", APP_CAP_GUI},
                 {"events", APP_CAP_EVENTS},
                 {"vfs.read", APP_CAP_VFS_READ},
                 {"apps.list", APP_CAP_APPS_LIST},
                 {"system.info", APP_CAP_SYSTEM_INFO},
                 {"clock.read", APP_CAP_CLOCK_READ},
                 {"process.exit", APP_CAP_PROCESS_EXIT},
                 {"settings.theme", APP_CAP_SETTINGS_THEME},
                 {"settings.timezone", APP_CAP_SETTINGS_TIMEZONE},
                 {"log.write", APP_CAP_LOG_WRITE}};
    for (size_t i = 0; i < sizeof(known) / sizeof(known[0]); i++)
        if (string_equal(p, token, known[i].name))
            return known[i].bit;
    return 0;
}

static bool parse_app(const struct parser *p, size_t token, app_manifest_entry_t *entry) {
    if (p->tokens[token].kind != JSON_OBJECT ||
        !copy_string(p, object_get(p, token, "id"), entry->id, sizeof(entry->id)) ||
        !copy_string(p, object_get(p, token, "name"), entry->name, sizeof(entry->name)) ||
        !copy_string(p, object_get(p, token, "executable"), entry->executable,
                     sizeof(entry->executable)) ||
        !copy_string(p, object_get(p, token, "icon"), entry->icon, sizeof(entry->icon)) ||
        !copy_string(p, object_get(p, token, "category"), entry->category,
                     sizeof(entry->category)) ||
        !safe_id(entry->id) || !safe_absolute_path(entry->executable) ||
        !safe_absolute_path(entry->icon))
        return false;
    size_t autostart = object_get(p, token, "autostart");
    if (autostart == SIZE_MAX || p->tokens[autostart].kind != JSON_PRIMITIVE)
        return false;
    size_t primitive_size = p->tokens[autostart].end - p->tokens[autostart].begin;
    const char *primitive = p->text + p->tokens[autostart].begin;
    if (primitive_size == 4 && !memcmp(primitive, "true", 4))
        entry->autostart = true;
    else if (primitive_size == 5 && !memcmp(primitive, "false", 5))
        entry->autostart = false;
    else
        return false;
    size_t caps = object_get(p, token, "capabilities");
    if (caps == SIZE_MAX || p->tokens[caps].kind != JSON_ARRAY)
        return false;
    for (size_t i = caps + 1; i < p->tokens[caps].subtree_end; i = p->tokens[i].subtree_end) {
        uint32_t bit = capability(p, i);
        if (!bit || (entry->capabilities & bit))
            return false;
        entry->capabilities |= bit;
    }
    return true;
}

bool app_manifest_load(const char *json, size_t size, app_registry_t *registry) {
    if (!json || !size || !registry)
        return false;
    struct parser parser = {.text = json, .size = size};
    size_t root_token;
    if (!parse_value(&parser, 0, &root_token))
        return false;
    whitespace(&parser);
    if (parser.cursor != parser.size || parser.tokens[root_token].kind != JSON_OBJECT)
        return false;
    size_t version = object_get(&parser, root_token, "schema_version");
    if (version == SIZE_MAX || parser.tokens[version].kind != JSON_PRIMITIVE ||
        parser.tokens[version].end - parser.tokens[version].begin != 1 ||
        parser.text[parser.tokens[version].begin] != '1')
        return false;
    size_t apps = object_get(&parser, root_token, "apps");
    if (apps == SIZE_MAX || parser.tokens[apps].kind != JSON_ARRAY)
        return false;
    memset(registry, 0, sizeof(*registry));
    unsigned autostart_count = 0;
    for (size_t i = apps + 1; i < parser.tokens[apps].subtree_end;
         i = parser.tokens[i].subtree_end) {
        app_manifest_entry_t candidate = {0};
        if (!parse_app(&parser, i, &candidate))
            continue;
        bool duplicate = false;
        for (size_t j = 0; j < registry->count; j++)
            duplicate |= !strcmp(registry->entries[j].id, candidate.id);
        if (duplicate || registry->count == APP_MANIFEST_MAX_APPS)
            continue;
        if (candidate.autostart && autostart_count)
            continue;
        autostart_count += candidate.autostart;
        registry->entries[registry->count++] = candidate;
    }
    size_t start_menu = object_get(&parser, root_token, "start_menu");
    if (!registry->count || start_menu == SIZE_MAX || parser.tokens[start_menu].kind != JSON_ARRAY)
        return false;
    for (size_t i = start_menu + 1; i < parser.tokens[start_menu].subtree_end;
         i = parser.tokens[i].subtree_end) {
        if (registry->start_item_count == APP_MANIFEST_MAX_START_ITEMS ||
            parser.tokens[i].kind != JSON_OBJECT)
            return false;
        app_start_item_t candidate = {0};
        if (!copy_string(&parser, object_get(&parser, i, "id"), candidate.id,
                         sizeof(candidate.id)) ||
            !copy_string(&parser, object_get(&parser, i, "label"), candidate.label,
                         sizeof(candidate.label)) ||
            !copy_string(&parser, object_get(&parser, i, "app_id"), candidate.app_id,
                         sizeof(candidate.app_id)) ||
            !safe_id(candidate.id) || !safe_label(candidate.label) ||
            !app_registry_find(registry, candidate.app_id))
            return false;
        for (size_t j = 0; j < registry->start_item_count; j++)
            if (!strcmp(registry->start_items[j].id, candidate.id))
                return false;
        registry->start_items[registry->start_item_count++] = candidate;
    }
    return registry->start_item_count != 0;
}

const app_manifest_entry_t *app_registry_find(const app_registry_t *registry, const char *id) {
    if (!registry || !id)
        return 0;
    for (size_t i = 0; i < registry->count; i++)
        if (registry->entries[i].id[0] && !strcmp(registry->entries[i].id, id))
            return &registry->entries[i];
    return 0;
}

const app_manifest_entry_t *app_registry_start_target(const app_registry_t *registry,
                                                      size_t index) {
    if (!registry || index >= registry->start_item_count)
        return 0;
    return app_registry_find(registry, registry->start_items[index].app_id);
}

static app_registry_t loaded_registry;

bool app_registry_init(void) {
    static const char path[] = "/usr/share/desktopos/apps/manifest.json";
    const vfs_node_t *node = vfs_lookup(path);
    if (!node || node->type != VFS_FILE || !node->data || !node->size ||
        node->size > MANIFEST_MAX_BYTES ||
        !app_manifest_load((const char *)node->data, (size_t)node->size, &loaded_registry)) {
        log_write(LOG_ERROR, "App manifest unavailable or invalid");
        return false;
    }
    for (size_t i = 0; i < loaded_registry.count; i++) {
        const app_manifest_entry_t *entry = &loaded_registry.entries[i];
        const vfs_node_t *image = vfs_lookup(entry->executable);
        const vfs_node_t *icon = vfs_lookup(entry->icon);
        if (!image || image->type != VFS_FILE)
            log_write(LOG_WARN, "App executable is not staged yet");
        if (!icon || icon->type != VFS_FILE)
            log_write(LOG_WARN, "App icon is missing");
    }
    log_write(LOG_INFO, "Loaded app manifest registry");
    return true;
}

const app_registry_t *app_registry_get(void) { return &loaded_registry; }
