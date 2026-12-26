#include "../gui/taskbar_clock.h"
#include <cassert>
#include <cstring>

namespace {
bool rtc_available;
kernel_datetime_t rtc_value{};
} // namespace

extern "C" bool clock_read_local(kernel_datetime_t *result) {
    if (!rtc_available || !result)
        return false;
    *result = rtc_value;
    return true;
}

int main() {
    using namespace desktopos::gui;
    kernel_datetime_t datetime{2026, 6, 15, 23, 59, 0, 0, false};
    char time[6]{};
    char date[11]{};
    assert(taskbar_clock_format(&datetime, time, sizeof(time), date, sizeof(date)));
    assert(std::strcmp(time, "23:59") == 0);
    assert(std::strcmp(date, "06/15/2026") == 0);

    char short_time[5] = "keep";
    assert(!taskbar_clock_format(&datetime, short_time, sizeof(short_time), date, sizeof(date)));
    assert(std::strcmp(short_time, "keep") == 0);
    datetime.hour = 24;
    assert(!taskbar_clock_format(&datetime, time, sizeof(time), date, sizeof(date)));
    datetime = {2024, 2, 29, 12, 0, 0, 0, false};
    assert(taskbar_clock_format(&datetime, time, sizeof(time), date, sizeof(date)));
    datetime.year = 2023;
    assert(!taskbar_clock_format(&datetime, time, sizeof(time), date, sizeof(date)));

    TaskbarClock clock{};
    rtc_value = {2000, 1, 2, 0, 3, 0, 0, false};
    rtc_available = true;
    taskbar_clock_update(&clock);
    assert(std::strcmp(clock.time, "00:03") == 0);
    assert(std::strcmp(clock.date, "01/02/2000") == 0);

    rtc_available = false;
    taskbar_clock_update(&clock);
    assert(std::strcmp(clock.time, "--:--") == 0);
    assert(std::strcmp(clock.date, "--/--/----") == 0);
    taskbar_clock_update(nullptr);
    return 0;
}
