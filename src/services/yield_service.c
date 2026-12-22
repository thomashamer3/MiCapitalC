#include "yield_service.h"
#include "../repositories/rates_repo.h"
#include "../repositories/tx_repo.h"
#include "../utils/money.h"
#include "../utils/util.h"
#include "account_service.h"
#include <math.h>
#include <string.h>

/* Los cálculos de interés usan double porque son estimaciones; lo guardado siempre es entero. */

double rate_daily_factor(int64_t ppm, const char *type)
{
    double r = (double)ppm / PPM;
    if (!strcmp(type, "TEA")) return pow(1 + r, 1.0 / 365) - 1;
    if (!strcmp(type, "mensual")) return pow(1 + r, 12.0 / 365) - 1;
    if (!strcmp(type, "diaria")) return r;
    return r / 365; /* TNA */
}

static int64_t to_cents(double v)
{
    return isfinite(v) && v < (double)MONEY_MAX ? llround(v) : MONEY_MAX;
}
static int64_t to_ppm(double v)
{
    return to_cents(v * PPM);
}

int yield_set_rate(int64_t account_id, int64_t ppm, const char *type, const char *valid_from)
{
    Account a;
    return account_get(account_id, &a) ? -1 : interest_rate_set(account_id, ppm, type, valid_from);
}

int yield_estimate(const Account *a, const char *from_ymd, const char *to_ymd, int64_t *out)
{
    double accrued = 0;
    int64_t last = ymd_number(to_ymd);
    for (int64_t day = ymd_number(from_ymd); day < last; day++)
    {
        Ymd ymd;
        Iso end;
        InterestRate r;
        int found;
        int64_t epoch, balance;
        ymd_from_number(day, ymd);
        if (interest_rate_at(a->id, ymd, &r, &found) || ymd_end_iso(ymd, end) || iso_epoch(end, &epoch)) return -1;
        if (!found) continue;
        if (account_balance(a->id, epoch, &balance)) return -1;
        if (balance > 0) accrued += ((double)balance + accrued) * rate_daily_factor(r.rate, r.type);
    }
    *out = to_cents(accrued);
    return 0;
}

int yield_info(const Account *a, YieldInfo *y)
{
    Ymd today, from;
    Ym month;
    Iso last, past_iso;
    InterestRate r;
    int64_t balance, past, epoch;
    memset(y, 0, sizeof *y);
    ymd_today(today);
    ym_now(month);
    ymd_from_number(ymd_number(today) - 30, from);
    if (interest_rate_at(a->id, today, &r, &y->has_rate) || account_balance(a->id, INT64_MAX, &balance) ||
            tx_interest_total(a->id, NULL, &y->received) || tx_interest_total(a->id, month, &y->received_month) ||
            ymd_end_iso(from, past_iso) || iso_epoch(past_iso, &epoch) || account_balance(a->id, epoch, &past))
        return -1;
    y->change_30 = balance - past;
    if (!y->has_rate) return 0;
    double d = rate_daily_factor(r.rate, r.type), month_factor = pow(1 + d, 365.0 / 12) - 1;
    str_copy(y->type, sizeof y->type, r.type);
    str_copy(y->valid_from, sizeof y->valid_from, r.valid_from);
    y->rate = r.rate;
    y->daily = to_ppm(d);
    y->monthly = to_ppm(month_factor);
    y->tna = to_ppm(d * 365);
    y->tea = to_ppm(pow(1 + d, 365) - 1);
    if (balance > 0)
    {
        y->est_daily = to_cents((double)balance * d);
        y->est_monthly = to_cents((double)balance * month_factor);
    }
    if (tx_last_interest(a->id, last)) return -1;
    str_copy(from, sizeof from, *last ? last : a->created_at);
    return yield_estimate(a, from, today, &y->est_pending);
}

int yield_daily_total(int64_t *out)
{
    Portfolio p;
    Ymd today;
    double sum = 0;
    int rc = 0;
    ymd_today(today);
    if (portfolio_load(&p, NULL)) return -1;
    for (int i = 0; rc == 0 && i < p.n; i++)
    {
        InterestRate r;
        int found;
        rc = interest_rate_at(p.items[i].account.id, today, &r, &found);
        if (rc == 0 && found && p.items[i].base > 0) sum += (double)p.items[i].base * rate_daily_factor(r.rate, r.type);
    }
    *out = to_cents(sum);
    portfolio_free(&p);
    return rc;
}
