#include "stats_service.h"
#include "../repositories/rates_repo.h"
#include "../repositories/tx_repo.h"
#include "../utils/money.h"
#include "../utils/util.h"
#include "account_service.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

int month_stats(const char *ym, MonthStats *s)
{
    Tx *list;
    int n;
    memset(s, 0, sizeof *s);
    int rc = tx_list(&(TxFilter)
    {
        .month = ym
    }, &list, &n);
    for (int i = 0; rc == 0 && i < n; i++)
    {
        int64_t v, *bucket = !strcmp(list[i].type, "ingreso") ? &s->income
                             : !strcmp(list[i].type, "gasto") ? &s->expense
                             : !strcmp(list[i].type, "interes") ? &s->interest : NULL;
        int found;
        if (!bucket) continue; /* transferencias, aportes, retiros y ajustes no son ingreso ni gasto */
        rc = to_base(list[i].currency, list[i].amount, list[i].datetime, &v, &found);
        if (rc) break;
        s->missing += !found;
        *bucket += bucket == &s->expense ? -v : v;
    }
    free(list);
    s->net = s->income - s->expense;
    s->saving_rate = ratio_ppm(s->net, s->income);
    return rc;
}

int capacity_load(Capacity *c)
{
    Ym now, ym;
    MonthStats s;
    memset(c, 0, sizeof *c);
    ym_now(now);
    for (int back = 6; back >= 1; back--)
    {
        ym_add(now, -back, ym);
        if (month_stats(ym, &s)) return -1;
        if (c->months == 0 && s.income == 0 && s.expense == 0) continue; /* todavía no usabas el programa */
        c->months++;
        c->income += s.income;
        c->expense += s.expense;
    }
    if (c->months == 0)
    {
        if (month_stats(now, &s)) return -1;
        c->income = s.income;
        c->expense = s.expense;
    }
    else
    {
        c->income /= c->months;
        c->expense /= c->months;
    }
    c->net = c->income - c->expense;
    return 0;
}

int wealth_at_month_end(const char *ym, int64_t *out, int *missing)
{
    Portfolio p;
    Ym now;
    Ymd last;
    Iso end;
    ym_now(now);
    snprintf(last, sizeof last, "%.7s-%02u", ym, ym_days(ym) % 100u);
    int current = strcmp(ym, now) >= 0;
    if ((!current && ymd_end_iso(last, end)) || portfolio_load(&p, current ? NULL : end)) return -1;
    *out = p.total;
    *missing = p.missing;
    portfolio_free(&p);
    return 0;
}

int interest_accumulated(int64_t *out)
{
    Tx *list;
    int n, found;
    int64_t v;
    *out = 0;
    int rc = tx_list(&(TxFilter)
    {
        .type = "interes"
    }, &list, &n);
    for (int i = 0; rc == 0 && i < n; i++)
    {
        rc = to_base(list[i].currency, list[i].amount, list[i].datetime, &v, &found);
        if (rc == 0) *out += v;
    }
    free(list);
    return rc;
}

int inflation_between(const char *from_ym, const char *to_ym, int64_t *ppm, int *found, int *needed)
{
    Indicator *list;
    int n;
    double factor = 1;
    Ym ym;
    *found = *needed = 0;
    int rc = indicator_list("inflacion_mensual", from_ym, &list, &n);
    for (ym_add(from_ym, 1, ym); strcmp(ym, to_ym) <= 0; ym_add(ym, 1, ym))
    {
        ++*needed;
        for (int i = 0; i < n; i++)
        {
            if (strncmp(list[i].date, ym, 7)) continue;
            factor *= 1 + (double)list[i].value / PPM;
            ++*found;
            break;
        }
    }
    free(list);
    *ppm = llround((factor - 1) * PPM);
    return rc;
}
