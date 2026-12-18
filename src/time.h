/* time.h - CC library: date and time (CLIB4.A).
 *
 * The clock source is the IOCS RTGET seat (the X1
 * sub-CPU calendar).  time() returns seconds since
 * 1970-01-01 00:00:00 with the RTC reading taken
 * as-is: there is no time zone on TapeOS, so
 * localtime and gmtime are the same conversion and
 * mktime is its inverse.  A machine without an RTC
 * (RTGET stub) makes time() return (time_t)-1.
 * The RTC year is two digits, read as 2000+yy.
 * clock() is RTC seconds since the first call,
 * times CLOCKS_PER_SEC (one-second resolution; it
 * is a wall clock, not CPU time).  strftime covers
 * %Y %y %m %d %e %H %M %S %j %p %a %A %b %B %F %T %%.
 */
#ifndef TIME_H
#define TIME_H

#ifndef NULL
#define NULL 0
#endif

#ifndef __SIZE_T_DEFINED
#define __SIZE_T_DEFINED
typedef int size_t;
#endif

typedef long time_t;
typedef long clock_t;

#define CLOCKS_PER_SEC 1000L

struct tm {
    int tm_sec;
    int tm_min;
    int tm_hour;
    int tm_mday;
    int tm_mon;         /* 0..11 */
    int tm_year;        /* years since 1900 */
    int tm_wday;        /* 0 = Sunday */
    int tm_yday;        /* 0..365 */
    int tm_isdst;
};

time_t time(time_t *t);
clock_t clock(void);
double difftime(time_t a, time_t b);
struct tm *localtime(time_t *t);
struct tm *gmtime(time_t *t);
time_t mktime(struct tm *tm);
char *asctime(struct tm *tm);
char *ctime(time_t *t);
size_t strftime(char *buf, size_t max, char *fmt,
                struct tm *tm);

#endif
