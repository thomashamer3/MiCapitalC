#include "planning_service.h"
#include "../database/db.h"
#include "../utils/money.h"
#include "../utils/util.h"
#include "account_service.h"
#include "goals_service.h"
#include "stats_service.h"
#include <stdlib.h>
#include <string.h>

static int setting_i64(const char *key, int64_t *out)
{
    char text[32];
    if (setting_get(key, "0", text, sizeof text)) return -1;
    *out = strtoll(text, NULL, 10);
    return 0;
}

static int setting_put_i64(const char *key, int64_t v)
{
    char text[32];
    snprintf(text, sizeof text, "%lld", (long long)v);
    return setting_set(key, text);
}

int emergency_configure(int months, int64_t account_id, int64_t monthly_expense)
{
    Account a;
    if (months < 1 || months > 60) return fail("Elegí entre 1 y 60 meses.");
    if (account_get(account_id, &a) || db_begin()) return -1;
    return db_end(setting_put_i64("emergencia_meses", months) || setting_put_i64("emergencia_cuenta", account_id) ||
                  setting_put_i64("emergencia_gasto", monthly_expense)
                  ? -1 : 0);
}

int emergency_load(EmergencyFund *e)
{
    int64_t months, free_money;
    int found;
    Account a;
    Iso now;
    Capacity c;
    memset(e, 0, sizeof *e);
    if (setting_i64("emergencia_meses", &months) || setting_i64("emergencia_cuenta", &e->account_id) ||
            setting_i64("emergencia_gasto", &e->monthly_expense))
        return -1;
    e->configured = months > 0;
    e->months = (int)months;
    if (!e->configured) return 0;
    iso_now(now);
    if (account_get(e->account_id, &a) || account_free_balance(a.id, 0, &free_money) ||
            to_base(a.currency, free_money, now, &e->current, &found) || capacity_load(&c))
        return -1;
    str_copy(e->account, sizeof e->account, a.name);
    if (e->monthly_expense == 0) e->monthly_expense = c.expense;
    if (__builtin_mul_overflow(e->monthly_expense, months, &e->target)) return fail("El fondo es demasiado grande.");
    e->missing = e->target > e->current ? e->target - e->current : 0;
    return 0;
}

int purchase_check(int64_t price, PurchaseCheck *c)
{
    Portfolio p;
    EmergencyFund e;
    Capacity cap;
    memset(c, 0, sizeof *c);
    if (price <= 0) return fail("El precio debe ser mayor que cero.");
    if (emergency_load(&e) || capacity_load(&cap) || portfolio_load(&p, NULL)) return -1;
    c->total = p.total;
    c->available = p.available;
    for (int i = 0; i < p.n; i++)
    {
        if (!e.configured || p.items[i].account.id != e.account_id || !p.items[i].account.available) continue;
        c->protected_fund = e.current < e.target ? e.current : e.target;
        if (c->protected_fund < 0) c->protected_fund = 0;
    }
    portfolio_free(&p);
    c->spendable = c->available - c->protected_fund;
    c->total_after = c->total - price;
    c->available_after = c->available - price;
    c->of_total = ratio_ppm(price, c->total);
    c->of_available = ratio_ppm(price, c->available);
    c->monthly_capacity = cap.net;
    c->capacity_months = cap.months;
    c->recovery_days = goal_days_left(price, cap.net);
    c->verdict = price <= c->spendable ? BUY_OK : price <= c->available ? BUY_USES_EMERGENCY
                 : price <= c->total ? BUY_USES_SAVINGS : BUY_IMPOSSIBLE;
    return 0;
}

int reminder_create(Reminder *r)
{
    int y, m;
    if (!*r->title) return fail("El recordatorio necesita un título.");
    if (sscanf(r->due_date, "%4d-%2d-%2d", &y, &m, &r->anchor_day) != 3) return fail("La fecha no es válida.");
    return reminder_insert(r);
}

int reminder_complete(int64_t id)
{
    Reminder r;
    Iso now;
    Ymd next;
    if (reminder_get(id, &r)) return -1;
    if (!strcmp(r.recurrence, "no"))
    {
        iso_now(now);
        return reminder_set(id, r.due_date, now);
    }
    ymd_add_months(r.due_date, strcmp(r.recurrence, "anual") ? 1 : 12, r.anchor_day, next);
    return reminder_set(id, next, NULL);
}
