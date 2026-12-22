#include "projection_service.h"
#include "../repositories/rates_repo.h"
#include "../utils/money.h"
#include "../utils/util.h"
#include "account_service.h"
#include "yield_service.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

int project(const ProjectionInput *in, ProjectionResult *out)
{
    Portfolio p;
    Ymd today;
    if (in->months < 1 || in->months > 600) return fail("El plazo va de 1 a 600 meses.");
    if (portfolio_load(&p, NULL)) return -1;
    ymd_today(today);
    /* Una posición extra, sin interés, para el dinero que no va a ninguna cuenta. */
    double *money = calloc((size_t)p.n + 1, sizeof *money), *daily = calloc((size_t)p.n + 1, sizeof *daily);
    int target = p.n, rc = money && daily ? 0 : fail("Sin memoria.");
    for (int i = 0; rc == 0 && i < p.n; i++)
    {
        InterestRate r;
        int found;
        rc = interest_rate_at(p.items[i].account.id, today, &r, &found);
        money[i] = (double)p.items[i].base;
        if (rc == 0 && found) daily[i] = rate_daily_factor(r.rate, r.type);
        if (p.items[i].account.id == in->account_id) target = i;
    }
    memset(out, 0, sizeof *out);
    out->start = p.total;
    if (rc == 0)
    {
        double interest = 0, total = 0;
        int days = in->months * 365 / 12, month = 1;
        money[target] -= (double)in->purchase;
        for (int day = 1; day <= days; day++)
        {
            for (int i = 0; i < p.n; i++)
            {
                if (money[i] <= 0) continue;
                double gain = money[i] * daily[i];
                interest += gain;
                money[in->reinvest ? i : p.n] += gain;
            }
            if (day >= month * 365 / 12)
            {
                money[target] += (double)in->monthly_saving;
                month++;
            }
        }
        for (int i = 0; i <= p.n; i++) total += money[i];
        if (!isfinite(total) || fabs(total) > (double)MONEY_MAX) rc = fail("El resultado es demasiado grande para mostrarlo.");
        else
        {
            out->end = llround(total);
            out->interest = llround(interest);
        }
    }
    free(money);
    free(daily);
    portfolio_free(&p);
    return rc;
}
