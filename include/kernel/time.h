#ifndef DESKTOPOS_TIME_H
#define DESKTOPOS_TIME_H
#include <kernel/types.h>

typedef struct {
    int year, month, day, hour, minute, second;
    int32_t utc_offset_seconds;
    bool daylight_saving;
} kernel_datetime_t;

bool rtc_read_utc(int64_t *epoch_seconds);
bool timezone_set(const char *iana_name);
bool timezone_load_tzif(const char *name, const void *data, size_t size);
const char *timezone_current(void);
bool timezone_local_time(int64_t epoch_seconds, kernel_datetime_t *result);
bool clock_read_local(kernel_datetime_t *result);

#endif
