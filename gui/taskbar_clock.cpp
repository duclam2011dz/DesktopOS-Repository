#include "taskbar_clock.h"
extern "C" {
#include <kernel/graphics.h>
}

namespace desktopos::gui {
namespace {
#ifndef DESKTOPOS_VISUAL_TEST
bool valid_date(int year, int month, int day) {
    static constexpr int month_lengths[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month < 1 || month > 12 || day < 1)
        return false;
    int maximum = month_lengths[month - 1];
    const bool leap_year = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
    if (month == 2 && leap_year)
        maximum++;
    return day <= maximum;
}

void set_unavailable(TaskbarClock *clock) {
    clock->time[0] = '-';
    clock->time[1] = '-';
    clock->time[2] = ':';
    clock->time[3] = '-';
    clock->time[4] = '-';
    clock->time[5] = 0;
    clock->date[0] = '-';
    clock->date[1] = '-';
    clock->date[2] = '/';
    clock->date[3] = '-';
    clock->date[4] = '-';
    clock->date[5] = '/';
    clock->date[6] = '-';
    clock->date[7] = '-';
    clock->date[8] = '-';
    clock->date[9] = '-';
    clock->date[10] = 0;
}
#endif
} // namespace

bool taskbar_clock_format(const kernel_datetime_t *datetime, char *time, size_t time_capacity,
                          char *date, size_t date_capacity) {
#ifdef DESKTOPOS_VISUAL_TEST
    (void)datetime;
    (void)time;
    (void)time_capacity;
    (void)date;
    (void)date_capacity;
    return false;
#else
    if (!datetime || !time || !date || time_capacity < 6 || date_capacity < 11 ||
        datetime->year < 0 || datetime->year > 9999 ||
        !valid_date(datetime->year, datetime->month, datetime->day) || datetime->hour < 0 ||
        datetime->hour > 23 || datetime->minute < 0 || datetime->minute > 59)
        return false;

    char formatted_time[6] = {
        (char)('0' + datetime->hour / 10),   (char)('0' + datetime->hour % 10),   ':',
        (char)('0' + datetime->minute / 10), (char)('0' + datetime->minute % 10), 0};
    char formatted_date[11] = {(char)('0' + datetime->month / 10),
                               (char)('0' + datetime->month % 10),
                               '/',
                               (char)('0' + datetime->day / 10),
                               (char)('0' + datetime->day % 10),
                               '/',
                               (char)('0' + datetime->year / 1000 % 10),
                               (char)('0' + datetime->year / 100 % 10),
                               (char)('0' + datetime->year / 10 % 10),
                               (char)('0' + datetime->year % 10),
                               0};
    for (size_t i = 0; i < sizeof(formatted_time); i++)
        time[i] = formatted_time[i];
    for (size_t i = 0; i < sizeof(formatted_date); i++)
        date[i] = formatted_date[i];
    return true;
#endif
}

void taskbar_clock_update(TaskbarClock *clock) {
    if (!clock)
        return;
#ifdef DESKTOPOS_VISUAL_TEST
    clock->time[0] = '1';
    clock->time[1] = '2';
    clock->time[2] = ':';
    clock->time[3] = '3';
    clock->time[4] = '4';
    clock->time[5] = 0;
    clock->date[0] = '0';
    clock->date[1] = '6';
    clock->date[2] = '/';
    clock->date[3] = '1';
    clock->date[4] = '5';
    clock->date[5] = '/';
    clock->date[6] = '2';
    clock->date[7] = '0';
    clock->date[8] = '2';
    clock->date[9] = '6';
    clock->date[10] = 0;
    return;
#else
    kernel_datetime_t datetime{};
    if (!clock_read_local(&datetime) ||
        !taskbar_clock_format(&datetime, clock->time, sizeof(clock->time), clock->date,
                              sizeof(clock->date)))
        set_unavailable(clock);
#endif
}

void taskbar_clock_draw(const TaskbarClock *clock, int width, int height, int taskbar_height) {
    if (!clock || width < 86 || taskbar_height <= 0 || height < taskbar_height)
        return;
    constexpr uint32_t ink = 0x14263d;
    const int taskbar_y = height - taskbar_height;
    draw_rect(width - 86, taskbar_y + 8, 1, 36, 0x789bb789);
    draw_string_transparent(width - 78, taskbar_y + 8, clock->time, ink);
    draw_string_transparent(width - 78, taskbar_y + 27, clock->date, ink);
}
} // namespace desktopos::gui
