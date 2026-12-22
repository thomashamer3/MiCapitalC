#ifndef DATES_H
#define DATES_H
#include <stdint.h>

typedef char Iso[26];  /* 2026-12-02T14:35:00-03:00 */
typedef char Ymd[11];  /* 2026-12-02 */
typedef char Ym[8];    /* 2026-12 */

void iso_now(Iso out);
int iso_make(int y, int mo, int d, int h, int mi, int s, Iso out); /* hora local */
int iso_epoch(const char *iso, int64_t *out);
void iso_from_epoch(int64_t epoch, Iso out); /* en la hora de este equipo */
int iso_from_user(const char *date, const char *time, Iso out); /* "" = ahora */
int ymd_from_user(const char *text, Ymd out);                   /* dd/mm/aaaa; "" = hoy */
int ym_from_user(const char *text, Ym out);                     /* mm/aaaa; "" = este mes */
int ymd_end_iso(const char *ymd, Iso out);                      /* 23:59:59 de ese día */
int ymd_start_iso(const char *ymd, Iso out);
void ymd_today(Ymd out);
void ym_now(Ym out);
void ym_add(const char *ym, int months, Ym out);
int ym_days(const char *ym);
void ymd_add_months(const char *ymd, int months, int anchor_day, Ymd out);
int64_t ymd_number(const char *ymd);  /* días desde 1970-01-01 */
void ymd_from_number(int64_t n, Ymd out);
const char *iso_human(const char *iso);   /* 02/12/2026 14:35 */
const char *ymd_human(const char *ymd);   /* 02/12/2026 */
const char *ym_human(const char *ym);     /* dic 2026 */
#endif
