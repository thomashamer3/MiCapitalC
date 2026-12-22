#ifndef YIELD_SERVICE_H
#define YIELD_SERVICE_H
#include "../repositories/accounts_repo.h"

typedef struct
{
    int has_rate;
    char type[12];
    Ymd valid_from;
    int64_t rate;                           /* como se cargó (ppm) */
    int64_t daily, monthly, tna, tea;       /* equivalencias (ppm) */
    int64_t est_daily, est_monthly;         /* ESTIMADO en centavos, con el saldo de hoy */
    int64_t est_pending;                    /* ESTIMADO desde el último interés registrado */
    int64_t received, received_month;       /* REAL: intereses registrados */
    int64_t change_30;                      /* variación real del saldo en 30 días */
} YieldInfo;

double rate_daily_factor(int64_t ppm, const char *type); /* 0,001 = 0,1 % por día */
int yield_info(const Account *a, YieldInfo *out);
int yield_set_rate(int64_t account_id, int64_t ppm, const char *type, const char *valid_from);
int yield_estimate(const Account *a, const char *from_ymd, const char *to_ymd, int64_t *out);
int yield_daily_total(int64_t *out); /* ESTIMADO por día de todas las cuentas, en pesos */
#endif
