#ifndef STATS_SERVICE_H
#define STATS_SERVICE_H
#include "../utils/dates.h"

typedef struct
{
    int64_t income, expense, interest; /* en pesos, expense positivo */
    int64_t net;                       /* income - expense */
    int64_t saving_rate;               /* ppm; solo vale si income > 0 */
    int missing;                       /* movimientos sin cotización, no sumados */
} MonthStats;

typedef struct
{
    int months;                        /* meses completos usados; 0 = solo el mes en curso */
    int64_t income, expense, net;      /* promedios mensuales */
} Capacity;

int month_stats(const char *ym, MonthStats *out);
int capacity_load(Capacity *out); /* hasta 6 meses completos anteriores */
int wealth_at_month_end(const char *ym, int64_t *out, int *missing); /* el mes en curso usa el saldo de hoy */
int interest_accumulated(int64_t *out); /* en pesos, cada uno a la cotización de su fecha */
/* Inflación entre dos meses: cuenta los meses posteriores a from, hasta to. */
int inflation_between(const char *from_ym, const char *to_ym, int64_t *ppm, int *found, int *needed);
#endif
