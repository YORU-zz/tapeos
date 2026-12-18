/* time.c - CC library time (see time.h).
 * CLIB4.A member TIME.OBJ. */
#include "time.h"
#include "string.h"
#include "stdlib.h"

int __cc_rtget(char *buf);

static int mdays[12] = {
    31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31
};

static int is_leap(int y)
{
    return y % 4 == 0 && (y % 100 != 0 || y % 400 == 0);
}

/* days since 1970-01-01 for a civil date */
static long days_from_civil(int y, int m, int d)
{
    long era;
    int yoe;
    int doy;
    long doe;   /* up to 146096: does not fit int */
    if (m <= 2)
        y--;
    era = (y >= 0 ? y : y - 399) / 400;
    yoe = (int)(y - era * 400);
    doy = (153 * (m > 2 ? m - 3 : m + 9) + 2) / 5 +
        d - 1;
    doe = yoe * 365L + yoe / 4 - yoe / 100 + doy;
    return era * 146097L + doe - 719468L;
}

static void civil_from_days(long z, int *y, int *m,
                            int *d)
{
    long era;
    long doe;   /* up to 146096: does not fit int */
    int yoe;
    int doy;
    int mp;
    z += 719468L;
    era = (z >= 0 ? z : z - 146096L) / 146097L;
    doe = z - era * 146097L;
    yoe = (int)((doe - doe / 1460L + doe / 36524L -
                 doe / 146096L) / 365L);
    doy = (int)(doe - (365L * yoe + yoe / 4 -
                       yoe / 100));
    mp = (5 * doy + 2) / 153;
    *d = doy - (153 * mp + 2) / 5 + 1;
    *m = mp < 10 ? mp + 3 : mp - 9;
    *y = (int)(yoe + era * 400) + (*m <= 2);
}

time_t time(time_t *t)
{
    char buf[6];
    long v;
    if (__cc_rtget(buf) != 0)
        return (time_t)-1;
    if (buf[1] < 1 || buf[1] > 12 ||
        buf[2] < 1 || buf[2] > 31 ||
        buf[3] > 23 || buf[4] > 59 || buf[5] > 59)
        return (time_t)-1;
    v = days_from_civil(2000 + (buf[0] & 255),
                        buf[1], buf[2]) * 86400L +
        buf[3] * 3600L + buf[4] * 60L + buf[5];
    if (t)
        *t = v;
    return v;
}

clock_t clock(void)
{
    static long first;
    long now;
    now = time(NULL);
    if (now < 0)
        return (clock_t)-1;
    if (first == 0)
        first = now;
    return (clock_t)((now - first) * CLOCKS_PER_SEC);
}

double difftime(time_t a, time_t b)
{
    return (double)(a - b);
}

static struct tm tm_buf;

struct tm *gmtime(time_t *t)
{
    long days;
    long rem;
    int y;
    int m;
    int d;
    int i;
    days = *t / 86400L;
    rem = *t % 86400L;
    if (rem < 0) {
        rem += 86400L;
        days--;
    }
    civil_from_days(days, &y, &m, &d);
    tm_buf.tm_year = y - 1900;
    tm_buf.tm_mon = m - 1;
    tm_buf.tm_mday = d;
    tm_buf.tm_hour = (int)(rem / 3600L);
    tm_buf.tm_min = (int)((rem % 3600L) / 60L);
    tm_buf.tm_sec = (int)(rem % 60L);
    tm_buf.tm_wday = (int)((days + 4) % 7);
    if (tm_buf.tm_wday < 0)
        tm_buf.tm_wday += 7;
    tm_buf.tm_yday = d - 1;
    for (i = 0; i < m - 1; i++) {
        tm_buf.tm_yday += mdays[i];
        if (i == 1 && is_leap(y))
            tm_buf.tm_yday++;
    }
    tm_buf.tm_isdst = 0;
    return &tm_buf;
}

struct tm *localtime(time_t *t)
{
    return gmtime(t);
}

time_t mktime(struct tm *tm)
{
    long v;
    v = days_from_civil(tm->tm_year + 1900,
                        tm->tm_mon + 1,
                        tm->tm_mday) * 86400L +
        tm->tm_hour * 3600L + tm->tm_min * 60L +
        tm->tm_sec;
    *tm = *gmtime(&v);
    return v;
}

