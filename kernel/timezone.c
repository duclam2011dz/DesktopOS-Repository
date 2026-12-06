#include "vfs.h"
#include <kernel/string.h>
#include <kernel/time.h>

#define TZ_MAX_TRANSITIONS 4096
#define TZ_MAX_NAME 96
#define TZIF_HEADER 44

struct tz_type {
    int32_t offset;
    bool is_dst;
};
struct tz_rule {
    unsigned month, week, weekday;
    int32_t seconds;
};
static int64_t transitions[TZ_MAX_TRANSITIONS];
static uint8_t transition_types[TZ_MAX_TRANSITIONS];
static struct tz_type types[256];
static size_t transition_count, type_count;
static int32_t footer_standard, footer_daylight;
static struct tz_rule footer_start, footer_end;
static bool footer_valid, footer_has_dst, zone_valid;
static char zone_name[TZ_MAX_NAME];

static uint32_t be32(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}
static uint64_t be64(const uint8_t *p) { return ((uint64_t)be32(p) << 32) | be32(p + 4); }
static int32_t signed_be32(const uint8_t *p) { return (int32_t)be32(p); }
static int64_t signed_be64(const uint8_t *p) { return (int64_t)be64(p); }

struct tz_counts {
    uint32_t gmt, standard, leap, time, type, chars;
};
static bool read_header(const uint8_t *p, size_t size, struct tz_counts *counts, uint8_t *version) {
    if (size < TZIF_HEADER || memcmp(p, "TZif", 4))
        return false;
    *version = p[4];
    counts->gmt = be32(p + 20);
    counts->standard = be32(p + 24);
    counts->leap = be32(p + 28);
    counts->time = be32(p + 32);
    counts->type = be32(p + 36);
    counts->chars = be32(p + 40);
    return counts->type > 0 && counts->type <= 256 && counts->time <= TZ_MAX_TRANSITIONS &&
           counts->chars <= 1u << 20 && counts->leap <= TZ_MAX_TRANSITIONS &&
           counts->gmt <= counts->type && counts->standard <= counts->type;
}
static bool block_size(const struct tz_counts *c, unsigned width, size_t *out) {
    uint64_t size = (uint64_t)c->time * width + c->time + (uint64_t)c->type * 6 + c->chars +
                    (uint64_t)c->leap * (width + 4) + c->standard + c->gmt;
    if (size > SIZE_MAX)
        return false;
    *out = (size_t)size;
    return true;
}

static bool parse_number(const char **text, int *value) {
    if (**text < '0' || **text > '9')
        return false;
    int result = 0;
    do {
        int digit = *(*text)++ - '0';
        if (result > (INT32_MAX - digit) / 10)
            return false;
        result = result * 10 + digit;
    } while (**text >= '0' && **text <= '9');
    *value = result;
    return true;
}
static bool skip_abbreviation(const char **text) {
    if (**text == '<') {
        (*text)++;
        while (**text && **text != '>')
            (*text)++;
        if (**text != '>')
            return false;
        (*text)++;
        return true;
    }
    unsigned length = 0;
    while ((**text >= 'A' && **text <= 'Z') || (**text >= 'a' && **text <= 'z')) {
        (*text)++;
        length++;
    }
    return length >= 3;
}
static bool parse_hms(const char **text, int32_t *seconds) {
    int sign = 1, hour, minute = 0, second = 0;
    if (**text == '-') {
        sign = -1;
        (*text)++;
    } else if (**text == '+')
        (*text)++;
    if (!parse_number(text, &hour) || hour > 167)
        return false;
    if (**text == ':') {
        (*text)++;
        if (!parse_number(text, &minute) || minute > 59)
            return false;
        if (**text == ':') {
            (*text)++;
            if (!parse_number(text, &second) || second > 59)
                return false;
        }
    }
    *seconds = (int32_t)(sign * (hour * 3600 + minute * 60 + second));
    return true;
}
static bool parse_rule(const char **text, struct tz_rule *rule) {
    if (**text != 'M')
        return false;
    (*text)++;
    int month, week, weekday;
    if (!parse_number(text, &month) || **text != '.')
        return false;
    (*text)++;
    if (!parse_number(text, &week) || **text != '.')
        return false;
    (*text)++;
    if (!parse_number(text, &weekday))
        return false;
    if (month < 1 || month > 12 || week < 1 || week > 5 || weekday < 0 || weekday > 6)
        return false;
    rule->month = (unsigned)month;
    rule->week = (unsigned)week;
    rule->weekday = (unsigned)weekday;
    rule->seconds = 7200;
    if (**text == '/') {
        (*text)++;
        if (!parse_hms(text, &rule->seconds))
            return false;
    }
    return true;
}
static bool parse_footer(const char *footer) {
    footer_valid = footer_has_dst = false;
    const char *p = footer;
    if (!skip_abbreviation(&p) || !parse_hms(&p, &footer_standard))
        return false;
    footer_standard = -footer_standard; /* POSIX offsets have the opposite sign. */
    if (!*p) {
        footer_daylight = footer_standard;
        footer_valid = true;
        return true;
    }
    if (!skip_abbreviation(&p))
        return false;
    footer_daylight = footer_standard + 3600;
    if (*p != ',' && *p) {
        int32_t posix_offset;
        if (!parse_hms(&p, &posix_offset))
            return false;
        footer_daylight = -posix_offset;
    }
    if (*p++ != ',' || !parse_rule(&p, &footer_start) || *p++ != ',' ||
        !parse_rule(&p, &footer_end) || *p)
        return false;
    footer_has_dst = footer_valid = true;
    return true;
}

