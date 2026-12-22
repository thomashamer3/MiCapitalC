#include "dates.h"
#include "util.h"
#include <ctype.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#define timegm _mkgmtime
#endif

static int days_in_month(int y, int m)
{
    static const int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    return m == 2 && ((y % 4 == 0 && y % 100 != 0) || y % 400 == 0) ? 29 : days[m - 1];
}

static int valid_date(int y, int m, int d)
{
    return y >= 1970 && y <= 2999 && m >= 1 && m <= 12 && d >= 1 && d <= days_in_month(y, m);
}

void iso_from_epoch(int64_t epoch, Iso out)
{
    time_t t = (time_t)epoch;
    struct tm local = *localtime(&t);
    struct tm copy = local;
    long offset = (long)(timegm(&copy) - t) / 60;
    long a = offset < 0 ? -offset : offset;
    snprintf(out, sizeof(Iso), "%04u-%02u-%02uT%02u:%02u:%02u%c%02u:%02u",
             (local.tm_year + 1900) % 10000u, (local.tm_mon + 1) % 100u, local.tm_mday % 100u, local.tm_hour % 100u,
             local.tm_min % 100u, local.tm_sec % 100u, offset < 0 ? '-' : '+', (unsigned)a / 60 % 100u, (unsigned)a % 60);
}

void iso_now(Iso out)
{
    iso_from_epoch(time(NULL), out);
}

int iso_make(int y, int mo, int d, int h, int mi, int s, Iso out)
{
    if (!valid_date(y, mo, d)) return fail("La fecha no existe.");
    if (h < 0 || h > 23 || mi < 0 || mi > 59 || s < 0 || s > 59) return fail("La hora no existe.");
    struct tm tm = {.tm_year = y - 1900, .tm_mon = mo - 1, .tm_mday = d,
               .tm_hour = h, .tm_min = mi, .tm_sec = s, .tm_isdst = -1
    };
    time_t t = mktime(&tm);
    if (t == (time_t)-1) return fail("La fecha no es válida en este equipo.");
    iso_from_epoch(t, out);
    return 0;
}

int iso_epoch(const char *iso, int64_t *out)
{
    int y, mo, d, h, mi, s, used = 0;
    if (sscanf(iso, "%4d-%2d-%2dT%2d:%2d:%2d%n", &y, &mo, &d, &h, &mi, &s, &used) != 6 || !used ||
            !valid_date(y, mo, d) || h < 0 || h > 23 || mi < 0 || mi > 59 || s < 0 || s > 59)
        return fail("Fecha ISO no válida.");
    const char *p = iso + used;
    if (*p == '.') for (p++; isdigit((unsigned char)*p); p++) {}
    int offset = 0;
    if (*p == '+' || *p == '-')
    {
        int oh, om;
        if (sscanf(p + 1, "%2d:%2d", &oh, &om) != 2 || oh > 14 || om > 59) return fail("Zona horaria no válida.");
        offset = (oh * 60 + om) * (*p == '-' ? -1 : 1);
    }
    else if (strcmp(p, "Z") != 0)
    {
        return fail("Falta la zona horaria.");
    }
    struct tm tm = {.tm_year = y - 1900, .tm_mon = mo - 1, .tm_mday = d, .tm_hour = h, .tm_min = mi, .tm_sec = s};
    *out = (int64_t)timegm(&tm) - offset * 60;
    return 0;
}

static int parse_dmy(const char *text, int *y, int *m, int *d)
{
    char extra;
    if (sscanf(text, "%2d/%2d/%4d%c", d, m, y, &extra) != 3 || !valid_date(*y, *m, *d))
        return fail("Escribí una fecha real con el formato dd/mm/aaaa.");
    return 0;
}

int iso_from_user(const char *date, const char *hour, Iso out)
{
    time_t t = time(NULL);
    struct tm now = *localtime(&t);
    int y = now.tm_year + 1900, m = now.tm_mon + 1, d = now.tm_mday;
    int h = now.tm_hour, mi = now.tm_min, s = now.tm_sec;
    char extra;
    if (*date && parse_dmy(date, &y, &m, &d)) return -1;
    if (*hour)
    {
        if (sscanf(hour, "%2d:%2d%c", &h, &mi, &extra) != 2) return fail("Escribí la hora con el formato HH:MM.");
        s = 0;
    }
    return iso_make(y, m, d, h, mi, s, out);
}

