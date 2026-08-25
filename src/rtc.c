#include "rtc.h"
#include "ports.h"
#include "string.h"

static uint8_t cmos_read(uint8_t reg) {
    outb(0x70, reg);
    return inb(0x71);
}

static uint8_t bcd_to_bin(uint8_t v) {
    return (uint8_t)((v & 0x0F) + ((v >> 4) * 10));
}

void rtc_read(rtc_time_t *t) {
    while (cmos_read(0x0A) & 0x80) {
    }
    uint8_t sec  = cmos_read(0x00);
    uint8_t min  = cmos_read(0x02);
    uint8_t hour = cmos_read(0x04);
    uint8_t day  = cmos_read(0x07);
    uint8_t mon  = cmos_read(0x08);
    uint8_t yr   = cmos_read(0x09);
    uint8_t cent = cmos_read(0x32);
    uint8_t statb = cmos_read(0x0B);

    if (!(statb & 0x04)) {
        sec  = bcd_to_bin(sec);
        min  = bcd_to_bin(min);
        hour = bcd_to_bin(hour & 0x7F);
        day  = bcd_to_bin(day);
        mon  = bcd_to_bin(mon);
        yr   = bcd_to_bin(yr);
        cent = bcd_to_bin(cent);
    }
    t->second = sec;
    t->minute = min;
    t->hour   = hour;
    t->day    = day;
    t->month  = mon;
    if (cent >= 19 && cent <= 21) {
        t->year = (uint16_t)(cent * 100 + yr);
    } else {
        t->year = (uint16_t)(2000 + yr);
    }
}

static void put2(char *p, int v) {
    p[0] = (char)('0' + (v / 10) % 10);
    p[1] = (char)('0' + (v % 10));
}

void rtc_format(char *buf, int buflen) {
    rtc_time_t t;
    rtc_read(&t);
    if (buflen < 20) {
        if (buflen > 0) buf[0] = 0;
        return;
    }
    /* YYYY-MM-DD HH:MM:SS */
    buf[0] = (char)('0' + (t.year / 1000) % 10);
    buf[1] = (char)('0' + (t.year / 100) % 10);
    buf[2] = (char)('0' + (t.year / 10) % 10);
    buf[3] = (char)('0' + (t.year % 10));
    buf[4] = '-';
    put2(buf + 5, t.month);
    buf[7] = '-';
    put2(buf + 8, t.day);
    buf[10] = ' ';
    put2(buf + 11, t.hour);
    buf[13] = ':';
    put2(buf + 14, t.minute);
    buf[16] = ':';
    put2(buf + 17, t.second);
    buf[19] = 0;
}