static char *wdays[7] = {
    "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"
};
static char *wdays_full[7] = {
    "Sunday", "Monday", "Tuesday", "Wednesday",
    "Thursday", "Friday", "Saturday"
};
static char *mons[12] = {
    "Jan", "Feb", "Mar", "Apr", "May", "Jun",
    "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"
};
static char *mons_full[12] = {
    "January", "February", "March", "April", "May",
    "June", "July", "August", "September", "October",
    "November", "December"
};

static void put2(char *buf, int v)
{
    buf[0] = '0' + (v / 10) % 10;
    buf[1] = '0' + v % 10;
}

char *asctime(struct tm *tm)
{
    static char buf[26];
    strcpy(buf, wdays[tm->tm_wday]);
    strcat(buf, " ");
    strcat(buf, mons[tm->tm_mon]);
    strcat(buf, " ");
    if (tm->tm_mday < 10)
        strcat(buf, " ");
    {
        char num[8];
        itoa(tm->tm_mday, num, 10);
        strcat(buf, num);
    }
    strcat(buf, " ");
    put2(buf + strlen(buf), tm->tm_hour);
    strcat(buf, ":");
    put2(buf + strlen(buf), tm->tm_min);
    strcat(buf, ":");
    put2(buf + strlen(buf), tm->tm_sec);
    strcat(buf, " ");
    {
        char num[8];
        itoa(tm->tm_year + 1900, num, 10);
        strcat(buf, num);
    }
    strcat(buf, "\n");
    return buf;
}

char *ctime(time_t *t)
{
    return asctime(localtime(t));
}

size_t strftime(char *buf, size_t max, char *fmt,
                struct tm *tm)
{
    size_t n;
    int i;
    char tmp[16];
    n = 0;
    i = 0;
    if (max == 0)
        return 0;
    while (fmt[i]) {
        char *piece;
        int c;
        c = fmt[i++] & 255;
        if (c != '%') {
            if (n + 1 >= max)
                return 0;
            buf[n++] = c;
            continue;
        }
        c = fmt[i++] & 255;
        piece = tmp;
        tmp[0] = 0;
        switch (c) {
        case 'Y':
            itoa(tm->tm_year + 1900, tmp, 10);
            break;
        case 'y':
            put2(tmp, (tm->tm_year + 1900) % 100);
            tmp[2] = 0;
            break;
        case 'm':
            put2(tmp, tm->tm_mon + 1);
            tmp[2] = 0;
            break;
        case 'd':
            put2(tmp, tm->tm_mday);
            tmp[2] = 0;
            break;
        case 'e':
            tmp[0] = tm->tm_mday < 10 ? ' ' :
                '0' + tm->tm_mday / 10;
            tmp[1] = '0' + tm->tm_mday % 10;
            tmp[2] = 0;
            break;
        case 'H':
            put2(tmp, tm->tm_hour);
            tmp[2] = 0;
            break;
        case 'M':
            put2(tmp, tm->tm_min);
            tmp[2] = 0;
            break;
        case 'S':
            put2(tmp, tm->tm_sec);
            tmp[2] = 0;
            break;
        case 'j': {
            int v;
            v = tm->tm_yday + 1;
            tmp[0] = '0' + v / 100;
            tmp[1] = '0' + (v / 10) % 10;
            tmp[2] = '0' + v % 10;
            tmp[3] = 0;
            break;
        }
        case 'p':
            piece = tm->tm_hour < 12 ? "AM" : "PM";
            break;
        case 'a':
            piece = wdays[tm->tm_wday];
            break;
        case 'A':
            piece = wdays_full[tm->tm_wday];
            break;
        case 'b':
        case 'h':
            piece = mons[tm->tm_mon];
            break;
        case 'B':
            piece = mons_full[tm->tm_mon];
            break;
        case 'F': {
            size_t r;
            r = strftime(buf + n, max - n,
                         "%Y-%m-%d", tm);
            return r ? n + r : 0;
        }
        case 'T': {
            size_t r;
            r = strftime(buf + n, max - n,
                         "%H:%M:%S", tm);
            return r ? n + r : 0;
        }
        case '%':
            tmp[0] = '%';
            tmp[1] = 0;
            break;
        default:
            tmp[0] = '%';
            tmp[1] = c;
            tmp[2] = 0;
            break;
        }
        if (n + strlen(piece) >= max)
            return 0;
        strcpy(buf + n, piece);
        n += strlen(piece);
    }
    buf[n] = 0;
    return n;
}