int ymd_from_user(const char *text, Ymd out)
{
    int y, m, d;
    if (!*text)
    {
        ymd_today(out);
        return 0;
    }
    if (parse_dmy(text, &y, &m, &d)) return -1;
    snprintf(out, sizeof(Ymd), "%04u-%02u-%02u", y % 10000u, m % 100u, d % 100u);
    return 0;
}

int ym_from_user(const char *text, Ym out)
{
    int y, m;
    char extra;
    if (!*text)
    {
        ym_now(out);
        return 0;
    }
    if (sscanf(text, "%2d/%4d%c", &m, &y, &extra) != 2 || !valid_date(y, m, 1))
        return fail("Escribí el mes con el formato mm/aaaa.");
    snprintf(out, sizeof(Ym), "%04u-%02u", y % 10000u, m % 100u);
    return 0;
}

static int ymd_parts(const char *ymd, int *y, int *m, int *d)
{
    return sscanf(ymd, "%4d-%2d-%2d", y, m, d) == 3 && valid_date(*y, *m, *d) ? 0 : fail("Fecha no válida.");
}

int ymd_end_iso(const char *ymd, Iso out)
{
    int y, m, d;
    return ymd_parts(ymd, &y, &m, &d) ? -1 : iso_make(y, m, d, 23, 59, 59, out);
}

int ymd_start_iso(const char *ymd, Iso out)
{
    int y, m, d;
    return ymd_parts(ymd, &y, &m, &d) ? -1 : iso_make(y, m, d, 0, 0, 0, out);
}

void ymd_today(Ymd out)
{
    Iso now;
    iso_now(now);
    str_copy(out, sizeof(Ymd), now);
}

void ym_now(Ym out)
{
    Iso now;
    iso_now(now);
    str_copy(out, sizeof(Ym), now);
}

void ym_add(const char *ym, int months, Ym out)
{
    int y = 1970, m = 1;
    sscanf(ym, "%4d-%2d", &y, &m);
    int total = y * 12 + m - 1 + months;
    snprintf(out, sizeof(Ym), "%04u-%02u", total / 12 % 10000u, (total % 12 + 1) % 100u);
}

int ym_days(const char *ym)
{
    int y = 1970, m = 1;
    sscanf(ym, "%4d-%2d", &y, &m);
    return days_in_month(y, m < 1 || m > 12 ? 1 : m);
}

void ymd_add_months(const char *ymd, int months, int anchor_day, Ymd out)
{
    Ym from, to;
    str_copy(from, sizeof from, ymd);
    ym_add(from, months, to);
    int last = ym_days(to);
    snprintf(out, sizeof(Ymd), "%s-%02u", to, (anchor_day < last ? anchor_day : last) % 100u);
}

int64_t ymd_number(const char *ymd)
{
    int y = 1970, m = 1, d = 1;
    sscanf(ymd, "%4d-%2d-%2d", &y, &m, &d);
    struct tm tm = {.tm_year = y - 1900, .tm_mon = m - 1, .tm_mday = d};
    return (int64_t)timegm(&tm) / 86400;
}

void ymd_from_number(int64_t n, Ymd out)
{
    time_t t = (time_t)(n * 86400);
    struct tm tm = *gmtime(&t);
    snprintf(out, sizeof(Ymd), "%04u-%02u-%02u", (tm.tm_year + 1900) % 10000u, (tm.tm_mon + 1) % 100u, tm.tm_mday % 100u);
}

static char *next_buffer(void)
{
    static char ring[16][24];
    static int i;
    return ring[i++ % 16];
}

const char *ymd_human(const char *ymd)
{
    char *b = next_buffer();
    if (!ymd || strlen(ymd) < 10) return "-";
    snprintf(b, 24, "%.2s/%.2s/%.4s", ymd + 8, ymd + 5, ymd);
    return b;
}

const char *iso_human(const char *iso)
{
    char *b = next_buffer();
    if (!iso || strlen(iso) < 16) return "-";
    snprintf(b, 24, "%.2s/%.2s/%.4s %.5s", iso + 8, iso + 5, iso, iso + 11);
    return b;
}

const char *ym_human(const char *ym)
{
    static const char *names[] = {"ene", "feb", "mar", "abr", "may", "jun", "jul", "ago", "sep", "oct", "nov", "dic"};
    char *b = next_buffer();
    int y = 1970, m = 1;
    sscanf(ym, "%4d-%2d", &y, &m);
    snprintf(b, 24, "%s %04u", names[(m - 1) % 12u], y % 10000u);
    return b;
}