bool timezone_load_tzif(const char *name, const void *data, size_t size) {
    zone_valid = false;
    if (!name || !data || size < TZIF_HEADER)
        return false;
    const uint8_t *bytes = data;
    struct tz_counts counts;
    uint8_t version;
    if (!read_header(bytes, size, &counts, &version))
        return false;
    unsigned width = 4;
    size_t header_offset = 0;
    if (version == '2' || version == '3' || version == '4') {
        size_t first_size;
        if (!block_size(&counts, 4, &first_size) || first_size > size - TZIF_HEADER ||
            size - TZIF_HEADER - first_size < TZIF_HEADER)
            return false;
        header_offset = TZIF_HEADER + first_size;
        if (!read_header(bytes + header_offset, size - header_offset, &counts, &version))
            return false;
        width = 8;
    }
    size_t payload = header_offset + TZIF_HEADER, size_of_block;
    if (!block_size(&counts, width, &size_of_block) || size_of_block > size - payload)
        return false;
    size_t cursor = payload;
    for (uint32_t i = 0; i < counts.time; i++) {
        transitions[i] = width == 8 ? signed_be64(bytes + cursor) : (int32_t)be32(bytes + cursor);
        cursor += width;
    }
    for (uint32_t i = 0; i < counts.time; i++) {
        transition_types[i] = bytes[cursor++];
        if (transition_types[i] >= counts.type)
            return false;
    }
    type_count = counts.type;
    for (size_t i = 0; i < type_count; i++) {
        types[i].offset = signed_be32(bytes + cursor);
        types[i].is_dst = bytes[cursor + 4] != 0;
        if (bytes[cursor + 4] > 1)
            return false;
        cursor += 6;
    }
    transition_count = counts.time;
    footer_valid = footer_has_dst = false;
    if (width == 8 && payload + size_of_block < size && bytes[payload + size_of_block] == '\n') {
        size_t start = payload + size_of_block + 1, end = start;
        while (end < size && bytes[end] != '\n')
            end++;
        if (end < size && end - start < 128) {
            char footer[128];
            memcpy(footer, bytes + start, end - start);
            footer[end - start] = 0;
            if (footer[0])
                (void)parse_footer(footer);
        }
    }
    size_t name_len = strlen(name);
    if (name_len >= sizeof(zone_name))
        return false;
    memcpy(zone_name, name, name_len + 1);
    zone_valid = true;
    return true;
}

