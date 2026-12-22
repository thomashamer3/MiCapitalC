#include "account_service.h"
#include "../database/db.h"
#include "../repositories/misc_repo.h"
#include "../repositories/rates_repo.h"
#include "../utils/money.h"
#include "../utils/util.h"
#include <stdlib.h>
#include <string.h>

int currency_valid(const char *code)
{
    for (int i = 0; i < 3; i++)
        if (code[i] < 'A' || code[i] > 'Z') return 0;
    return code[3] == '\0';
}

int to_base(const char *currency, int64_t cents, const char *iso, int64_t *out, int *found)
{
    char source[24];
    ExchangeRate r;
    *out = cents;
    *found = 1;
    if (!strcmp(currency, BASE_CURRENCY) || cents == 0) return 0;
    if (setting_get("fuente_dolar", "oficial", source, sizeof source) ||
            exchange_rate_latest(currency, iso, source, &r, found))
        return -1;
    *out = 0;
    return *found ? money_convert(cents, r.rate, out) : 0;
}

int portfolio_load(Portfolio *p, const char *until_iso)
{
    Account *list;
    int n;
    Iso when;
    int64_t epoch = INT64_MAX;
    memset(p, 0, sizeof *p);
    if (until_iso)
    {
        str_copy(when, sizeof when, until_iso);
        if (iso_epoch(when, &epoch)) return -1;
    }
    else
    {
        iso_now(when);
    }
    int rc = account_list(&list, &n, 1);
    for (int i = 0; rc == 0 && i < n; i++)
    {
        p->items = list_grow(p->items, p->n, sizeof *p->items);
        AccountStatus *s = &p->items[p->n++];
        int64_t reserved_base = 0;
        int ignored;
        s->account = list[i];
        s->reserved = 0;
        rc = account_balance(list[i].id, epoch, &s->balance);
        /* Lo apartado solo tiene sentido en el presente. */
        if (rc == 0 && !until_iso) rc = account_reserved(list[i].id, 0, &s->reserved);
        if (rc == 0) rc = to_base(list[i].currency, s->balance, when, &s->base, &s->has_rate);
        if (rc == 0) rc = to_base(list[i].currency, s->reserved, when, &reserved_base, &ignored);
        if (rc) break;
        p->missing += !s->has_rate;
        if (__builtin_add_overflow(p->total, s->base, &p->total)) rc = fail("El total es demasiado grande.");
        p->available += list[i].available ? s->base - reserved_base : 0;
    }
    p->saved = p->total - p->available;
    free(list);
    if (rc) portfolio_free(p);
    return rc;
}

void portfolio_free(Portfolio *p)
{
    free(p->items);
    memset(p, 0, sizeof *p);
}

int account_create(Account *a)
{
    if (!*a->name) return fail("La cuenta necesita un nombre.");
    if (!currency_valid(a->currency)) return fail("La moneda son tres letras mayúsculas: ARS, USD, EUR.");
    return account_insert(a, &a->id);
}

int account_edit(const Account *a)
{
    int64_t opened, first;
    if (iso_epoch(a->created_at, &opened) || account_first_movement(a->id, &first)) return -1;
    if (first && first < opened) return fail("La cuenta ya tiene movimientos anteriores a esa fecha de apertura.");
    return account_update(a);
}

int account_close(int64_t id)
{
    Account a;
    int64_t balance, reserved;
    if (account_get(id, &a) || account_balance(id, INT64_MAX, &balance) || account_reserved(id, 0, &reserved)) return -1;
    if (balance != 0) return fail("La cuenta tiene saldo: pasalo a otra cuenta antes de archivarla.");
    if (reserved != 0) return fail("La cuenta tiene dinero apartado para un objetivo: retirá antes ese aporte.");
    a.archived = 1;
    return account_update(&a);
}

int account_free_balance(int64_t id, int64_t except_goal, int64_t *out)
{
    int64_t balance, reserved;
    if (account_balance(id, INT64_MAX, &balance) || account_reserved(id, except_goal, &reserved)) return -1;
    *out = balance - reserved;
    return 0;
}

int snapshot_take(void)
{
    Portfolio p;
    Iso now;
    if (portfolio_load(&p, NULL)) return -1;
    iso_now(now);
    int rc = db_begin();
    if (rc == 0)
    {
        for (int i = 0; rc == 0 && i < p.n; i++) rc = snapshot_add(p.items[i].account.id, p.items[i].balance, now);
        rc = db_end(rc);
    }
    portfolio_free(&p);
    return rc;
}

int snapshot_daily(void)
{
    Ymd today;
    int exists;
    ymd_today(today);
    if (snapshot_exists_on(today, &exists)) return -1;
    return exists ? 0 : snapshot_take();
}
