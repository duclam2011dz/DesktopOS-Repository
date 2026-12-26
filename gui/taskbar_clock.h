#ifndef DESKTOPOS_GUI_TASKBAR_CLOCK_H
#define DESKTOPOS_GUI_TASKBAR_CLOCK_H

extern "C" {
#include <kernel/graphics.h>
#include <kernel/time.h>
}

namespace desktopos::gui {
struct TaskbarClock {
    char time[6];
    char date[11];
};

bool taskbar_clock_format(const kernel_datetime_t *datetime, char *time, size_t time_capacity,
                          char *date, size_t date_capacity);
void taskbar_clock_update(TaskbarClock *clock);
void taskbar_clock_draw(const TaskbarClock *clock, int width, int height, int taskbar_height);
} // namespace desktopos::gui

#endif
