#include <kernel/time.h>

static void outb(uint16_t port, uint8_t value) {
    __asm__ volatile("outb %0,%1" : : "a"(value), "Nd"(port));
}
static uint8_t inb(uint16_t port) {
    uint8_t value;
    __asm__ volatile("inb %1,%0" : "=a"(value) : "Nd"(port));
    return value;
}
static uint8_t cmos_read(uint8_t reg) {
    outb(0x70, (uint8_t)(reg | 0x80)); /* Mask NMI only during the CMOS register transaction. */
    uint8_t value = inb(0x71);
    outb(0x70, 1); /* Restore NMI and leave the index port in a known state. */
    return value;
}

static int decode(uint8_t value, bool binary) {
    if (binary)
        return value;
    return (value & 0x0f) + (value >> 4) * 10;
}

static bool leap_year(int year) { return year % 4 == 0 && (year % 100 != 0 || year % 400 == 0); }

static int64_t days_from_civil(int year, unsigned month, unsigned day) {
    year -= month <= 2;
    int era = (year >= 0 ? year : year - 399) / 400;
    unsigned year_of_era = (unsigned)(year - era * 400);
    unsigned adjusted_month = month > 2 ? month - 3 : month + 9;
    unsigned day_of_year = (153 * adjusted_month + 2) / 5 + day - 1;
    unsigned day_of_era = year_of_era * 365 + year_of_era / 4 - year_of_era / 100 + day_of_year;
    return (int64_t)era * 146097 + (int64_t)day_of_era - 719468;
}

bool rtc_read_utc(int64_t *epoch_seconds) {
    if (!epoch_seconds)
        return false;
    uint8_t sample[7] = {0};
    bool stable = false;
    for (unsigned attempt = 0; attempt < 8 && !stable; attempt++) {
        unsigned spins = 100000;
        while ((cmos_read(0x0a) & 0x80) && spins--)
            __asm__ volatile("pause");
        if (!spins)
            continue;
        uint8_t first[7] = {cmos_read(0), cmos_read(2), cmos_read(4),   cmos_read(7),
                            cmos_read(8), cmos_read(9), cmos_read(0x32)};
        uint8_t second[7] = {cmos_read(0), cmos_read(2), cmos_read(4),   cmos_read(7),
                             cmos_read(8), cmos_read(9), cmos_read(0x32)};
        stable = true;
        for (unsigned i = 0; i < 7; i++)
            if (first[i] != second[i])
                stable = false;
        if (stable)
            for (unsigned i = 0; i < 7; i++)
                sample[i] = second[i];
    }
    if (!stable)
        return false;

    uint8_t status_b = cmos_read(0x0b);
    bool binary = (status_b & 4) != 0;
    bool hour_24 = (status_b & 2) != 0;
    bool pm = (sample[2] & 0x80) != 0;
    int second = decode(sample[0], binary);
    int minute = decode(sample[1], binary);
    int hour = decode((uint8_t)(sample[2] & 0x7f), binary);
    int day = decode(sample[3], binary);
    int month = decode(sample[4], binary);
    int year = decode(sample[5], binary);
    int century = decode(sample[6], binary);
    if (!hour_24) {
        if (hour < 1 || hour > 12)
            return false;
        hour = (hour % 12) + (pm ? 12 : 0);
    }
    if (century >= 19 && century <= 99)
        year += century * 100;
    else
        year += year >= 70 ? 1900 : 2000;
    static const uint8_t month_days[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (year < 1970 || month < 1 || month > 12 || day < 1 || second > 59 || minute > 59 ||
        hour > 23)
        return false;
    int max_day = month_days[month - 1] + (month == 2 && leap_year(year));
    if (day > max_day)
        return false;
    *epoch_seconds = days_from_civil(year, (unsigned)month, (unsigned)day) * 86400 + hour * 3600 +
                     minute * 60 + second;
    return true;
}