static int64_t days_from_civil(int year, unsigned month, unsigned day) {
    year -= month <= 2;
    int era = (year >= 0 ? year : year - 399) / 400;
    unsigned yoe = (unsigned)(year - era * 400);
    unsigned mp = month > 2 ? month - 3 : month + 9;
    unsigned doy = (153 * mp + 2) / 5 + day - 1;
    unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return (int64_t)era * 146097 + (int64_t)doe - 719468;
}
static void civil_from_days(int64_t days, int *year, int *month, int *day) {
    days += 719468;
    int64_t era = (days >= 0 ? days : days - 146096) / 146097;
    unsigned doe = (unsigned)(days - era * 146097);
    unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    int y = (int)yoe + (int)era * 400;
    unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    unsigned mp = (5 * doy + 2) / 153;
    unsigned d = doy - (153 * mp + 2) / 5 + 1;
    unsigned m = mp < 10 ? mp + 3 : mp - 9;
    y += m <= 2;
    *year = y;
    *month = (int)m;
    *day = (int)d;
}
static bool leap_year(int year) { return year % 4 == 0 && (year % 100 != 0 || year % 400 == 0); }
static int weekday_from_days(int64_t days) {
    int value = (int)((days + 4) % 7);
    return value < 0 ? value + 7 : value;
}
static unsigned days_in_month(int year, unsigned month) {
    static const uint8_t lengths[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    return lengths[month - 1] + (month == 2 && leap_year(year));
}
static int64_t transition_for_rule(int year, const struct tz_rule *rule, int32_t offset_before) {
    int64_t first_day = days_from_civil(year, rule->month, 1);
    int first_weekday = weekday_from_days(first_day);
    unsigned day =
        1 + (unsigned)(((int)rule->weekday - first_weekday + 7) % 7) + (rule->week - 1) * 7;
    if (rule->week == 5 && day > days_in_month(year, rule->month))
        day -= 7;
    return days_from_civil(year, rule->month, day) * 86400 + rule->seconds - offset_before;
}
static bool posix_offset_for(int64_t epoch, int year, int32_t *offset, bool *dst) {
    if (!footer_valid)
        return false;
    *offset = footer_standard;
    *dst = false;
    if (!footer_has_dst)
        return true;
    int64_t begin = transition_for_rule(year, &footer_start, footer_standard);
    int64_t end = transition_for_rule(year, &footer_end, footer_daylight);
    bool active = begin < end ? epoch >= begin && epoch < end : epoch >= begin || epoch < end;
    if (active) {
        *offset = footer_daylight;
        *dst = true;
    }
    return true;
}

bool timezone_local_time(int64_t epoch_seconds, kernel_datetime_t *result) {
    if (!zone_valid || !result || !type_count)
        return false;
    size_t low = 0, high = transition_count;
    while (low < high) {
        size_t middle = low + (high - low) / 2;
        if (transitions[middle] <= epoch_seconds)
            low = middle + 1;
        else
            high = middle;
    }
    uint8_t type_index = low ? transition_types[low - 1] : 0;
    int32_t offset = types[type_index].offset;
    bool dst = types[type_index].is_dst;
    if (low == transition_count && transition_count &&
        epoch_seconds > transitions[transition_count - 1]) {
        int year, month, day;
        civil_from_days(epoch_seconds / 86400, &year, &month, &day);
        (void)month;
        (void)day;
        int32_t posix;
        bool posix_dst;
        if (posix_offset_for(epoch_seconds, year, &posix, &posix_dst)) {
            offset = posix;
            dst = posix_dst;
        }
    } else if (!transition_count && footer_valid) {
        int year, month, day;
        civil_from_days(epoch_seconds / 86400, &year, &month, &day);
        (void)month;
        (void)day;
        (void)posix_offset_for(epoch_seconds, year, &offset, &dst);
    }
    int64_t local = epoch_seconds + offset;
    int64_t day_number = local / 86400;
    int64_t day_seconds = local % 86400;
    if (day_seconds < 0) {
        day_seconds += 86400;
        day_number--;
    }
    civil_from_days(day_number, &result->year, &result->month, &result->day);
    result->hour = (int)(day_seconds / 3600);
    result->minute = (int)((day_seconds / 60) % 60);
    result->second = (int)(day_seconds % 60);
    result->utc_offset_seconds = offset;
    result->daylight_saving = dst;
    return true;
}

bool timezone_set(const char *iana_name) {
    if (!iana_name || !*iana_name || strlen(iana_name) >= TZ_MAX_NAME || iana_name[0] == '/')
        return false;
    for (size_t i = 0; i < strlen(iana_name); i++) {
        char c = iana_name[i];
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
              c == '_' || c == '-' || c == '+' || c == '/'))
            return false;
    }
    for (const char *p = iana_name; *p; p++)
        if (p[0] == '.' && p[1] == '.')
            return false;
    char path[TZ_MAX_NAME + 32];
    size_t prefix = strlen("usr/share/zoneinfo/");
    memcpy(path, "usr/share/zoneinfo/", prefix);
    memcpy(path + prefix, iana_name, strlen(iana_name) + 1);
    const vfs_node_t *node = vfs_lookup(path);
    if (!node || node->type != VFS_FILE)
        return false;
    return timezone_load_tzif(iana_name, node->data, (size_t)node->size);
}
const char *timezone_current(void) { return zone_valid ? zone_name : "UTC"; }
bool clock_read_local(kernel_datetime_t *result) {
    int64_t epoch;
    return rtc_read_utc(&epoch) && timezone_local_time(epoch, result);
}
